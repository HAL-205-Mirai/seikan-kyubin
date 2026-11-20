#include "Expressway/SKKBExpressway.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expressway/ExpresswayLook.h"
#include "Expressway/SKKBExpresswayShapeHandles.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

/** The drawn tube's span in world centimetres: its centre, direction, length and radius. */
struct FExpresswayTubeSpan
{
	FVector CentreCm = FVector::ZeroVector;
	FVector Axis = FVector::ForwardVector;
	double LengthCm = 0.0;
	double RadiusCm = 0.0;
	bool bVisible = false;
};

namespace
{
	/**
	 * The tube mesh, the engine's basic sphere and the gate ring's major circle are all 100 cm across, so a world
	 * radius in centimetres is a uniform scale of that radius over 50.
	 */
	constexpr double LookMeshRadiusCm = 50.0;

	/** The gravity-range shell each bit of ASKKBExpressway::FieldShellMask stands for. */
	enum EExpresswayFieldShell : uint32
	{
		FieldShellGateA = 1u << 0,
		FieldShellGateB = 1u << 1,
		FieldShellTubeCylinder = 1u << 2,
		FieldShellTubeCapA = 1u << 3,
		FieldShellTubeCapB = 1u << 4,
	};

	/** An open truncated cone in the arrays CreateMeshSection_LinearColor reads, built along local +Z. */
	struct FExpresswayFunnelMesh
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FProcMeshTangent> Tangents;
	};

	/**
	 * The open cone from a gate of GateRadiusCm at local z = 0 to the tube's mouth of MouthRadiusCm at local
	 * z = LengthCm: 64 segments, no caps. The triangle order follows the tube mesh's (the start ring first, the ring
	 * further along second), so the tube material's front face is the outside; the normals point out of the surface.
	 */
	FExpresswayFunnelMesh MakeExpresswayFunnelMesh(const double GateRadiusCm, const double MouthRadiusCm,
		const double LengthCm)
	{
		constexpr int32 FunnelSegments = 64;
		// The surface's slope: the normal's axial part is the radius drop over the length.
		const double NormalZ = LengthCm > 0.0 ? (GateRadiusCm - MouthRadiusCm) / LengthCm : 0.0;

		FExpresswayFunnelMesh Mesh;
		Mesh.Vertices.Reserve(FunnelSegments * 2);
		Mesh.Normals.Reserve(FunnelSegments * 2);
		Mesh.UVs.Reserve(FunnelSegments * 2);
		Mesh.Tangents.Reserve(FunnelSegments * 2);
		Mesh.Triangles.Reserve(FunnelSegments * 6);

		for (int32 Segment = 0; Segment < FunnelSegments; ++Segment)
		{
			const double AngleRad = 2.0 * UE_DOUBLE_PI * static_cast<double>(Segment)
				/ static_cast<double>(FunnelSegments);
			const FVector Radial(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0);
			const FVector TangentX(-FMath::Sin(AngleRad), FMath::Cos(AngleRad), 0.0);
			const FVector Normal = FVector(Radial.X, Radial.Y, NormalZ).GetSafeNormal();
			const FVector GateCm = Radial * GateRadiusCm;
			const FVector MouthCm = Radial * MouthRadiusCm + FVector(0.0, 0.0, LengthCm);
			Mesh.Vertices.Add(GateCm);
			Mesh.Vertices.Add(MouthCm);
			Mesh.Normals.Add(Normal);
			Mesh.Normals.Add(Normal);
			Mesh.UVs.Add(FVector2D(static_cast<double>(Segment) / FunnelSegments, 0.0));
			Mesh.UVs.Add(FVector2D(static_cast<double>(Segment) / FunnelSegments, 1.0));
			Mesh.Tangents.Add(FProcMeshTangent(TangentX, false));
			Mesh.Tangents.Add(FProcMeshTangent(TangentX, false));
		}

		for (int32 Segment = 0; Segment < FunnelSegments; ++Segment)
		{
			const int32 Gate0 = Segment * 2;
			const int32 Mouth0 = Gate0 + 1;
			const int32 NextGate0 = ((Segment + 1) % FunnelSegments) * 2;
			const int32 NextMouth0 = NextGate0 + 1;
			// The tube mesh's winding: (this column's gate, the next column's mouth, the next column's gate).
			Mesh.Triangles.Add(Gate0);
			Mesh.Triangles.Add(NextMouth0);
			Mesh.Triangles.Add(NextGate0);
			Mesh.Triangles.Add(Gate0);
			Mesh.Triangles.Add(Mouth0);
			Mesh.Triangles.Add(NextMouth0);
		}
		return Mesh;
	}

	/**
	 * What every drawing-only look component shares: no collision, no shadows, no navigation, hidden until placed.
	 * A debug-look part is also hidden in game until a switch asks for it; the gravity-range shells are not, because
	 * their own switches show them in play.
	 */
	void ConfigureLookComponent(UPrimitiveComponent* Component, const bool bDebugLook = false)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetVisibility(false);
		Component->SetHiddenInGame(bDebugLook);
	}

	/**
	 * Puts one funnel cone on a procedural mesh component: no section when it has nothing to draw, otherwise the cone
	 * built along the component's local +Z from the gate at its origin to the mouth at the mesh's LengthCm. The debug
	 * funnels and the tunnel funnels are the same cone, so both go through here.
	 */
	void PlaceExpresswayFunnelMesh(UProceduralMeshComponent* const Funnel, const FExpresswayFunnelMesh& Mesh,
		const FVector& GateCm, const FRotator& Rotation, const bool bVisible)
	{
		if (!Funnel)
		{
			return;
		}
		Funnel->ClearAllMeshSections();
		Funnel->SetVisibility(bVisible);
		if (!bVisible)
		{
			return;
		}
		Funnel->SetWorldLocationAndRotation(GateCm, Rotation);
		Funnel->SetWorldScale3D(FVector::OneVector);
		const TArray<FLinearColor> VertexColors;
		Funnel->CreateMeshSection_LinearColor(0, Mesh.Vertices, Mesh.Triangles, Mesh.Normals, Mesh.UVs, VertexColors,
			Mesh.Tangents, false);
	}

	/**
	 * The tube mesh's span, read from the same FShape the math uses: the funnel clamp is FunnelCm, so the drawn tube and
	 * the corridor cannot drift apart. The span runs from Along f to L - f, with f the clamped funnel length; the gate
	 * radius never sizes the mesh, the tube radius does.
	 */
	FExpresswayTubeSpan MakeExpresswayTubeSpan(const SKKBExpresswayMath::FShape& Shape)
	{
		FExpresswayTubeSpan TubeSpan;
		const FVector SegmentCm = Shape.GateBCm - Shape.GateACm;
		const double GateDistanceCm = SegmentCm.Size();
		TubeSpan.LengthCm = GateDistanceCm - 2.0 * SKKBExpresswayMath::FunnelCm(Shape);
		TubeSpan.RadiusCm = FMath::Max(Shape.TubeRadiusCm, 0.0);
		TubeSpan.CentreCm = Shape.GateACm + SegmentCm * 0.5;
		if (GateDistanceCm >= 1.0)
		{
			TubeSpan.Axis = SegmentCm / GateDistanceCm;
		}
		// Under a centimetre there is nothing worth drawing; a zero radius has no surface at all.
		TubeSpan.bVisible = GateDistanceCm >= 1.0 && TubeSpan.LengthCm >= 1.0 && TubeSpan.RadiusCm > 0.0;
		return TubeSpan;
	}

	/**
	 * Puts one open-cylinder mesh on a tube span: the span's centre, its axis as local +Z, scaled from the 100 cm
	 * mesh to the span's radius and length. The debug tube and the tunnel wall are the same cylinder and must land in
	 * the same place, so both go through here.
	 */
	void PlaceExpresswayTubeSpanMesh(UStaticMeshComponent* const Component, const FExpresswayTubeSpan& TubeSpan)
	{
		if (!Component)
		{
			return;
		}
		Component->SetWorldLocationAndRotation(TubeSpan.CentreCm, FRotationMatrix::MakeFromZ(TubeSpan.Axis).Rotator());
		Component->SetWorldScale3D(FVector(TubeSpan.RadiusCm / LookMeshRadiusCm,
			TubeSpan.RadiusCm / LookMeshRadiusCm, TubeSpan.LengthCm / 100.0));
	}

	/**
	 * The dynamic instance one material slot wears: the slot's current MID when it already follows ParentMaterial,
	 * otherwise a fresh one set in its place, so a re-placement only updates parameters. A cleared parent material
	 * restores the mesh's own slot material instead of keeping the old MID. The warp gate's glow slots and the tunnel
	 * wall's slot all go through here.
	 */
	UMaterialInstanceDynamic* MakeExpresswaySlotMid(UMeshComponent* const Component, const int32 SlotIndex,
		UMaterialInterface* const ParentMaterial)
	{
		if (!Component)
		{
			return nullptr;
		}
		if (!ParentMaterial)
		{
			Component->SetMaterial(SlotIndex, nullptr);
			return nullptr;
		}
		UMaterialInstanceDynamic* Mid = Cast<UMaterialInstanceDynamic>(Component->GetMaterial(SlotIndex));
		if (Mid && Mid->Parent == ParentMaterial)
		{
			return Mid;
		}
		Mid = UMaterialInstanceDynamic::Create(ParentMaterial, Component);
		if (Mid)
		{
			Component->SetMaterial(SlotIndex, Mid);
		}
		return Mid;
	}

	/** Writes the four parameters M_SKKBGateGlow reads, so every glow slot's names live in one place. */
	void SetExpresswayGlowParameters(UMaterialInstanceDynamic* const Mid, const FLinearColor& Color,
		const float Intensity, const float PulseAmount, const float PulseHz)
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
		Mid->SetScalarParameterValue(TEXT("Intensity"), Intensity);
		Mid->SetScalarParameterValue(TEXT("PulseAmount"), PulseAmount);
		Mid->SetScalarParameterValue(TEXT("PulseHz"), PulseHz);
	}

	/** Writes the ten parameters M_SKKBTunnelWall reads, so the wall's parameter names live in one place. */
	void SetExpresswayTunnelParameters(UMaterialInstanceDynamic* const Mid, const FVector& GateACm,
		const FVector& AxisDir, const FVector& SideDir, const double LengthM, const FLinearColor& ColorA,
		const FLinearColor& ColorB, const float Opacity, const float Glow, const float StreakDensity,
		const float SparkleDensity)
	{
		// Directions carry 0 in the unused fourth component; the gate position carries 1 like a position parameter.
		Mid->SetVectorParameterValue(TEXT("GateACm"), FLinearColor(GateACm.X, GateACm.Y, GateACm.Z, 1.0f));
		Mid->SetVectorParameterValue(TEXT("AxisDir"), FLinearColor(AxisDir.X, AxisDir.Y, AxisDir.Z, 0.0f));
		Mid->SetVectorParameterValue(TEXT("SideDir"), FLinearColor(SideDir.X, SideDir.Y, SideDir.Z, 0.0f));
		Mid->SetScalarParameterValue(TEXT("LengthM"), LengthM);
		Mid->SetVectorParameterValue(TEXT("ColorA"), ColorA);
		Mid->SetVectorParameterValue(TEXT("ColorB"), ColorB);
		Mid->SetScalarParameterValue(TEXT("Opacity"), Opacity);
		Mid->SetScalarParameterValue(TEXT("Glow"), Glow);
		Mid->SetScalarParameterValue(TEXT("StreakDensity"), StreakDensity);
		Mid->SetScalarParameterValue(TEXT("SparkleDensity"), SparkleDensity);
	}

	/** The marker discs sit this far inside and outside the tube's wall, so a disc cannot z-fight it. */
	constexpr double MarkerWallOffsetCm = 5.0;

	/** The tube mesh's flat facets around its circumference: its wall is a 64-gon, not a circle. */
	constexpr double TubeFacetCount = 64.0;

	/** The shortest marker spacing, cm: below 1 m a typo would make millions of instances. */
	constexpr double MinMarkerSpacingCm = 100.0;

	/**
	 * The crash-test markers' world transforms for one tube span: a station every SpacingCm from the first mouth, eight
	 * discs each - four inside the wall facing the axis and four outside it facing away, at 0, 90, 180 and 270 degrees.
	 * The plane it is drawn on is 100 cm across in its local XY with its normal on local Z, so a marker's scale is its
	 * diameter over 100 cm. The span is the same one the tube is drawn from, so the two cannot drift apart.
	 *
	 * A flat disc on the inside of a cylinder bows away from the wall by its sagitta, and the drawn wall is a 64-gon
	 * whose facets sit inside the nominal circle at their centres, so an inner disc is set back by both plus the wall
	 * clearance; a flatter disc or a rounder wall would push its own edges through a facet. An outer disc cannot be
	 * clipped by a convex wall, so it stays the clearance outside the surface. A disc at least as wide as the tube
	 * has no inside position: the inner markers are skipped.
	 */
	void AppendExpresswayMarkerTransforms(const FExpresswayTubeSpan& TubeSpan, const double SpacingCm,
		const double SizeCm, TArray<FTransform>& OutTransforms)
	{
		if (!TubeSpan.bVisible || SpacingCm < MinMarkerSpacingCm || SizeCm <= 0.0)
		{
			return;
		}

		const FVector MarkerAxis = TubeSpan.Axis;
		const FVector Reference = FMath::Abs(MarkerAxis.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
		const FVector SideY = FVector::CrossProduct(MarkerAxis, Reference).GetSafeNormal();
		const FVector SideZ = FVector::CrossProduct(MarkerAxis, SideY).GetSafeNormal();
		const FVector MouthACm = TubeSpan.CentreCm - MarkerAxis * (TubeSpan.LengthCm * 0.5);
		const double MarkerScale = SizeCm / 100.0;

		// The sagitta of a flat disc of half-size MarkerSizeM/2 against the tube's nominal radius, and the drop from
		// that circle to a 64-gon facet's centre (R*(1 - cos(pi/64))), plus the clearance: at the defaults (30 m
		// wall, 8 m disc) the inner discs sit 35.4 cm inside the nominal wall.
		const double MarkerRadiusCm = SizeCm * 0.5;
		const double DiscSagittaCm = TubeSpan.RadiusCm
			- FMath::Sqrt(FMath::Max(TubeSpan.RadiusCm * TubeSpan.RadiusCm - MarkerRadiusCm * MarkerRadiusCm, 0.0));
		const double FacetSagittaCm = TubeSpan.RadiusCm * (1.0 - FMath::Cos(UE_DOUBLE_PI / TubeFacetCount));
		const double InnerSetbackCm = DiscSagittaCm + FacetSagittaCm + MarkerWallOffsetCm;
		const double InnerDistanceCm = TubeSpan.RadiusCm - InnerSetbackCm;
		const bool bInnerMarkers = MarkerRadiusCm < TubeSpan.RadiusCm && InnerDistanceCm > 0.0;

		for (double AlongCm = SpacingCm; AlongCm < TubeSpan.LengthCm; AlongCm += SpacingCm)
		{
			const FVector StationCm = MouthACm + MarkerAxis * AlongCm;
			for (int32 Quarter = 0; Quarter < 4; ++Quarter)
			{
				const double AngleRad = FMath::DegreesToRadians(90.0 * static_cast<double>(Quarter));
				const FVector Radial = SideY * FMath::Cos(AngleRad) + SideZ * FMath::Sin(AngleRad);
				if (bInnerMarkers)
				{
					// The inner disc faces the axis, set back far enough that the curved wall cannot clip it.
					OutTransforms.Add(FTransform(FRotationMatrix::MakeFromZ(-Radial).Rotator(),
						StationCm + Radial * InnerDistanceCm, FVector(MarkerScale, MarkerScale, MarkerScale)));
				}
				// The outer disc faces away from the axis, 5 cm off the wall.
				OutTransforms.Add(FTransform(FRotationMatrix::MakeFromZ(Radial).Rotator(),
					StationCm + Radial * (TubeSpan.RadiusCm + MarkerWallOffsetCm),
					FVector(MarkerScale, MarkerScale, MarkerScale)));
			}
		}
	}
}

namespace
{
	/**
	 * The gravity-range switch the player can use in play. Unlike skkb.Expressway.Show it is not a cheat and is not
	 * compiled out of Shipping: the shells are a reference the ride's fields can be read from in any build.
	 */
	TAutoConsoleVariable<int32> CVarExpresswayShowFields(
		TEXT("skkb.Expressway.ShowFields"), 0,
		TEXT("1: shows every expressway's gravity-range shells in play."),
		ECVF_Default);

	/**
	 * The debug look's switch in play. Like ShowFields it is not a cheat and is not compiled out of Shipping: the
	 * tube, markers, rings and funnels are debug references a packaged game can still be asked to show.
	 */
	TAutoConsoleVariable<int32> CVarExpresswayShowDebugLook(
		TEXT("skkb.Expressway.ShowDebugLook"), 0,
		TEXT("1: shows every expressway's debug look (tube, markers, gate rings and funnels) in play."),
		ECVF_Default);
}

#if ENABLE_DRAW_DEBUG
namespace
{
	TAutoConsoleVariable<int32> CVarExpresswayShow(
		TEXT("skkb.Expressway.Show"), 0,
		TEXT("1: draws every expressway's gates, funnels, axis and pull fields each frame in play."),
		ECVF_Cheat);
}
#endif

ASKKBExpressway::ASKKBExpressway()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// The marker the editor's shape-handle visualizer binds to; it does nothing in play.
	ShapeHandles = CreateDefaultSubobject<USKKBExpresswayShapeHandles>(TEXT("ShapeHandles"));

	// The tube mesh is an open 100 cm tall, 100 cm across cylinder along its local Z, so PlaceTubeMesh scales it to
	// the span the way it scaled the engine's cylinder. The markers are drawn on the engine's 100 cm plane; the gate
	// ring is a 100 cm across torus and the field shells use the engine's 100 cm sphere.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TubeAssetFinder(
		TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TubeMaterialFinder(
		TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MarkerMaterialFinder(
		TEXT("/Game/Expressway/M_ExpresswayMarker.M_ExpresswayMarker"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MarkerAssetFinder(
		TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> GateRingAssetFinder(
		TEXT("/Game/Expressway/SM_ExpresswayGateRing.SM_ExpresswayGateRing"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GateMaterialAssetFinder(
		TEXT("/Game/Expressway/M_ExpresswayGate.M_ExpresswayGate"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FieldMaterialAssetFinder(
		TEXT("/Game/Expressway/M_ExpresswayField.M_ExpresswayField"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereAssetFinder(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<USKKBExpresswayTuning> SharedTuning(
		TEXT("/Game/Expressway/DA_ExpresswayTuning.DA_ExpresswayTuning"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WarpGateRingAssetFinder(
		TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateRing.SM_SKKBWarpGateRing"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WarpGateDishYawAssetFinder(
		TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateDishYaw.SM_SKKBWarpGateDishYaw"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> WarpGateDishTiltAssetFinder(
		TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateDishTilt.SM_SKKBWarpGateDishTilt"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WarpGateEnergyMaterialFinder(
		TEXT("/Game/Expressway/Gate/MI_SKKBGateEnergy.MI_SKKBGateEnergy"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WarpGateLampMaterialFinder(
		TEXT("/Game/Expressway/Gate/MI_SKKBGateLamp.MI_SKKBGateLamp"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TunnelWallMaterialFinder(
		TEXT("/Game/Expressway/Tunnel/M_SKKBTunnelWall.M_SKKBTunnelWall"));

	TubeMeshAsset = TubeAssetFinder.Object;
	TubeMaterial = TubeMaterialFinder.Object;
	MarkerMaterial = MarkerMaterialFinder.Object;
	GateRingMesh = GateRingAssetFinder.Object;
	GateMaterial = GateMaterialAssetFinder.Object;
	FieldMaterial = FieldMaterialAssetFinder.Object;
	WarpGateRingMesh = WarpGateRingAssetFinder.Object;
	WarpGateDishYawMesh = WarpGateDishYawAssetFinder.Object;
	WarpGateDishTiltMesh = WarpGateDishTiltAssetFinder.Object;
	WarpGateEnergyMaterial = WarpGateEnergyMaterialFinder.Object;
	WarpGateLampMaterial = WarpGateLampMaterialFinder.Object;
	TunnelWallMaterial = TunnelWallMaterialFinder.Object;

	// The tube and the markers are debug look like the rings and funnels, so they start hidden in game too.
	TubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeMesh"));
	TubeMesh->SetupAttachment(GetRootComponent());
	TubeMesh->SetStaticMesh(TubeMeshAsset);
	TubeMesh->SetMaterial(0, TubeMaterial);
	ConfigureLookComponent(TubeMesh, true);

	Markers = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Markers"));
	Markers->SetupAttachment(GetRootComponent());
	Markers->SetStaticMesh(MarkerAssetFinder.Object);
	Markers->SetMaterial(0, MarkerMaterial);
	ConfigureLookComponent(Markers, true);

	GateRingA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateRingA"));
	GateRingA->SetupAttachment(GetRootComponent());
	GateRingA->SetStaticMesh(GateRingMesh);
	GateRingA->SetMaterial(0, GateMaterial);
	ConfigureLookComponent(GateRingA, true);

	GateRingB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateRingB"));
	GateRingB->SetupAttachment(GetRootComponent());
	GateRingB->SetStaticMesh(GateRingMesh);
	GateRingB->SetMaterial(0, GateMaterial);
	ConfigureLookComponent(GateRingB, true);

	// The warp gates are the real look, so they are never hidden in game; only their placement decides visibility.
	// The dish parts hang from the ring's and the dish-yaw's own sockets, so a ring transform places the whole gate.
	WarpGateA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarpGateA"));
	WarpGateA->SetupAttachment(GetRootComponent());
	WarpGateA->SetStaticMesh(WarpGateRingMesh);
	ConfigureLookComponent(WarpGateA);

	WarpGateB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarpGateB"));
	WarpGateB->SetupAttachment(GetRootComponent());
	WarpGateB->SetStaticMesh(WarpGateRingMesh);
	ConfigureLookComponent(WarpGateB);

	WarpGateDishYawA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarpGateDishYawA"));
	WarpGateDishYawA->SetupAttachment(WarpGateA, TEXT("DishYaw"));
	WarpGateDishYawA->SetStaticMesh(WarpGateDishYawMesh);
	ConfigureLookComponent(WarpGateDishYawA);

	WarpGateDishYawB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarpGateDishYawB"));
	WarpGateDishYawB->SetupAttachment(WarpGateB, TEXT("DishYaw"));
	WarpGateDishYawB->SetStaticMesh(WarpGateDishYawMesh);
	ConfigureLookComponent(WarpGateDishYawB);

	WarpGateDishTiltA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarpGateDishTiltA"));
	WarpGateDishTiltA->SetupAttachment(WarpGateDishYawA, TEXT("DishTilt"));
	WarpGateDishTiltA->SetStaticMesh(WarpGateDishTiltMesh);
	ConfigureLookComponent(WarpGateDishTiltA);

	WarpGateDishTiltB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WarpGateDishTiltB"));
	WarpGateDishTiltB->SetupAttachment(WarpGateDishYawB, TEXT("DishTilt"));
	WarpGateDishTiltB->SetStaticMesh(WarpGateDishTiltMesh);
	ConfigureLookComponent(WarpGateDishTiltB);

	FunnelA = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FunnelA"));
	FunnelA->SetupAttachment(GetRootComponent());
	FunnelA->SetMaterial(0, TubeMaterial);
	ConfigureLookComponent(FunnelA, true);

	FunnelB = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("FunnelB"));
	FunnelB->SetupAttachment(GetRootComponent());
	FunnelB->SetMaterial(0, TubeMaterial);
	ConfigureLookComponent(FunnelB, true);

	// The tunnel wall is the real look: the same open cylinder as the debug tube and the same two cones, wearing the
	// shared translucent material. It is never hidden in game, and its translucency sorts under the trails and speed
	// lines so they stay readable over it from inside.
	TunnelWall = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TunnelWall"));
	TunnelWall->SetupAttachment(GetRootComponent());
	TunnelWall->SetStaticMesh(TubeMeshAsset);
	ConfigureLookComponent(TunnelWall);
	TunnelWall->TranslucencySortPriority = -1;

	TunnelFunnelA = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TunnelFunnelA"));
	TunnelFunnelA->SetupAttachment(GetRootComponent());
	ConfigureLookComponent(TunnelFunnelA);
	TunnelFunnelA->TranslucencySortPriority = -1;

	TunnelFunnelB = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TunnelFunnelB"));
	TunnelFunnelB->SetupAttachment(GetRootComponent());
	ConfigureLookComponent(TunnelFunnelB);
	TunnelFunnelB->TranslucencySortPriority = -1;

	GateFieldSphereA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateFieldSphereA"));
	GateFieldSphereA->SetupAttachment(GetRootComponent());
	GateFieldSphereA->SetStaticMesh(SphereAssetFinder.Object);
	GateFieldSphereA->SetMaterial(0, FieldMaterial);
	ConfigureLookComponent(GateFieldSphereA);

	GateFieldSphereB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateFieldSphereB"));
	GateFieldSphereB->SetupAttachment(GetRootComponent());
	GateFieldSphereB->SetStaticMesh(SphereAssetFinder.Object);
	GateFieldSphereB->SetMaterial(0, FieldMaterial);
	ConfigureLookComponent(GateFieldSphereB);

	TubeFieldCylinder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeFieldCylinder"));
	TubeFieldCylinder->SetupAttachment(GetRootComponent());
	TubeFieldCylinder->SetStaticMesh(TubeMeshAsset);
	TubeFieldCylinder->SetMaterial(0, FieldMaterial);
	ConfigureLookComponent(TubeFieldCylinder);

	TubeFieldEndSphereA = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeFieldEndSphereA"));
	TubeFieldEndSphereA->SetupAttachment(GetRootComponent());
	TubeFieldEndSphereA->SetStaticMesh(SphereAssetFinder.Object);
	TubeFieldEndSphereA->SetMaterial(0, FieldMaterial);
	ConfigureLookComponent(TubeFieldEndSphereA);

	TubeFieldEndSphereB = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeFieldEndSphereB"));
	TubeFieldEndSphereB->SetupAttachment(GetRootComponent());
	TubeFieldEndSphereB->SetStaticMesh(SphereAssetFinder.Object);
	TubeFieldEndSphereB->SetMaterial(0, FieldMaterial);
	ConfigureLookComponent(TubeFieldEndSphereB);

	Tuning = SharedTuning.Object;
}

void ASKKBExpressway::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	PlaceTubeMesh();
}

void ASKKBExpressway::BeginPlay()
{
	Super::BeginPlay();
	// PIE-duplicated and cooked levels skip construction scripts, so OnConstruction has not seen the shape and tuning
	// this play session reads: place the look again from the live numbers. Idempotent, and it keeps the drawing in
	// step with GetShape() after a planner edits the actor's shape in an open level.
	PlaceTubeMesh();
}

void ASKKBExpressway::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The gravity-range and debug-look cvars are read every frame in game worlds, so both follow without a placement.
	if (const UWorld* World = GetWorld(); World && World->IsGameWorld())
	{
		// The two dishes turn about their own Z; the editor's viewport keeps them still.
		const float SpinDegrees = WarpGateDishSpinDegS * DeltaSeconds;
		if (SpinDegrees != 0.f)
		{
			for (int32 WarpGateIndex = 0; WarpGateIndex < 2; ++WarpGateIndex)
			{
				if (UStaticMeshComponent* DishYaw = GetWarpGateDishYaw(WarpGateIndex))
				{
					DishYaw->AddLocalRotation(FRotator(0.0f, SpinDegrees, 0.0f));
				}
			}
		}
		UpdateFieldVisibility();
		UpdateDebugLookVisibility();
	}
#if ENABLE_DRAW_DEBUG
	if (const UWorld* World = GetWorld(); World && World->IsGameWorld() && CVarExpresswayShow.GetValueOnGameThread() != 0)
	{
		DrawDebugShape();
	}
#endif
}

const USKKBExpresswayTuning& ASKKBExpressway::GetTuning() const
{
	return Tuning ? *Tuning : *GetDefault<USKKBExpresswayTuning>();
}

SKKBExpresswayMath::FShape ASKKBExpressway::GetShape() const
{
	const FTransform ExpresswayTransform = GetActorTransform();

	// The shape is this actor's own, so editing one expressway never changes another one that shares its tuning.
	SKKBExpresswayMath::FShape ExpresswayShape;
	ExpresswayShape.GateACm = ExpresswayTransform.TransformPosition(GateA);
	ExpresswayShape.GateBCm = ExpresswayTransform.TransformPosition(GateB);
	ExpresswayShape.GateRadiusCm = static_cast<double>(GateRadiusM) * 100.0;
	ExpresswayShape.GateFieldRadiusCm = static_cast<double>(GateFieldRadiusM) * 100.0;
	ExpresswayShape.FunnelLengthCm = static_cast<double>(FunnelLengthM) * 100.0;
	ExpresswayShape.TubeRadiusCm = static_cast<double>(TubeRadiusM) * 100.0;
	ExpresswayShape.TubeFieldRadiusCm = static_cast<double>(TubeFieldRadiusM) * 100.0;
	return ExpresswayShape;
}

int32 ASKKBExpressway::GetMarkerCount() const
{
	return Markers ? Markers->GetInstanceCount() : 0;
}

UMaterialInstanceDynamic* ASKKBExpressway::GetTunnelMaterial() const
{
	// The MID is set in the wall's slot; both funnels wear the same instance.
	return TunnelWall ? Cast<UMaterialInstanceDynamic>(TunnelWall->GetMaterial(0)) : nullptr;
}

void ASKKBExpressway::SetShowGravityRange(const bool bShow)
{
	bShowGravityRange = bShow;
	UpdateFieldVisibility();
}

void ASKKBExpressway::SetShowDebugLookInGame(const bool bShow)
{
	bShowDebugLookInGame = bShow;
	UpdateDebugLookVisibility();
}

void ASKKBExpressway::ApplyLookAssets()
{
	if (!TubeMesh || !Markers)
	{
		return;
	}

	// The look is actor-editable, so every placement applies it to the components: a planner can swap a mesh or a
	// material and see it at once.
	TubeMesh->SetStaticMesh(TubeMeshAsset);
	TubeMesh->SetMaterial(0, TubeMaterial);
	Markers->SetMaterial(0, MarkerMaterial);

	UStaticMeshComponent* const RingMeshes[] = { GateRingA.Get(), GateRingB.Get() };
	for (UStaticMeshComponent* Ring : RingMeshes)
	{
		if (Ring)
		{
			Ring->SetStaticMesh(GateRingMesh);
			Ring->SetMaterial(0, GateMaterial);
		}
	}

	// The warp gate's three meshes and its two glow slots, re-applied so a planner's asset swap shows at once. The
	// ring's slot 0 stays the imported vertex-colour material; slots 1 and 2 take MIDs of the glow materials.
	UStaticMeshComponent* const WarpGateRings[] = { WarpGateA.Get(), WarpGateB.Get() };
	for (UStaticMeshComponent* WarpGateRing : WarpGateRings)
	{
		if (!WarpGateRing)
		{
			continue;
		}
		WarpGateRing->SetStaticMesh(WarpGateRingMesh);
		if (UMaterialInstanceDynamic* EnergyMid = MakeExpresswaySlotMid(WarpGateRing, 1, WarpGateEnergyMaterial))
		{
			SetExpresswayGlowParameters(EnergyMid, WarpGateEnergyColor, WarpGateEnergyIntensity, WarpGatePulseAmount,
				WarpGatePulseHz);
		}
		if (UMaterialInstanceDynamic* LampMid = MakeExpresswaySlotMid(WarpGateRing, 2, WarpGateLampMaterial))
		{
			SetExpresswayGlowParameters(LampMid, WarpGateLampColor, WarpGateLampIntensity, WarpGatePulseAmount,
				WarpGatePulseHz);
		}
	}
	UStaticMeshComponent* const WarpGateDishYaws[] = { WarpGateDishYawA.Get(), WarpGateDishYawB.Get() };
	for (UStaticMeshComponent* DishYaw : WarpGateDishYaws)
	{
		if (DishYaw)
		{
			DishYaw->SetStaticMesh(WarpGateDishYawMesh);
		}
	}
	UStaticMeshComponent* const WarpGateDishTilts[] = { WarpGateDishTiltA.Get(), WarpGateDishTiltB.Get() };
	for (UStaticMeshComponent* DishTilt : WarpGateDishTilts)
	{
		if (DishTilt)
		{
			DishTilt->SetStaticMesh(WarpGateDishTiltMesh);
		}
	}

	// A funnel's shape depends on its two radii, so it is built rather than scaled; it wears the tube's material.
	if (FunnelA)
	{
		FunnelA->SetMaterial(0, TubeMaterial);
	}
	if (FunnelB)
	{
		FunnelB->SetMaterial(0, TubeMaterial);
	}

	// The real tunnel wears one MID of TunnelWallMaterial, shared by the wall and both funnels, on the same open
	// cylinder as the debug tube. Clearing the material removes the MID, and PlaceTunnel then hides the wall and both
	// funnels: no tunnel material, no tunnel.
	if (TunnelWall)
	{
		TunnelWall->SetStaticMesh(TubeMeshAsset);
	}
	UMaterialInstanceDynamic* const TunnelMid = MakeExpresswaySlotMid(TunnelWall, 0, TunnelWallMaterial);
	if (TunnelFunnelA)
	{
		TunnelFunnelA->SetMaterial(0, TunnelMid);
	}
	if (TunnelFunnelB)
	{
		TunnelFunnelB->SetMaterial(0, TunnelMid);
	}

	UStaticMeshComponent* const FieldShells[] = { GateFieldSphereA.Get(), GateFieldSphereB.Get(),
		TubeFieldCylinder.Get(), TubeFieldEndSphereA.Get(), TubeFieldEndSphereB.Get() };
	for (UStaticMeshComponent* const Shell : FieldShells)
	{
		if (Shell)
		{
			Shell->SetMaterial(0, FieldMaterial);
		}
	}

	// The tube field's cylinder is the same open cylinder as the tube, so it follows a swapped mesh like the tube.
	if (TubeFieldCylinder)
	{
		TubeFieldCylinder->SetStaticMesh(TubeMeshAsset);
	}
}

void ASKKBExpressway::UpdateFieldVisibility()
{
	const UWorld* World = GetWorld();
	const bool bCVarShows = World && World->IsGameWorld()
		&& CVarExpresswayShowFields.GetValueOnGameThread() != 0;
	const uint32 VisibleMask = (bShowGravityRange || bCVarShows) ? FieldShellMask : 0u;

	if (GateFieldSphereA)
	{
		GateFieldSphereA->SetVisibility((VisibleMask & FieldShellGateA) != 0);
	}
	if (GateFieldSphereB)
	{
		GateFieldSphereB->SetVisibility((VisibleMask & FieldShellGateB) != 0);
	}
	if (TubeFieldCylinder)
	{
		TubeFieldCylinder->SetVisibility((VisibleMask & FieldShellTubeCylinder) != 0);
	}
	if (TubeFieldEndSphereA)
	{
		TubeFieldEndSphereA->SetVisibility((VisibleMask & FieldShellTubeCapA) != 0);
	}
	if (TubeFieldEndSphereB)
	{
		TubeFieldEndSphereB->SetVisibility((VisibleMask & FieldShellTubeCapB) != 0);
	}
}

void ASKKBExpressway::UpdateDebugLookVisibility()
{
	// bHiddenInGame hides a part in play without clearing bVisible, so the flag still means "this part has something
	// to draw" (the placement logic and the specs read it that way). The cvar shows the look in every build, but it
	// is session state: an editor world computes the value from the actor's flag alone, so a level saved during a
	// session that switched the debug look on does not store bHiddenInGame = false on its parts.
	const UWorld* const ExpresswayWorld = GetWorld();
	const bool bGameWorld = ExpresswayWorld && ExpresswayWorld->IsGameWorld();
	const bool bShowInGame = bShowDebugLookInGame
		|| (bGameWorld && CVarExpresswayShowDebugLook.GetValueOnGameThread() != 0);
	USceneComponent* const DebugLookParts[] = { TubeMesh.Get(), Markers.Get(), GateRingA.Get(), GateRingB.Get(),
		FunnelA.Get(), FunnelB.Get() };
	for (USceneComponent* const Part : DebugLookParts)
	{
		if (Part)
		{
			Part->SetHiddenInGame(!bShowInGame);
		}
	}
}

void ASKKBExpressway::PlaceTubeMesh()
{
	if (!TubeMesh || !Markers)
	{
		return;
	}
	ApplyLookAssets();

	// In an editor world bShowDebugLookInEditor can turn the placed debug look off; in play UpdateDebugLookVisibility
	// hides it with bHiddenInGame instead, so the visible flag keeps meaning "this part has something to draw".
	const UWorld* const ExpresswayWorld = GetWorld();
	const bool bEditorLookShown = !ExpresswayWorld || ExpresswayWorld->IsGameWorld() || bShowDebugLookInEditor;

	// Every drawing below is derived from this one shape and its clamped funnel length, so nothing can drift from
	// the corridor the math reads.
	const SKKBExpresswayMath::FShape ExpresswayShape = GetShape();
	const FVector SegmentCm = ExpresswayShape.GateBCm - ExpresswayShape.GateACm;
	const double GateDistanceCm = SegmentCm.Size();
	const FVector Axis = GateDistanceCm >= 1.0 ? SegmentCm / GateDistanceCm : FVector::ForwardVector;
	const FRotator AxisRotation = FRotationMatrix::MakeFromZ(Axis).Rotator();
	const double FunnelClampCm = SKKBExpresswayMath::FunnelCm(ExpresswayShape);
	const double GateRadiusCm = FMath::Max(ExpresswayShape.GateRadiusCm, 0.0);
	const double TubeRadiusCm = FMath::Max(ExpresswayShape.TubeRadiusCm, 0.0);
	// ExpresswayMathFieldDepth keeps depth 1 out to the gate/tube radius when the field radius is smaller, so the
	// shells cover max(field, radius): the region the ride actually pulls from (Review Focus 5).
	const double GateFieldRadiusCm = FMath::Max(ExpresswayShape.GateFieldRadiusCm, GateRadiusCm);
	const double TubeFieldRadiusCm = FMath::Max(ExpresswayShape.TubeFieldRadiusCm, TubeRadiusCm);
	const FExpresswayTubeSpan TubeSpan = MakeExpresswayTubeSpan(ExpresswayShape);

	// The tube and its markers: stretched from the first funnel's mouth to the second's, or hidden.
	Markers->ClearInstances();
	if (TubeSpan.bVisible)
	{
		// The cylinder is 100 cm across, so its radius is 50 cm, and 100 cm tall: scale it to the tube radius and the span.
		PlaceExpresswayTubeSpanMesh(TubeMesh, TubeSpan);
		TubeMesh->SetVisibility(bEditorLookShown);
		Markers->SetVisibility(bEditorLookShown);

		// The markers are placed from the same span as the tube, so the two cannot drift apart.
		TArray<FTransform> MarkerTransforms;
		AppendExpresswayMarkerTransforms(TubeSpan, static_cast<double>(MarkerSpacingM) * 100.0,
			static_cast<double>(MarkerSizeM) * 100.0, MarkerTransforms);
		Markers->AddInstances(MarkerTransforms, false, true);
	}
	else
	{
		TubeMesh->SetVisibility(false);
		Markers->SetVisibility(false);
	}
	TubeMesh->UpdateBounds();

	// A ring at each gate, as wide as the gate's opening and facing along the axis. The torus's major radius is 50 cm.
	const bool bRingsVisible = GateDistanceCm >= 1.0 && GateRadiusCm > 0.0;
	if (GateRingA && GateRingB)
	{
		const double RingScale = GateRadiusCm / LookMeshRadiusCm;
		GateRingA->SetWorldLocationAndRotation(ExpresswayShape.GateACm, AxisRotation);
		GateRingA->SetWorldScale3D(FVector(RingScale));
		GateRingB->SetWorldLocationAndRotation(ExpresswayShape.GateBCm, AxisRotation);
		GateRingB->SetWorldScale3D(FVector(RingScale));
		GateRingA->SetVisibility(bRingsVisible && bEditorLookShown);
		GateRingB->SetVisibility(bRingsVisible && bEditorLookShown);
		GateRingA->UpdateBounds();
		GateRingB->UpdateBounds();
	}

	// A funnel from each gate to its mouth: an open cone from the gate radius to the tube radius. Both are built
	// along local +Z from the gate, so funnel B's frame runs the other way along the axis.
	const bool bFunnelsVisible = GateDistanceCm >= 1.0 && FunnelClampCm >= 1.0
		&& (GateRadiusCm > 0.0 || TubeRadiusCm > 0.0);
	const FExpresswayFunnelMesh FunnelMesh = MakeExpresswayFunnelMesh(GateRadiusCm, TubeRadiusCm, FunnelClampCm);
	const bool bDebugFunnelsShown = bFunnelsVisible && bEditorLookShown;
	PlaceExpresswayFunnelMesh(FunnelA, FunnelMesh, ExpresswayShape.GateACm, AxisRotation, bDebugFunnelsShown);
	PlaceExpresswayFunnelMesh(FunnelB, FunnelMesh, ExpresswayShape.GateBCm,
		FRotationMatrix::MakeFromZ(-Axis).Rotator(), bDebugFunnelsShown);

	// The real look: one Polyfork warp gate at each gate, dish and all, and the translucent tunnel wall with its two
	// funnels. Neither is hidden by the debug look's switches, in the editor or in play.
	PlaceWarpGates(ExpresswayShape);
	PlaceTunnel(ExpresswayShape, Axis, AxisRotation, TubeSpan, GateDistanceCm, FunnelClampCm, GateRadiusCm,
		TubeRadiusCm);

	// The gravity range: a sphere at each gate for its field, and the tube field's capsule - a cylinder between the
	// two mouths and a sphere at each end. The switch only decides whether the placed shells show.
	const double TubeLengthCm = GateDistanceCm - 2.0 * FunnelClampCm;
	const double GateFieldScale = GateFieldRadiusCm / LookMeshRadiusCm;
	const double TubeFieldScale = TubeFieldRadiusCm / LookMeshRadiusCm;
	if (GateFieldSphereA && GateFieldSphereB)
	{
		GateFieldSphereA->SetWorldLocationAndRotation(ExpresswayShape.GateACm, AxisRotation);
		GateFieldSphereA->SetWorldScale3D(FVector(GateFieldScale));
		GateFieldSphereB->SetWorldLocationAndRotation(ExpresswayShape.GateBCm, AxisRotation);
		GateFieldSphereB->SetWorldScale3D(FVector(GateFieldScale));
	}
	if (TubeFieldCylinder)
	{
		TubeFieldCylinder->SetWorldLocationAndRotation(ExpresswayShape.GateACm + SegmentCm * 0.5, AxisRotation);
		TubeFieldCylinder->SetWorldScale3D(FVector(TubeFieldScale, TubeFieldScale, TubeLengthCm / 100.0));
	}
	if (TubeFieldEndSphereA && TubeFieldEndSphereB)
	{
		TubeFieldEndSphereA->SetWorldLocationAndRotation(
			ExpresswayShape.GateACm + Axis * FunnelClampCm, AxisRotation);
		TubeFieldEndSphereA->SetWorldScale3D(FVector(TubeFieldScale));
		TubeFieldEndSphereB->SetWorldLocationAndRotation(
			ExpresswayShape.GateBCm - Axis * FunnelClampCm, AxisRotation);
		TubeFieldEndSphereB->SetWorldScale3D(FVector(TubeFieldScale));
	}

	FieldShellMask = 0;
	if (GateDistanceCm >= 1.0)
	{
		if (GateFieldRadiusCm > 0.0)
		{
			FieldShellMask |= FieldShellGateA | FieldShellGateB;
		}
		if (TubeFieldRadiusCm > 0.0)
		{
			FieldShellMask |= FieldShellTubeCapA | FieldShellTubeCapB;
			// A zero-length tube is only its midpoint sphere; there is no cylinder to draw.
			if (TubeLengthCm >= 1.0)
			{
				FieldShellMask |= FieldShellTubeCylinder;
			}
		}
	}
	UpdateFieldVisibility();
	UpdateDebugLookVisibility();
}

void ASKKBExpressway::PlaceWarpGates(const SKKBExpresswayMath::FShape& Shape)
{
	const double GateDistanceCm = FVector::Dist(Shape.GateACm, Shape.GateBCm);
	// The drawn rings' rule: under a centimetre there is no gate to stand one on, and a zero opening has no gate.
	const bool bWarpGatesVisible = GateDistanceCm >= 1.0 && Shape.GateRadiusCm > 0.0;

	for (int32 WarpGateIndex = 0; WarpGateIndex < 2; ++WarpGateIndex)
	{
		UStaticMeshComponent* const WarpGate = GetWarpGate(WarpGateIndex);
		UStaticMeshComponent* const DishYaw = GetWarpGateDishYaw(WarpGateIndex);
		UStaticMeshComponent* const DishTilt = GetWarpGateDishTilt(WarpGateIndex);
		if (!WarpGate || !DishYaw || !DishTilt)
		{
			continue;
		}

		// The ring carries the gate: its frame is the look math's (at the gate, front out of the tunnel, up following
		// the slide) and its uniform scale makes the 368 cm opening the gate radius. The dish parts hang from its
		// sockets; the yaw keeps its spin across a placement, the tilt is the actor's number (negative roll raises the
		// dish's +Y opening towards the ring's +Z).
		WarpGate->SetWorldTransform(SKKBExpresswayLook::WarpGateTransform(Shape, WarpGateIndex));
		DishTilt->SetRelativeRotation(FRotator(0.0f, 0.0f, -WarpGateDishTiltDeg));
		USceneComponent* const GateParts[] = { WarpGate, DishYaw, DishTilt };
		for (USceneComponent* const Part : GateParts)
		{
			Part->SetVisibility(bWarpGatesVisible);
		}
	}
}

void ASKKBExpressway::PlaceTunnel(const SKKBExpresswayMath::FShape& Shape, const FVector& Axis,
	const FRotator& AxisRotation, const FExpresswayTubeSpan& TubeSpan, const double GateDistanceCm,
	const double FunnelClampCm, const double GateRadiusCm, const double TubeRadiusCm)
{
	// The tunnel is the real look: it is never hidden by the debug switches. No tunnel material means no tunnel
	// (unlike the glow slots, whose cleared material falls back to the mesh's own): the wall's mesh slot material is
	// the debug tube's, so the parts hide instead of showing it.
	UMaterialInstanceDynamic* const TunnelMid = GetTunnelMaterial();
	if (!TunnelMid)
	{
		if (TunnelWall)
		{
			TunnelWall->SetVisibility(false);
		}
		for (UProceduralMeshComponent* const Funnel : { TunnelFunnelA.Get(), TunnelFunnelB.Get() })
		{
			if (Funnel)
			{
				Funnel->ClearAllMeshSections();
				Funnel->SetVisibility(false);
			}
		}
		return;
	}

	// The wall keeps the debug tube's span rule. The funnels follow the debug funnels' rule plus a positive tube
	// radius: when the funnel clamps to half the distance the straight tube has no length, but the two cones still run
	// from each gate to the midpoint, so they stay.
	const bool bWallVisible = TubeSpan.bVisible;
	const bool bFunnelsVisible = GateDistanceCm >= 1.0 && FunnelClampCm >= 1.0 && TubeRadiusCm > 0.0;

	// The wall goes exactly where the debug tube goes; no transform is written when there is nothing to draw.
	if (TunnelWall)
	{
		TunnelWall->SetVisibility(bWallVisible);
		if (bWallVisible)
		{
			PlaceExpresswayTubeSpanMesh(TunnelWall, TubeSpan);
		}
	}
	const FExpresswayFunnelMesh FunnelMesh = MakeExpresswayFunnelMesh(GateRadiusCm, TubeRadiusCm, FunnelClampCm);
	PlaceExpresswayFunnelMesh(TunnelFunnelA, FunnelMesh, Shape.GateACm, AxisRotation, bFunnelsVisible);
	PlaceExpresswayFunnelMesh(TunnelFunnelB, FunnelMesh, Shape.GateBCm,
		FRotationMatrix::MakeFromZ(-Axis).Rotator(), bFunnelsVisible);

	// The one MID the wall and both funnels share, fed from the shape and this actor's Tunnel* numbers.
	// The material's around coordinate is the (SideDir, AxisDir x SideDir) frame the shape handles and the slide use.
	FVector SlideUp;
	FVector SideDir;
	SKKBExpresswayMath::SlideFrame(Axis, SlideUp, SideDir);
	SetExpresswayTunnelParameters(TunnelMid, Shape.GateACm, Axis, SideDir, GateDistanceCm / 100.0, TunnelColorA,
		TunnelColorB, TunnelOpacity, TunnelGlow, TunnelStreakDensity, TunnelSparkleDensity);
}

void ASKKBExpressway::DrawDebugShape() const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const SKKBExpresswayMath::FShape ExpresswayShape = GetShape();
	// The probe supplies the same fallback axis the math uses when both gates share a point.
	const FVector DrawAxis = SKKBExpresswayMath::Probe(ExpresswayShape, ExpresswayShape.GateACm).Axis;
	const FVector DrawReference = FMath::Abs(DrawAxis.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector;
	const FVector CircleY = FVector::CrossProduct(DrawAxis, DrawReference).GetSafeNormal();
	const FVector CircleZ = FVector::CrossProduct(DrawAxis, CircleY).GetSafeNormal();

	const FColor GateColour = FColor::Yellow;
	const FColor FieldColour(80, 200, 80);
	const FColor ProfileColour(60, 200, 255);
	const FColor AxisColour(200, 200, 200);

	// Both gates and the axis between them.
	DrawDebugCircle(World, ExpresswayShape.GateACm, ExpresswayShape.GateRadiusCm, 48, GateColour, false, -1.f, 0, 3.f, CircleY, CircleZ, false);
	DrawDebugCircle(World, ExpresswayShape.GateBCm, ExpresswayShape.GateRadiusCm, 48, GateColour, false, -1.f, 0, 3.f, CircleY, CircleZ, false);
	DrawDebugLine(World, ExpresswayShape.GateACm, ExpresswayShape.GateBCm, AxisColour, false, -1.f, 0, 2.f);

	// The two gate fields, each a sphere at its gate.
	DrawDebugSphere(World, ExpresswayShape.GateACm, static_cast<float>(ExpresswayShape.GateFieldRadiusCm), 32, FieldColour, false, -1.f, 0, 1.f);
	DrawDebugSphere(World, ExpresswayShape.GateBCm, static_cast<float>(ExpresswayShape.GateFieldRadiusCm), 32, FieldColour, false, -1.f, 0, 1.f);

	const double GateDistanceCm = FVector::Dist(ExpresswayShape.GateACm, ExpresswayShape.GateBCm);
	const double FunnelClampCm = SKKBExpresswayMath::FunnelCm(ExpresswayShape);
	if (GateDistanceCm >= 1.0 && FunnelClampCm > 0.0)
	{
		// A few rings along each funnel, where the corridor tapers from the gate radius to the tube radius.
		constexpr int32 FunnelRingCount = 4;
		for (int32 Ring = 1; Ring < FunnelRingCount; ++Ring)
		{
			const double RingFraction = static_cast<double>(Ring) / FunnelRingCount;
			for (const double RingAlongCm : { FunnelClampCm * RingFraction, GateDistanceCm - FunnelClampCm * RingFraction })
			{
				const double RingRadiusCm = SKKBExpresswayMath::ProfileRadiusCm(ExpresswayShape, RingAlongCm);
				if (RingRadiusCm > 0.0)
				{
					DrawDebugCircle(World, ExpresswayShape.GateACm + DrawAxis * RingAlongCm, RingRadiusCm, 32,
						ProfileColour, false, -1.f, 0, 2.f, CircleY, CircleZ, false);
				}
			}
		}
	}

	// The tube's field: a capsule around the mouth-to-mouth section, the region the tube pull reads. DrawCapsule's
	// HalfHeight includes the hemispheres, so add the field radius to reach this far past each mouth; a zero-length tube
	// (the funnel clamped to half the gates) is the midpoint sphere the math still reads.
	const double TubeLengthCm = GateDistanceCm - 2.0 * FunnelClampCm;
	if (TubeLengthCm >= 0.0 && ExpresswayShape.TubeFieldRadiusCm > 0.0)
	{
		const FVector CentreCm = ExpresswayShape.GateACm + (ExpresswayShape.GateBCm - ExpresswayShape.GateACm) * 0.5;
		DrawDebugCapsule(World, CentreCm,
			static_cast<float>(TubeLengthCm * 0.5 + ExpresswayShape.TubeFieldRadiusCm),
			static_cast<float>(ExpresswayShape.TubeFieldRadiusCm), FRotationMatrix::MakeFromZ(DrawAxis).ToQuat(),
			FieldColour, false, -1.f, 0, 1.f);
	}
#endif
}

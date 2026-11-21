#include "Expressway/SKKBExpressway.h"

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

DEFINE_LOG_CATEGORY_STATIC(LogSKKBExpressway, Log, All);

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
	 * The tube mesh and the engine's basic sphere are both 100 cm across, so a world radius in centimetres is a
	 * uniform scale of that radius over 50.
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

	/** An open flare in the arrays CreateMeshSection_LinearColor reads, built along local +Z. */
	struct FExpresswayFunnelMesh
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FProcMeshTangent> Tangents;
	};

	/**
	 * The tunnel funnel from a gate of the shape's gate radius to the tube's mouth at the tube radius: 16 bands (17
	 * rings, both ends included) and 64 segments, no caps. Each ring sits at LookProfileRadiusCm for the flare exponent,
	 * so the surface is the power flare the look draws: u^FlarePower from the gate (u = 1) to the mouth (u = 0), the
	 * trombone bell that meets the tube flat and flares hardest at the gate. Its normal follows that curved profile.
	 * Built along local +Z from the gate at z = 0 to the mouth at the clamped funnel length; gate B's funnel is the
	 * same curve, placed with its local +Z toward gate A. The triangle order follows the tube mesh's (the ring nearer
	 * the gate first, the ring further along second), so the tube material's front face is the outside.
	 */
	FExpresswayFunnelMesh MakeExpresswayFunnelMesh(const SKKBExpresswayMath::FShape& Shape, const double FlarePower)
	{
		constexpr int32 FunnelSegments = 64;
		constexpr int32 FunnelBands = 16;
		constexpr int32 FunnelRings = FunnelBands + 1;

		const double FunnelLengthCm = SKKBExpresswayMath::FunnelCm(Shape);

		FExpresswayFunnelMesh Mesh;
		Mesh.Vertices.Reserve(FunnelRings * FunnelSegments);
		Mesh.Normals.Reserve(FunnelRings * FunnelSegments);
		Mesh.UVs.Reserve(FunnelRings * FunnelSegments);
		Mesh.Tangents.Reserve(FunnelRings * FunnelSegments);
		Mesh.Triangles.Reserve(FunnelBands * FunnelSegments * 6);

		for (int32 Ring = 0; Ring < FunnelRings; ++Ring)
		{
			const double RadiusFraction = 1.0 - static_cast<double>(Ring) / static_cast<double>(FunnelBands);
			const double Flare = SKKBExpresswayLook::LookFlarePower(FlarePower);
			const double AlongCm = FunnelLengthCm * (1.0 - FMath::Pow(RadiusFraction, 1.0 / Flare));
			const double RadiusCm = SKKBExpresswayLook::LookProfileRadiusCm(Shape, AlongCm, FlarePower);
			// The drawn profile's own slope at this ring: the surface's outward normal's axial part is minus it, so
			// the radii and the normals always share one flare.
			const double SlopeCm = SKKBExpresswayLook::LookProfileSlope(Shape, AlongCm, FlarePower);

			for (int32 Segment = 0; Segment < FunnelSegments; ++Segment)
			{
				const double AngleRad = 2.0 * UE_DOUBLE_PI * static_cast<double>(Segment)
					/ static_cast<double>(FunnelSegments);
				const FVector Radial(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0);
				const FVector TangentX(-FMath::Sin(AngleRad), FMath::Cos(AngleRad), 0.0);
				const FVector Normal = FVector(Radial.X, Radial.Y, -SlopeCm).GetSafeNormal();
				Mesh.Vertices.Add(Radial * RadiusCm + FVector(0.0, 0.0, AlongCm));
				Mesh.Normals.Add(Normal);
				Mesh.UVs.Add(FVector2D(static_cast<double>(Segment) / FunnelSegments,
					static_cast<double>(Ring) / FunnelBands));
				Mesh.Tangents.Add(FProcMeshTangent(TangentX, false));
			}
		}

		for (int32 Band = 0; Band < FunnelBands; ++Band)
		{
			for (int32 Segment = 0; Segment < FunnelSegments; ++Segment)
			{
				const int32 Near0 = Band * FunnelSegments + Segment;
				const int32 Near1 = Band * FunnelSegments + (Segment + 1) % FunnelSegments;
				const int32 Far0 = (Band + 1) * FunnelSegments + Segment;
				const int32 Far1 = (Band + 1) * FunnelSegments + (Segment + 1) % FunnelSegments;
				// The tube mesh's winding: (this column's near ring, the next column's far ring, the next column's
				// near ring).
				Mesh.Triangles.Add(Near0);
				Mesh.Triangles.Add(Far1);
				Mesh.Triangles.Add(Near1);
				Mesh.Triangles.Add(Near0);
				Mesh.Triangles.Add(Far0);
				Mesh.Triangles.Add(Far1);
			}
		}
		return Mesh;
	}

	/** What every drawing-only look component shares: no collision, no shadows, no navigation, hidden until placed. */
	void ConfigureLookComponent(UPrimitiveComponent* Component)
	{
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetGenerateOverlapEvents(false);
		Component->SetCanEverAffectNavigation(false);
		Component->SetCastShadow(false);
		Component->SetVisibility(false);
	}

	/**
	 * Puts one funnel flare on a procedural mesh component: no section when it has nothing to draw, otherwise the flare
	 * built along the component's local +Z from the gate at its origin to the mouth at the shape's clamped funnel
	 * length. The tunnel's two entrances are the same flare, so both go through here.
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
	 * mesh to the span's radius and length. The tunnel wall and the tube field's cylinder are the same span, so both
	 * placements read the same numbers.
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

	// The tube mesh is an open 100 cm tall, 100 cm across cylinder along its local Z, so PlaceTunnel scales it to the
	// span and the tube field's cylinder does the same. The field shells use the engine's 100 cm sphere.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TubeAssetFinder(
		TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube"));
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
		TEXT("/Game/Expressway/Tunnel/MI_SKKBTunnelWall.MI_SKKBTunnelWall"));

	TubeMeshAsset = TubeAssetFinder.Object;
	FieldMaterial = FieldMaterialAssetFinder.Object;
	WarpGateRingMesh = WarpGateRingAssetFinder.Object;
	WarpGateDishYawMesh = WarpGateDishYawAssetFinder.Object;
	WarpGateDishTiltMesh = WarpGateDishTiltAssetFinder.Object;
	WarpGateEnergyMaterial = WarpGateEnergyMaterialFinder.Object;
	WarpGateLampMaterial = WarpGateLampMaterialFinder.Object;
	TunnelWallMaterial = TunnelWallMaterialFinder.Object;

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

	// The tunnel wall is the open cylinder the tube field also uses, wearing the shared translucent material. Its
	// translucency sorts under the trails and speed lines so they stay readable over it from inside.
	TunnelWall = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TunnelWall"));
	TunnelWall->SetupAttachment(GetRootComponent());
	TunnelWall->SetStaticMesh(TubeMeshAsset);
	ConfigureLookComponent(TunnelWall);
	TunnelWall->TranslucencySortPriority = -1;

	// Transient default subobjects need the attachment repair in PreRegisterAllComponents after world duplication.
	TunnelFunnelA = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TunnelFunnelA"));
	TunnelFunnelA->SetFlags(RF_Transient);
	TunnelFunnelA->bUseComplexAsSimpleCollision = false;
	TunnelFunnelA->SetupAttachment(GetRootComponent());
	ConfigureLookComponent(TunnelFunnelA);
	TunnelFunnelA->TranslucencySortPriority = -1;

	TunnelFunnelB = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("TunnelFunnelB"));
	TunnelFunnelB->SetFlags(RF_Transient);
	TunnelFunnelB->bUseComplexAsSimpleCollision = false;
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

void ASKKBExpressway::PreRegisterAllComponents()
{
	// Whole-level PIE duplication can leave these transient subobjects attached to the Blueprint CDO's root.
	USceneComponent* const ActorRoot = GetRootComponent();
	for (UProceduralMeshComponent* const Funnel : { TunnelFunnelA.Get(), TunnelFunnelB.Get() })
	{
		if (!Funnel || !ActorRoot || Funnel->IsRegistered()) continue;
		USceneComponent* const Parent = Funnel->GetAttachParent();
		if (Parent && (Parent->IsTemplate() || Parent->GetOwner() != this))
		{
			UE_LOG(LogSKKBExpressway, Verbose, TEXT("Reattaching %s from %s to %s"),
				*GetPathNameSafe(Funnel), *GetPathNameSafe(Parent), *GetPathNameSafe(ActorRoot));
			Funnel->SetupAttachment(ActorRoot);
		}
	}
	Super::PreRegisterAllComponents();
}

void ASKKBExpressway::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	// Funnel sections are not saved, so rebuild them on every registration: editor load, cooked game, streaming,
	// spawn and re-registration.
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
	// The gravity-range cvar is read every frame in game worlds, so it follows without a placement.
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

void ASKKBExpressway::ApplyLookAssets()
{
	// The look is actor-editable, so every placement applies it to the components: a planner can swap a mesh or a
	// material and see it at once.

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

	// The tunnel wears one MID of TunnelWallMaterial, shared by the wall and both funnels, on the open cylinder
	// TubeMeshAsset names. Clearing the material removes the MID, and PlaceTunnel then hides the wall and both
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

	// The tube field's cylinder is the same open cylinder the tunnel wall uses, so it follows a swapped mesh like the
	// wall.
	if (TubeFieldCylinder)
	{
		TubeFieldCylinder->SetStaticMesh(TubeMeshAsset);
	}
}

void ASKKBExpressway::UpdateFieldVisibility()
{
	const UWorld* World = GetWorld();
	const bool bGameWorld = World && World->IsGameWorld();
	// Play decides from the in-play switch and the cvar; the editor viewport (and an actor with no world yet) from
	// the editor switch, which the in-play switch also turns on there.
	const bool bShown = bGameWorld
		? (bShowGravityRange || CVarExpresswayShowFields.GetValueOnGameThread() != 0)
		: (bShowGravityRangeInEditor || bShowGravityRange);
	const uint32 VisibleMask = bShown ? FieldShellMask : 0u;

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

void ASKKBExpressway::PlaceTubeMesh()
{
	ApplyLookAssets();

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

	// The Polyfork warp gate at each gate, dish and all, and the translucent tunnel wall with its two funnels.
	PlaceWarpGates(ExpresswayShape);
	PlaceTunnel(ExpresswayShape, Axis, AxisRotation, TubeSpan, GateDistanceCm, FunnelClampCm, TubeRadiusCm);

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
}

void ASKKBExpressway::PlaceWarpGates(const SKKBExpresswayMath::FShape& Shape)
{
	const double GateDistanceCm = FVector::Dist(Shape.GateACm, Shape.GateBCm);
	// The warp gates' rule: under a centimetre there is no gate to stand one on, and a zero opening has no gate.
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
		// the slide) and its uniform scale makes WarpGateMeshOpeningRadiusCm match the gate radius. The dish parts
		// hang from its sockets; the yaw keeps its spin across a placement, the tilt is the actor's number (negative
		// roll raises the dish's +Y opening towards the ring's +Z).
		WarpGate->SetWorldTransform(
			SKKBExpresswayLook::WarpGateTransform(Shape, WarpGateIndex, WarpGateMeshOpeningRadiusCm));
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
	const double FunnelClampCm, const double TubeRadiusCm)
{
	// No tunnel material means no tunnel (unlike the glow slots, whose cleared material falls back to the mesh's own):
	// clearing the material clears the wall component's override, and the mesh's own slot is empty, so without the hide
	// the wall would fall back to the engine's default material. The parts hide instead.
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

	// The wall keeps the tube span's rule. The funnels run from each gate with a positive tube radius: when the funnel
	// clamps to half the distance the straight tube has no length, but the two flares still run from each gate to the
	// midpoint, so they stay.
	const bool bWallVisible = TubeSpan.bVisible;
	const bool bFunnelsVisible = GateDistanceCm >= 1.0 && FunnelClampCm >= 1.0 && TubeRadiusCm > 0.0;

	// The wall goes exactly where the span is; no transform is written when there is nothing to draw.
	if (TunnelWall)
	{
		TunnelWall->SetVisibility(bWallVisible);
		if (bWallVisible)
		{
			PlaceExpresswayTubeSpanMesh(TunnelWall, TubeSpan);
		}
	}
	// The look's power flare, built only when there is one to draw. Gate B wears the same mesh turned 180 degrees,
	// because its funnel is the same curve.
	const FExpresswayFunnelMesh FunnelMesh = bFunnelsVisible
		? MakeExpresswayFunnelMesh(Shape, static_cast<double>(TunnelFunnelFlare))
		: FExpresswayFunnelMesh();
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

#include "Expressway/SKKBExpressway.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The drawn tube's span in world centimetres: its centre, direction, length and radius. */
	struct FExpresswayTubeSpan
	{
		FVector CentreCm = FVector::ZeroVector;
		FVector Axis = FVector::ForwardVector;
		double LengthCm = 0.0;
		double RadiusCm = 0.0;
		bool bVisible = false;
	};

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

	// The tube mesh is an open 100 cm tall, 100 cm across cylinder along its local Z, so PlaceTubeMesh scales it to
	// the span the way it scaled the engine's cylinder. The markers are drawn on the engine's 100 cm plane.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> TubeAssetFinder(
		TEXT("/Game/Expressway/SM_ExpresswayTube.SM_ExpresswayTube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> TubeMaterialFinder(
		TEXT("/Game/Expressway/M_ExpresswayTube.M_ExpresswayTube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MarkerMaterialFinder(
		TEXT("/Game/Expressway/M_ExpresswayMarker.M_ExpresswayMarker"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MarkerAssetFinder(
		TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<USKKBExpresswayTuning> SharedTuning(
		TEXT("/Game/Expressway/DA_ExpresswayTuning.DA_ExpresswayTuning"));

	TubeMeshAsset = TubeAssetFinder.Object;
	TubeMaterial = TubeMaterialFinder.Object;
	MarkerMaterial = MarkerMaterialFinder.Object;

	TubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeMesh"));
	TubeMesh->SetupAttachment(GetRootComponent());
	TubeMesh->SetStaticMesh(TubeMeshAsset);
	TubeMesh->SetMaterial(0, TubeMaterial);
	TubeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TubeMesh->SetGenerateOverlapEvents(false);
	TubeMesh->SetCanEverAffectNavigation(false);
	TubeMesh->SetCastShadow(false);
	TubeMesh->SetVisibility(false);

	Markers = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Markers"));
	Markers->SetupAttachment(GetRootComponent());
	Markers->SetStaticMesh(MarkerAssetFinder.Object);
	Markers->SetMaterial(0, MarkerMaterial);
	Markers->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Markers->SetGenerateOverlapEvents(false);
	Markers->SetCanEverAffectNavigation(false);
	Markers->SetCastShadow(false);
	Markers->SetVisibility(false);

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
	// PIE-duplicated and cooked levels skip construction scripts, so OnConstruction has not seen the tuning this play
	// session reads: place the tube again from the live numbers. Idempotent, and it keeps the drawing in step with
	// GetShape() after a planner edits the asset in an open level.
	PlaceTubeMesh();
}

void ASKKBExpressway::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (World && World->IsGameWorld() && CVarExpresswayShow.GetValueOnGameThread() != 0)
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
	const USKKBExpresswayTuning& ExpresswayNumbers = GetTuning();
	const FTransform ExpresswayTransform = GetActorTransform();

	SKKBExpresswayMath::FShape ExpresswayShape;
	ExpresswayShape.GateACm = ExpresswayTransform.TransformPosition(GateA);
	ExpresswayShape.GateBCm = ExpresswayTransform.TransformPosition(GateB);
	ExpresswayShape.GateRadiusCm = static_cast<double>(ExpresswayNumbers.GateRadiusM) * 100.0;
	ExpresswayShape.GateFieldRadiusCm = static_cast<double>(ExpresswayNumbers.GateFieldRadiusM) * 100.0;
	ExpresswayShape.FunnelLengthCm = static_cast<double>(ExpresswayNumbers.FunnelLengthM) * 100.0;
	ExpresswayShape.TubeRadiusCm = static_cast<double>(ExpresswayNumbers.TubeRadiusM) * 100.0;
	ExpresswayShape.TubeFieldRadiusCm = static_cast<double>(ExpresswayNumbers.TubeFieldRadiusM) * 100.0;
	return ExpresswayShape;
}

int32 ASKKBExpressway::GetMarkerCount() const
{
	return Markers ? Markers->GetInstanceCount() : 0;
}

void ASKKBExpressway::PlaceTubeMesh()
{
	if (!TubeMesh || !Markers)
	{
		return;
	}

	// The look is actor-editable, so every placement applies it to the components: a planner can swap the tube's
	// mesh or either material and see it at once.
	TubeMesh->SetStaticMesh(TubeMeshAsset);
	TubeMesh->SetMaterial(0, TubeMaterial);
	Markers->SetMaterial(0, MarkerMaterial);

	const FExpresswayTubeSpan TubeSpan = MakeExpresswayTubeSpan(GetShape());
	TubeMesh->SetVisibility(TubeSpan.bVisible);
	Markers->SetVisibility(TubeSpan.bVisible);
	Markers->ClearInstances();
	if (!TubeSpan.bVisible)
	{
		TubeMesh->UpdateBounds();
		return;
	}

	// The cylinder is 100 cm across, so its radius is 50 cm, and 100 cm tall: scale it to the tube radius and the span.
	TubeMesh->SetWorldLocationAndRotation(TubeSpan.CentreCm, FRotationMatrix::MakeFromZ(TubeSpan.Axis).Rotator());
	TubeMesh->SetWorldScale3D(FVector(TubeSpan.RadiusCm / 50.0, TubeSpan.RadiusCm / 50.0, TubeSpan.LengthCm / 100.0));
	TubeMesh->UpdateBounds();

	// The markers are placed from the same span as the tube, so the two cannot drift apart.
	TArray<FTransform> MarkerTransforms;
	AppendExpresswayMarkerTransforms(TubeSpan, static_cast<double>(MarkerSpacingM) * 100.0,
		static_cast<double>(MarkerSizeM) * 100.0, MarkerTransforms);
	Markers->AddInstances(MarkerTransforms, false, true);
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

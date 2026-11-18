#include "Expressway/SKKBExpressway.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "HAL/IConsoleManager.h"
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

	// The engine's cylinder is 100 cm tall and 100 cm across, along its local Z: PlaceTubeMesh scales it to the span.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(
		TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<USKKBExpresswayTuning> SharedTuning(
		TEXT("/Game/Expressway/DA_ExpresswayTuning.DA_ExpresswayTuning"));

	TubeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TubeMesh"));
	TubeMesh->SetupAttachment(GetRootComponent());
	TubeMesh->SetStaticMesh(CylinderMesh.Object);
	TubeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TubeMesh->SetGenerateOverlapEvents(false);
	TubeMesh->SetCanEverAffectNavigation(false);
	TubeMesh->SetCastShadow(false);
	TubeMesh->SetVisibility(false);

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

void ASKKBExpressway::PlaceTubeMesh()
{
	if (!TubeMesh)
	{
		return;
	}

	const FExpresswayTubeSpan TubeSpan = MakeExpresswayTubeSpan(GetShape());
	TubeMesh->SetVisibility(TubeSpan.bVisible);
	if (!TubeSpan.bVisible)
	{
		return;
	}

	// The cylinder is 100 cm across, so its radius is 50 cm, and 100 cm tall: scale it to the tube radius and the span.
	TubeMesh->SetWorldLocationAndRotation(TubeSpan.CentreCm, FRotationMatrix::MakeFromZ(TubeSpan.Axis).Rotator());
	TubeMesh->SetWorldScale3D(FVector(TubeSpan.RadiusCm / 50.0, TubeSpan.RadiusCm / 50.0, TubeSpan.LengthCm / 100.0));
	TubeMesh->UpdateBounds();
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

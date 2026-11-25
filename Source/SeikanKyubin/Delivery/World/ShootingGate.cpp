#include "Delivery/World/ShootingGate.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/SpecialCargoRunComponent.h"
#include "Delivery/World/ShootingGateMath.h"
#include "Delivery/World/ShootingGateShapeComponent.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Flight/Game/SKKBGameState.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"

namespace
{
	const TCHAR* const GlowIntensityParameter = TEXT("Intensity");
	const TCHAR* const GlowColorParameter = TEXT("Color");
	const TCHAR* const StarLineWidthParameter = TEXT("LineWidth");

	/** Half the side of the engine's Plane mesh, cm. */
	constexpr float StarMeshHalfSizeCm = 50.f;

	/** The Plane faces its +Z; pitch -90 turns that onto the gate's axis, +X, about which the star then turns. */
	FQuat StarRotation(float AngleDeg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(AngleDeg)) * FRotator(-90.0, 0.0, 0.0).Quaternion();
	}
}

AShootingGate::AShootingGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	ShapeMarker = CreateDefaultSubobject<UShootingGateShapeComponent>(TEXT("ShapeMarker"));

	Ring = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ring"));
	Ring->SetupAttachment(RootComponent);
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetGenerateOverlapEvents(false);
	// The ring mesh's front, which is its opening's axis, is local +Y; yaw -90 turns it onto the gate's +X.
	Ring->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> RingFinder(
		TEXT("/Game/Expressway/Gate/SM_SKKBWarpGateRing.SM_SKKBWarpGateRing"));
	if (RingFinder.Succeeded())
	{
		Ring->SetStaticMesh(RingFinder.Object);
	}

	Star = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Star"));
	Star->SetupAttachment(RootComponent);
	Star->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Star->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneFinder.Succeeded())
	{
		Star->SetStaticMesh(PlaneFinder.Object);
	}
}

void AShootingGate::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const bool bHasRadius = Tuning && Tuning->OpeningRadiusCm > 0.f;
	Ring->SetRelativeScale3D(FVector(bHasRadius ? Tuning->OpeningRadiusCm / RingMeshOpeningRadiusCm : 1.f));
	ApplyStarLook();
}

void AShootingGate::ApplyStarLook()
{
	const bool bHasStar = Tuning && Tuning->OpeningRadiusCm > 0.f && Tuning->StarMaterial && Tuning->StarRadiusShare > 0.f;
	Star->SetVisibility(bHasStar);
	Star->SetRelativeRotation(StarRotation(StarAngleDeg));
	if (bHasStar)
	{
		Star->SetRelativeScale3D(FVector(Tuning->OpeningRadiusCm * Tuning->StarRadiusShare / StarMeshHalfSizeCm));
		Star->SetMaterial(0, Tuning->StarMaterial);
	}
}

void AShootingGate::BeginPlay()
{
	Super::BeginPlay();

	if (UDeliveryRouterComponent* Router = FindRouter())
	{
		Router->RegisterShootingGate(this);
	}
	// A play world copies the editor's actor without running its construction again, which may predate a tuning edit.
	ApplyStarLook();
	CreateFlashMaterials();
}

void AShootingGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDeliveryRouterComponent* Router = FindRouter())
	{
		Router->UnregisterShootingGate(this);
	}
	BindToPlayerShip(nullptr);
	Super::EndPlay(EndPlayReason);
}

void AShootingGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	if (Ship != BoundShip.Get())
	{
		BindToPlayerShip(Ship);
	}
	AdvanceRoll(DeltaSeconds);
	AdvanceStarAndFlash(DeltaSeconds);

#if ENABLE_DRAW_DEBUG
	if (Tuning && !IsActorBeingDestroyed())
	{
		DrawDebugCircle(GetWorld(), GetActorLocation(), Tuning->OpeningRadiusCm, 48, FColor::Cyan, false, -1.f, SDPG_World,
			5.f, GetActorRightVector(), GetActorUpVector(), false);
	}
#endif
}

void AShootingGate::CheckShipCrossing(APawn& Ship)
{
	if (!Tuning)
	{
		if (!bWarnedNoTuning)
		{
			bWarnedNoTuning = true;
			UE_LOG(LogSpecialCargo, Warning, TEXT("Shooting gate %s has no Tuning; it launches nothing"), *GetName());
		}
		return;
	}

	const FVector ShipLocation = Ship.GetActorLocation();
	const FVector SegmentStart = TrackedShip.Get() == &Ship ? LastShipLocation : ShipLocation;
	TrackedShip = &Ship;
	LastShipLocation = ShipLocation;

	AFlightShipPawn* FlightShip = Cast<AFlightShipPawn>(&Ship);
	const ShootingGateMath::FDisc Disc{ GetActorLocation(), GetActorForwardVector(), Tuning->OpeningRadiusCm };
	const EGateCrossing Crossing = ShootingGateMath::Crossing(SegmentStart, ShipLocation, Disc);
	if (Crossing != EGateCrossing::None)
	{
		bSnapCoolingDown = true;
		ReportCrossing(Ship, FlightShip, Crossing);
	}
	if (FlightShip)
	{
		UpdateSnap(*FlightShip);
	}
}

void AShootingGate::ReportCrossing(APawn& Ship, AFlightShipPawn* FlightShip, EGateCrossing Crossing)
{
	UDeliveryRouterComponent* Router = FindRouter();
	const bool bLaunched = Crossing == EGateCrossing::AlongAxis && Router
		&& Router->ReportGatePass(&Ship, GetActorLocation(), Ship.GetActorForwardVector());
	const bool bBoosted = FlightShip && Tuning->BoostSpeedMs > 0.f;
	if (bBoosted)
	{
		FlightShip->AddVelocityImpulse(GetActorForwardVector() * static_cast<double>(Crossing) * Tuning->BoostSpeedMs);
	}
	if (Crossing == EGateCrossing::AlongAxis)
	{
		Charge = 1.f;
		if (FlightShip)
		{
			StartRoll(*FlightShip);
		}
	}
	UE_LOG(LogSpecialCargo, Log, TEXT("Ship crossed shooting gate %s %s the axis; cargo %s; boost %.0f m/s"), *GetName(),
		Crossing == EGateCrossing::AlongAxis ? TEXT("along") : TEXT("against"), bLaunched ? TEXT("launched") : TEXT("not launched"),
		bBoosted ? Tuning->BoostSpeedMs : 0.f);
}

void AShootingGate::UpdateSnap(AFlightShipPawn& Ship)
{
	const ShootingGateMath::FSnap Snap{ GetActorLocation(), GetActorForwardVector(), Tuning->OpeningRadiusCm,
		Tuning->FieldRadiusCm, Tuning->CenteringTimeS, Tuning->CenteringLeadS, Tuning->MaxPullSpeedMs };
	const FVector Location = Ship.GetActorLocation();
	const FVector VelocityCmS = Ship.GetFlightVelocity();
	const double Depth = ShootingGateMath::FieldDepth(Location, Snap);
	if (Depth <= 0.0)
	{
		bSnapCoolingDown = false;
	}
	if (bSnapCoolingDown || Depth <= 0.0 || !ShootingGateMath::IsApproaching(Location, VelocityCmS, Snap))
	{
		ReleasePull();
		return;
	}

	const double Strength = ShootingGateMath::PullStrength(Tuning->PullCurve.GetRichCurveConst(), Depth);
	Ship.SetCarryVelocity(SKKBShipReasons::ShootingGatePull, ShootingGateMath::PullTargetMs(Location, VelocityCmS, Snap),
		static_cast<float>(Tuning->MaxPullAccelMs2 * Strength));
	if (Tuning->AlignAssist > 0.f)
	{
		const FVector2D Bias = ShootingGateMath::AlignBias(Ship.GetFlightForward(),
			ShootingGateMath::TravelDirection(Location, Snap), Tuning->AlignAssist, Tuning->AlignFullErrorDeg);
		Ship.SetSteerBias(SKKBShipReasons::ShootingGateAlign, static_cast<float>(Bias.X), static_cast<float>(Bias.Y));
	}
	PulledShip = &Ship;
	ChargeWithSnap(Location);
}

void AShootingGate::ReleasePull()
{
	if (AFlightShipPawn* Ship = PulledShip.Get())
	{
		Ship->ClearCarryVelocity(SKKBShipReasons::ShootingGatePull);
		Ship->ClearSteerBias(SKKBShipReasons::ShootingGateAlign);
	}
	PulledShip.Reset();
	SnapStartDistanceCm.Reset();
}

void AShootingGate::ForgetShipLocation()
{
	TrackedShip.Reset();
}

void AShootingGate::AdvanceRoll(float DeltaSeconds)
{
	AFlightShipPawn* Ship = RolledShip.Get();
	if (!Ship)
	{
		return;
	}
	RollElapsedS += DeltaSeconds;
	if (RollElapsedS >= Tuning->RollDurationS)
	{
		StopRoll();
		return;
	}
	const float AngleDeg = UKismetMathLibrary::Ease(0.f, 360.f * Tuning->RollLaps, RollElapsedS / Tuning->RollDurationS,
		Tuning->RollEaseFunc);
	// Roll right is negative about the control frame's nose.
	const FVector RollAxis = Tuning->RollDirection == EGateRollDirection::Right ? -FVector::ForwardVector : FVector::ForwardVector;
	Ship->SetVisualRotationOffset(FQuat(RollAxis, FMath::DegreesToRadians(AngleDeg)));
}

void AShootingGate::StartRoll(AFlightShipPawn& Ship)
{
	if (Tuning->RollLaps <= 0)
	{
		return;
	}
	if (const ASKKBShipPawn* SKKBShip = Cast<ASKKBShipPawn>(&Ship))
	{
		SKKBShip->CargoHandoverMotion->EndSpin();
	}
	RolledShip = &Ship;
	RollElapsedS = 0.f;
	AdvanceRoll(0.f);
}

void AShootingGate::ChargeWithSnap(const FVector& ShipLocation)
{
	const double DistanceBeforeDiscCm = -FVector::DotProduct(ShipLocation - GetActorLocation(), GetActorForwardVector());
	if (DistanceBeforeDiscCm <= 0.0)
	{
		return;
	}
	if (!SnapStartDistanceCm.IsSet())
	{
		SnapStartDistanceCm = DistanceBeforeDiscCm;
	}
	const double ApproachCharge =
		ShootingGateMath::ApproachCharge(DistanceBeforeDiscCm, SnapStartDistanceCm.GetValue(), Tuning->ChargeExponent);
	Charge = FMath::Max(Charge, static_cast<float>(ApproachCharge));
}

void AShootingGate::CreateFlashMaterials()
{
	FlashMaterials.Reset();
	for (int32 Slot = 0; Slot < Ring->GetNumMaterials(); ++Slot)
	{
		const UMaterialInterface* Material = Ring->GetMaterial(Slot);
		FGateFlashMaterial Glow;
		if (Material && Material->GetScalarParameterValue(GlowIntensityParameter, Glow.Intensity)
			&& Material->GetVectorParameterValue(GlowColorParameter, Glow.Color))
		{
			Glow.Material = Ring->CreateAndSetMaterialInstanceDynamic(Slot);
			FlashMaterials.Add(Glow);
		}
	}
	if (Star->IsVisible())
	{
		FGateFlashMaterial StarGlow;
		StarGlow.Material = Star->CreateAndSetMaterialInstanceDynamic(0);
		StarGlow.Intensity = Tuning->StarIntensity;
		StarGlow.Color = Tuning->StarColor;
		StarGlow.Material->SetScalarParameterValue(StarLineWidthParameter, Tuning->StarLineWidth);
		FlashMaterials.Add(StarGlow);
	}
	AdvanceStarAndFlash(0.f);
}

void AShootingGate::AdvanceStarAndFlash(float DeltaSeconds)
{
	if (!Tuning)
	{
		return;
	}
	if (!SnapStartDistanceCm.IsSet())
	{
		Charge *= Tuning->ChargeDecayS > 0.f ? FMath::Exp(-DeltaSeconds / Tuning->ChargeDecayS) : 0.f;
	}
	const float SpinDegS = FMath::Lerp(Tuning->IdleSpinDegS, Tuning->PeakSpinDegS, Charge);
	StarAngleDeg = FMath::Fmod(StarAngleDeg + SpinDegS * DeltaSeconds, 360.f);
	Star->SetRelativeRotation(StarRotation(StarAngleDeg));

	const float IntensityScale = FMath::Lerp(1.f, Tuning->FlashIntensityScale, Charge);
	for (const FGateFlashMaterial& Glow : FlashMaterials)
	{
		Glow.Material->SetScalarParameterValue(GlowIntensityParameter, Glow.Intensity * IntensityScale);
		Glow.Material->SetVectorParameterValue(GlowColorParameter, FMath::Lerp(Glow.Color, FLinearColor::White, Charge * Tuning->FlashWhiteShare));
	}
}

void AShootingGate::StopRoll()
{
	if (AFlightShipPawn* Ship = RolledShip.Get())
	{
		Ship->SetVisualRotationOffset(FQuat::Identity);
	}
	RolledShip.Reset();
}

void AShootingGate::HandleBeforeCommand(float /*DeltaSeconds*/)
{
	if (ASKKBShipPawn* Ship = BoundShip.Get())
	{
		CheckShipCrossing(*Ship);
	}
}

void AShootingGate::HandleShipReset()
{
	ReleasePull();
	StopRoll();
	bSnapCoolingDown = false;
	ForgetShipLocation();
}

void AShootingGate::BindToPlayerShip(ASKKBShipPawn* Ship)
{
	ReleasePull();
	StopRoll();
	if (ASKKBShipPawn* OldShip = BoundShip.Get())
	{
		OldShip->OnReset.RemoveDynamic(this, &AShootingGate::HandleShipReset);
		OldShip->OnBeforeCommand.Remove(BeforeCommandHandle);
	}
	BeforeCommandHandle.Reset();
	BoundShip = Ship;
	if (Ship)
	{
		Ship->OnReset.AddDynamic(this, &AShootingGate::HandleShipReset);
		// The ship steps the gate between shaping its stick and building its command, so the snap's levers fly this frame.
		BeforeCommandHandle = Ship->OnBeforeCommand.AddUObject(this, &AShootingGate::HandleBeforeCommand);
	}
	bSnapCoolingDown = false;
	ForgetShipLocation();
}

UDeliveryRouterComponent* AShootingGate::FindRouter() const
{
	const ASKKBGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ASKKBGameState>() : nullptr;
	return GameState ? GameState->GetDeliveryRouter() : nullptr;
}

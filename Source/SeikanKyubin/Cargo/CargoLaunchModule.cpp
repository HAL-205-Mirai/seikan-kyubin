#include "Cargo/CargoLaunchModule.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Cargo/CargoRing.h"
#include "EnhancedInputComponent.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"

namespace CargoLaunchTargets
{
	double SurfaceDistanceCm(const FVector& ShipLocation, const UCargoReceiverComponent& Receiver)
	{
		return FVector::Dist(ShipLocation, Receiver.GetComponentLocation()) - Receiver.SurfaceRadiusCm;
	}

	bool IsEligible(const FVector& ShipLocation, const UCargoReceiverComponent& Receiver, const ACargoRing& Ring, const double RangeCm)
	{
		return Receiver.AcceptsCargo() && Ring.HasCargoOf(Receiver.Colour) && SurfaceDistanceCm(ShipLocation, Receiver) <= RangeCm;
	}
}

UCargoReceiverComponent* CargoLaunchTargets::PickAutoSendTarget(const FVector& ShipLocation, TConstArrayView<UCargoReceiverComponent*> Receivers, const ACargoRing& Ring, const double RangeCm)
{
	UCargoReceiverComponent* Nearest = nullptr;
	double NearestCm = TNumericLimits<double>::Max();
	for (UCargoReceiverComponent* Receiver : Receivers)
	{
		const double DistanceCm = SurfaceDistanceCm(ShipLocation, *Receiver);
		if (IsEligible(ShipLocation, *Receiver, Ring, RangeCm) && DistanceCm < NearestCm)
		{
			Nearest = Receiver;
			NearestCm = DistanceCm;
		}
	}
	return Nearest;
}

UCargoReceiverComponent* CargoLaunchTargets::PickShootTarget(const FVector& ShipLocation, TConstArrayView<FShootCandidate> Candidates, const FVector2f& ViewportCentrePx, const ACargoRing& Ring, const double RangeCm)
{
	UCargoReceiverComponent* Nearest = nullptr;
	float NearestPx = TNumericLimits<float>::Max();
	for (const FShootCandidate& Candidate : Candidates)
	{
		const float DistancePx = FVector2f::Distance(Candidate.ScreenPos, ViewportCentrePx);
		if (IsEligible(ShipLocation, *Candidate.Receiver, Ring, RangeCm) && DistancePx < NearestPx)
		{
			Nearest = Candidate.Receiver;
			NearestPx = DistancePx;
		}
	}
	return Nearest;
}

UCargoLaunchModule::UCargoLaunchModule()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCargoLaunchModule::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	ACargoRing* Ring = Ship ? Ship->GetCargoRing() : nullptr;
	const UCargoReceiverSubsystem* Receivers = GetWorld()->GetSubsystem<UCargoReceiverSubsystem>();
	if (!Ring || !Receivers || !Ring->GetTuning().bAutoSendNearby || !Ring->IsLaunchReady())
	{
		return;
	}
	if (UCargoReceiverComponent* Target = CargoLaunchTargets::PickAutoSendTarget(Ship->GetActorLocation(), Receivers->GetReceivers(), *Ring, Ring->GetTuning().AutoSendRangeM * 100.0))
	{
		Ring->TryLaunchAt(*Target);
	}
}

void UCargoLaunchModule::BindShipInput_Implementation(UEnhancedInputComponent* Input)
{
	if (LaunchAction)
	{
		Input->BindAction(LaunchAction, ETriggerEvent::Triggered, this, &UCargoLaunchModule::ShootOnButton);
	}
}

void UCargoLaunchModule::ShootOnButton()
{
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	ACargoRing* Ring = Ship ? Ship->GetCargoRing() : nullptr;
	const APlayerController* Controller = Ship ? Cast<APlayerController>(Ship->GetController()) : nullptr;
	if (!Ring || !Controller || !Ring->GetTuning().bShootOnButton || !Ring->IsLaunchReady())
	{
		return;
	}
	int32 ViewportWidth = 0;
	int32 ViewportHeight = 0;
	Controller->GetViewportSize(ViewportWidth, ViewportHeight);
	ShootAtViewport(*Controller, FVector2f(ViewportWidth, ViewportHeight));
}

void UCargoLaunchModule::ShootAtViewport(const APlayerController& Controller, const FVector2f& ViewportSize)
{
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwner());
	ACargoRing* Ring = Ship ? Ship->GetCargoRing() : nullptr;
	if (!Ring)
	{
		return;
	}
	const UShipCargoTuning& Tuning = Ring->GetTuning();
	const TArray<FShootCandidate> Candidates = Ship->GetTargetingComponent()->FindShootCandidates(Controller, FVector2f(Tuning.ShootAreaHalfSize), Tuning.ShootAreaCornerRatio);
	if (UCargoReceiverComponent* Target = CargoLaunchTargets::PickShootTarget(Ship->GetActorLocation(), Candidates, ViewportSize * 0.5f, *Ring, Tuning.ShootRangeM * 100.0))
	{
		Ring->TryLaunchAt(*Target);
	}
}

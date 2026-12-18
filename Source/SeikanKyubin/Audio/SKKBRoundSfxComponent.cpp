#include "Audio/SKKBRoundSfxComponent.h"

#include "Algo/Count.h"
#include "Audio/SKKBSfx.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoReceiverSubsystem.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Delivery/Orders/NoContactRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Presentation/DestinationGuideWorld.h"
#include "Delivery/Presentation/SlowMotionComponent.h"
#include "Delivery/Presentation/SlowMotionPreset.h"
#include "Delivery/Presentation/CargoShotMotion.h"
#include "Delivery/Presentation/CargoShotCapture.h"
#include "GameFramework/WorldSettings.h"
#include "Delivery/Round/CargoShotComponent.h"
#include "Delivery/Round/DeliveryEventsComponent.h"
#include "Delivery/Round/DeliveryRouterComponent.h"
#include "Delivery/Round/DeliveryTags.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "Engine/World.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Ship/SKKBShipPawn.h"

namespace
{
FGameplayTag CargoTypeOf(const FDeliveryFact& Fact)
{
	const UCargoTypeDefinition* CargoType = Fact.CargoType.Get();
	return CargoType ? CargoType->TypeId : FGameplayTag();
}

float Share(float Left, float Whole)
{
	return Whole > 0.f ? FMath::Clamp(Left / Whole, 0.f, 1.f) : 0.f;
}
}

FSKKBRulePhase SKKBCarryRules::FromMinSpeed(const UMinSpeedRule& Rule)
{
	const MinSpeedRule::FState& State = Rule.GetState();
	FSKKBRulePhase Phase;
	Phase.bArming = State.Phase == MinSpeedRule::EPhase::Arming;
	Phase.bWarning = State.Phase == MinSpeedRule::EPhase::Below;
	Phase.WarningLeft01 = Share(MinSpeedRule::GraceLeftS(State, Rule.GetParams()), Rule.GraceSeconds);
	Phase.bFailed = State.Phase == MinSpeedRule::EPhase::Failed;
	return Phase;
}

FSKKBRulePhase SKKBCarryRules::FromTimeLimit(const UTimeLimitRule& Rule, float WarningLeadSeconds)
{
	FSKKBRulePhase Phase;
	Phase.bArming = Rule.IsArming();
	Phase.bFailed = Rule.HasFailed();
	Phase.bWarning = !Phase.bArming && !Phase.bFailed && Rule.GetTimeLeftS() <= WarningLeadSeconds;
	Phase.WarningLeft01 = Share(Rule.GetTimeLeftS(), WarningLeadSeconds);
	return Phase;
}

FSKKBRulePhase SKKBCarryRules::FromNoContact(const UNoContactRule& Rule)
{
	FSKKBRulePhase Phase;
	Phase.bArming = Rule.IsArming();
	Phase.bFailed = Rule.HasFailed();
	return Phase;
}

FSKKBRulePhase SKKBCarryRules::FromRule(const UCargoRule* Rule, float WarningLeadSeconds)
{
	if (const USeedRule* Seed = Cast<USeedRule>(Rule))
	{
		FSKKBRulePhase Phase;
		Phase.SeedCount = Seed->GetDeliveredCount();
		Phase.bSeedReady = Seed->CanDeliver();
		return Phase;
	}
	if (const UMinSpeedRule* MinSpeed = Cast<UMinSpeedRule>(Rule))
	{
		return FromMinSpeed(*MinSpeed);
	}
	if (const UTimeLimitRule* TimeLimit = Cast<UTimeLimitRule>(Rule))
	{
		return FromTimeLimit(*TimeLimit, WarningLeadSeconds);
	}
	if (const UNoContactRule* NoContact = Cast<UNoContactRule>(Rule))
	{
		return FromNoContact(*NoContact);
	}
	return FSKKBRulePhase();
}

USKKBRoundSfxComponent::USKKBRoundSfxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void USKKBRoundSfxComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UDeliveryEventsComponent* Events = GetOwner() ? GetOwner()->FindComponentByClass<UDeliveryEventsComponent>() : nullptr)
	{
		Events->OnFact.AddUObject(this, &USKKBRoundSfxComponent::HandleFact);
	}
	if (UGameRoundClockComponent* Clock = GetOwner() ? GetOwner()->FindComponentByClass<UGameRoundClockComponent>() : nullptr)
	{
		Clock->OnRoundEnded.AddUObject(this, &USKKBRoundSfxComponent::HandleRoundEnded);
	}
	if (UCargoShotComponent* Shots = GetOwner() ? GetOwner()->FindComponentByClass<UCargoShotComponent>() : nullptr)
	{
		Shots->OnShotCancelled.AddUObject(this, &USKKBRoundSfxComponent::HandleShotEndedUndelivered);
		Shots->OnShotLandedUndelivered.AddUObject(this, &USKKBRoundSfxComponent::HandleShotEndedUndelivered);
	}
	if (UCargoReceiverSubsystem* Receivers = GetWorld() ? GetWorld()->GetSubsystem<UCargoReceiverSubsystem>() : nullptr)
	{
		CargoReceivedHandle = Receivers->OnAnyCargoReceived.AddUObject(this, &USKKBRoundSfxComponent::HandleCargoReceived);
	}
}

void USKKBRoundSfxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ShotsByOrder.Reset();
	BindHandover(nullptr);
	SKKBSfx::StopLoop(SKKB_SFX_TYPE_ID(CarryVoiceType, CarryLoop), CarryVoice);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Cargo, FoodLeakLoop), LeakVoice);
	SKKBSfx::StopLoop(SKKB_SFX_ID(Cargo, FrozenFrostLoop), FrostVoice);
	SKKBSfx::StopLoop(SKKB_SFX_TYPE_ID(ShotVoiceType, ShotFlightLoop), ShotVoice);
	if (UCargoShotComponent* Shots = GetOwner() ? GetOwner()->FindComponentByClass<UCargoShotComponent>() : nullptr)
	{
		Shots->OnShotCancelled.RemoveAll(this);
		Shots->OnShotLandedUndelivered.RemoveAll(this);
	}
	if (UCargoReceiverSubsystem* Receivers = GetWorld() ? GetWorld()->GetSubsystem<UCargoReceiverSubsystem>() : nullptr)
	{
		Receivers->OnAnyCargoReceived.Remove(CargoReceivedHandle);
	}
	if (UDeliveryEventsComponent* Events = GetOwner() ? GetOwner()->FindComponentByClass<UDeliveryEventsComponent>() : nullptr)
	{
		Events->OnFact.RemoveAll(this);
	}
	if (UGameRoundClockComponent* Clock = GetOwner() ? GetOwner()->FindComponentByClass<UGameRoundClockComponent>() : nullptr)
	{
		Clock->OnRoundEnded.RemoveAll(this);
	}

	Super::EndPlay(EndPlayReason);
}

void USKKBRoundSfxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const bool bInGameplayView = SKKBSfx::IsInGameplayView(this, ViewGate);
	const APawn* Ship = ASKKBShipPawn::GetPlayerShip(this);
	const auto* Clock = GetOwner() ? GetOwner()->FindComponentByClass<UGameRoundClockComponent>() : nullptr;
	if (!bInGameplayView || (Clock && Clock->IsWaitingForRound()) || AudioShip.IsStale())
	{
		ResetCargoSounds();
	}
	else
	{
		AdvanceCargo(GetWorld()->DeltaRealTimeSeconds);
	}
	StepCarry(Ship ? ReadCarried(*Ship, bInGameplayView) : FSKKBCarryInput{bInGameplayView}, DeltaTime);
	if (bInGameplayView)
	{
		AdvanceShots(GetWorld()->DeltaRealTimeSeconds);
	}
	else
	{
		ShotsByOrder.Reset();
	}
	StepShotLoop(ReadFirstShotType(), bInGameplayView);
	StepRound(ReadRound(bInGameplayView, Ship));
}

FSKKBRoundInput USKKBRoundSfxComponent::ReadRound(bool bInGameplayView, const APawn* Ship) const
{
	FSKKBRoundInput Input;
	Input.bInGameplayView = bInGameplayView;
	if (const UGameRoundClockComponent* Clock = GetOwner() ? GetOwner()->FindComponentByClass<UGameRoundClockComponent>() : nullptr)
	{
		Input.bHasClock = true;
		Input.bInPlay = Clock->IsInPlay();
		Input.bRunning = Clock->IsRunning();
		Input.bIntroPlaying = Clock->IsIntroPlaying();
		Input.IntroLeftS = FMath::Max(Clock->GetIntroDurationS() - Clock->GetIntroAgeS().Get(0.f), 0.f);
		Input.TimeLeftS = Clock->GetTimeLeftS();
		Input.RoundDurationS = Clock->GetRoundDurationS();
	}
	if (const USlowMotionComponent* SlowMotion = GetOwner() ? GetOwner()->FindComponentByClass<USlowMotionComponent>() : nullptr)
	{
		Input.bSlowMotionPlaying = SlowMotion->IsPlaying();
	}
	Input.GuideTargetStop = ReadGuideTargetStop(Ship);
	return Input;
}

FGameplayTag USKKBRoundSfxComponent::ReadFirstShotType() const
{
	const UCargoShotComponent* Shots = GetOwner() ? GetOwner()->FindComponentByClass<UCargoShotComponent>() : nullptr;
	for (const FCargoShot& Shot : Shots ? Shots->GetShots() : TConstArrayView<FCargoShot>())
	{
		if (const UCargoTypeDefinition* CargoType = Shot.CargoType.Get())
		{
			return CargoType->TypeId;
		}
	}
	return FGameplayTag();
}

TOptional<DestinationGuide::FStop> USKKBRoundSfxComponent::ReadGuideTargetStop(const APawn* Ship) const
{
	const UOrderBoardComponent* Board = GetOwner() ? GetOwner()->FindComponentByClass<UOrderBoardComponent>() : nullptr;
	if (!Board || !Ship)
	{
		return {};
	}
	const TOptional<DestinationGuide::FTarget> Target = DestinationGuide::FindTarget(*GetWorld(), *Ship, *Board,
		GetOwner()->FindComponentByClass<UCargoShotComponent>(), GetOwner()->FindComponentByClass<UDeliveryRouterComponent>());
	return Target.IsSet() ? TOptional<DestinationGuide::FStop>(Target->Stop) : TOptional<DestinationGuide::FStop>();
}

FSKKBCarryInput USKKBRoundSfxComponent::ReadCarried(const APawn& Ship, bool bInGameplayView) const
{
	FSKKBCarryInput Input;
	Input.bInGameplayView = bInGameplayView;
	const UOrderRuleComponent* Rules = GetOwner() ? GetOwner()->FindComponentByClass<UOrderRuleComponent>() : nullptr;
	const UDeliveryOrder* Order = Rules ? Rules->FindCarriedOrder(Ship) : nullptr;
	const UCargoTypeDefinition* CargoType = Order ? Order->GetCargoType() : nullptr;
	if (!CargoType)
	{
		return Input;
	}
	Input.CargoType = CargoType->TypeId;
	const auto Entry = USKKBSfxProfile::Get().ResolveCargoSounds(Input.CargoType);
	Input.Phase = SKKBCarryRules::FromRule(Rules->FindCarriedRule(Ship), Entry ? Entry->WarningLeadSeconds : 0.f);
	return Input;
}

void USKKBRoundSfxComponent::StepRound(const FSKKBRoundInput& Input)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const FSKKBRoundInput Last = LastRound.Get(Input);
	LastRound = Input;
	if (!Input.bInGameplayView)
	{
		return;
	}

	if (!Last.bSlowMotionPlaying && Input.bSlowMotionPlaying)
	{
		SKKB_SFX_PLAY(this, Profile, Cargo, SlowMotionIn);
	}
	else if (Last.bSlowMotionPlaying && !Input.bSlowMotionPlaying)
	{
		SKKB_SFX_PLAY(this, Profile, Cargo, SlowMotionOut);
	}
	if (Input.GuideTargetStop.IsSet() && !(Input.GuideTargetStop == Last.GuideTargetStop))
	{
		SKKB_SFX_PLAY(this, Profile, Order, GuideTargetChanged);
	}
	if (!Input.bHasClock)
	{
		return;
	}

	if (Input.bIntroPlaying)
	{
		const int32 BeatNow = FMath::CeilToInt(Input.IntroLeftS);
		const int32 BeatBefore = Last.bIntroPlaying ? FMath::CeilToInt(Last.IntroLeftS) : MAX_int32;
		if (BeatNow != BeatBefore && BeatNow >= 1 && BeatNow <= Profile.Round.IntroCountdownBeats)
		{
			SKKB_SFX_PLAY(this, Profile, Round, CountdownBeep);
		}
	}
	if (Input.bInPlay && !Last.bInPlay)
	{
		SKKB_SFX_PLAY(this, Profile, Round, Start);
	}
	if (!(Input.bInPlay && Input.bRunning && Last.bInPlay && Last.bRunning))
	{
		return;
	}

	for (const float WarningS : Profile.Round.TimeWarningsS)
	{
		if (WarningS > 0.f && WarningS < Input.RoundDurationS && Last.TimeLeftS > WarningS && Input.TimeLeftS <= WarningS)
		{
			SKKB_SFX_PLAY(this, Profile, Round, TimeWarning);
		}
	}
	const int32 SecondNow = FMath::CeilToInt(Input.TimeLeftS);
	if (SecondNow != FMath::CeilToInt(Last.TimeLeftS) && SecondNow >= 1 && SecondNow <= FMath::CeilToInt(Profile.Round.FinalCountdownS))
	{
		SKKB_SFX_PLAY(this, Profile, Round, FinalCountdownTick);
	}
}

void USKKBRoundSfxComponent::StepCarry(const FSKKBCarryInput& Input, float DeltaTime)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const auto Entry = Profile.ResolveCargoSounds(Input.CargoType);
	StepCarryLoop(Input.CargoType, Entry && Input.bInGameplayView && !Input.Phase.bFailed);
	SKKB_SFX_LOOP(this, Profile, Cargo, FoodLeakLoop, LeakVoice,
		Input.bInGameplayView && Input.CargoType == DeliveryTags::CargoTypeFood && Input.Phase.bFailed, 1.f);
	const bool bFrost = Input.bInGameplayView && Input.CargoType == DeliveryTags::CargoTypeFrozen && Input.Phase.bWarning && !Input.Phase.bFailed;
	SKKB_SFX_LOOP(this, Profile, Cargo, FrozenFrostLoop, FrostVoice, bFrost, 1.f - Input.Phase.WarningLeft01);
	if (!Entry)
	{
		LastPhase.Reset();
		return;
	}
	if (LastCargoType != Input.CargoType)
	{
		LastCargoType = Input.CargoType;
		LastPhase.Reset();
	}
	StepRuleEdges(*Entry, Input.CargoType, Input.Phase, DeltaTime);
}

void USKKBRoundSfxComponent::StepCarryLoop(const FGameplayTag& WantedType, bool bWanted)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	if (CarryVoice.bOn && (!bWanted || WantedType != CarryVoiceType))
	{
		static const FSKKBSfxLoop NoSlot;
		const auto Started = Profile.ResolveCargoSounds(CarryVoiceType);
		SKKBSfx::SetLoop(this, Started ? Started->CarryLoop : NoSlot, SKKB_SFX_TYPE_ID(CarryVoiceType, CarryLoop), CarryVoice, false);
	}
	if (bWanted && !CarryVoice.bOn)
	{
		if (const auto Entry = Profile.ResolveCargoSounds(WantedType))
		{
			CarryVoiceType = WantedType;
			SKKB_SFX_TYPE_LOOP(this, *Entry, WantedType, CarryLoop, CarryVoice, true);
		}
	}
}

void USKKBRoundSfxComponent::StepShotLoop(const FGameplayTag& WantedType, bool bInGameplayView)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const auto Wanted = Profile.ResolveCargoSounds(WantedType);
	const bool bWanted = Wanted && bInGameplayView;
	if (ShotVoice.bOn && (!bWanted || WantedType != ShotVoiceType))
	{
		static const FSKKBSfxLoop NoSlot;
		const auto Started = Profile.ResolveCargoSounds(ShotVoiceType);
		SKKBSfx::SetLoop(this, Started ? Started->ShotFlightLoop : NoSlot, SKKB_SFX_TYPE_ID(ShotVoiceType, ShotFlightLoop), ShotVoice, false);
	}
	if (bWanted && !ShotVoice.bOn)
	{
		ShotVoiceType = WantedType;
		SKKB_SFX_TYPE_LOOP(this, *Wanted, WantedType, ShotFlightLoop, ShotVoice, true);
	}
}

void USKKBRoundSfxComponent::StepRuleEdges(const FSKKBCargoTypeSfx& Entry, const FGameplayTag& CargoType, const FSKKBRulePhase& Phase, float DeltaTime)
{
	const auto TickInterval = [&Entry](float WarningLeft01)
	{
		return FMath::Lerp(Entry.WarningTickIntervalMinS, Entry.WarningTickIntervalMaxS, FMath::Clamp(WarningLeft01, 0.f, 1.f));
	};

	const bool bFirstSample = !LastPhase.IsSet();
	const FSKKBRulePhase Last = LastPhase.Get(Phase);
	LastPhase = Phase;

	if (Phase.bFailed)
	{
		return;
	}
	if (Last.SeedCount >= 0 && Phase.SeedCount > Last.SeedCount && !Last.bSeedReady)
	{
		if (Phase.bSeedReady)
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Cargo, SeedFullGrown);
		}
		else
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Cargo, SeedGrow);
		}
	}
	if (Last.bArming && !Phase.bArming)
	{
		SKKB_SFX_TYPE_PLAY(this, Entry, CargoType, RuleArmed);
	}
	if (Phase.bWarning && (bFirstSample || !Last.bWarning))
	{
		WarningTickLeftS = TickInterval(Phase.WarningLeft01);
		if (!bFirstSample)
		{
			SKKB_SFX_TYPE_PLAY(this, Entry, CargoType, WarningStart);
		}
	}
	else if (Phase.bWarning)
	{
		WarningTickLeftS -= DeltaTime;
		if (WarningTickLeftS <= 0.f)
		{
			SKKB_SFX_TYPE_PLAY(this, Entry, CargoType, WarningTick);
			WarningTickLeftS = FMath::Max(WarningTickLeftS + TickInterval(Phase.WarningLeft01), 0.f);
		}
	}
	else if (Last.bWarning)
	{
		SKKB_SFX_TYPE_PLAY(this, Entry, CargoType, WarningClear);
	}
}

void USKKBRoundSfxComponent::ResetCargoSounds()
{
	PendingPickup.Reset();
	ToSurface.Reset();
	AfterContact.Reset();
	LastPhase.Reset();
}

void USKKBRoundSfxComponent::BindHandover(APawn* Ship)
{
	if (Ship && AudioShip.Get() == Ship)
	{
		return;
	}
	if (AudioShip.IsValid())
	{
		AudioShip->OnReset.RemoveDynamic(this, &USKKBRoundSfxComponent::ResetCargoSounds);
	}
	if (Handover.IsValid())
	{
		Handover->OnCargoLeft.RemoveAll(this);
		Handover->OnCargoArrived.RemoveAll(this);
	}
	ResetCargoSounds();
	AudioShip = Cast<AFlightShipPawn>(Ship);
	Handover = Ship ? Ship->FindComponentByClass<UCargoHandoverMotionComponent>() : nullptr;
	if (AudioShip.IsValid())
	{
		AudioShip->OnReset.AddDynamic(this, &USKKBRoundSfxComponent::ResetCargoSounds);
	}
	if (!Handover.IsValid())
	{
		return;
	}
	Handover->OnCargoLeft.AddWeakLambda(this, [this](const USpinHandoverMotion& Motion, const FVector&, APlanet*)
	{
		if (Motion.CargoTravel == ECargoTravel::FromSurface)
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Handover, PickupPopOut);
		}
		else
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Handover, DeliveryRelease);
		}
	});
	Handover->OnCargoArrived.AddWeakLambda(this, [this](const USpinHandoverMotion& Motion, const FVector& At, APlanet*, const FVector&, TOptional<float>,
		FGameplayTag ArrivedType)
	{
		if (Motion.CargoTravel == ECargoTravel::FromSurface && PendingPickup)
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Handover, PickupMount);
			PlayCargoCue(*PendingPickup, false);
			PendingPickup.Reset();
		}
		else if (Motion.CargoTravel == ECargoTravel::ToSurface && ToSurface.RemoveSingle(ArrivedType) > 0)
		{
			SKKB_SFX_PLAY_AT(this, USKKBSfxProfile::Get(), Handover, DeliveryContact, TOptional<FVector>(At));
			ScheduleDelivery(ArrivedType);
		}
	});
}

void USKKBRoundSfxComponent::PlayCargoCue(FGameplayTag Type, bool bDelivery)
{
	const auto& Profile = USKKBSfxProfile::Get();
	const auto Entry = Profile.ResolveCargoSounds(Type);
	if (bDelivery)
	{
		if (Entry && Entry->Delivered.Sound)
		{
			SKKB_SFX_TYPE_PLAY(this, *Entry, Type, Delivered);
		}
		else
		{
			SKKB_SFX_PLAY(this, Profile, Cargo, Delivered);
		}
	}
	else if (Entry && Entry->Pickup.Sound)
	{
		SKKB_SFX_TYPE_PLAY(this, *Entry, Type, Pickup);
	}
	else
	{
		SKKB_SFX_PLAY(this, Profile, Cargo, Pickup);
	}
}

void USKKBRoundSfxComponent::ScheduleDelivery(FGameplayTag Type)
{
	const float Delay = USKKBSfxProfile::Get().Cargo.DeliveredAfterContactS;
	if (Delay > 0.f)
	{
		AfterContact.Add({Type, Delay});
	}
	else
	{
		PlayCargoCue(Type, true);
	}
}

void USKKBRoundSfxComponent::AdvanceCargo(float RealSeconds)
{
	for (int32 Index = 0; Index < AfterContact.Num();)
	{
		if ((AfterContact[Index].SecondsLeft -= RealSeconds) <= KINDA_SMALL_NUMBER)
		{
			PlayCargoCue(AfterContact[Index].Type, true);
			AfterContact.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
	// The hold may start the motion after our fact listener. Reconcile on the next tick.
	if (PendingPickup && (!Handover.IsValid() || !Handover->IsPickingUp()))
	{
		PlayCargoCue(*PendingPickup, false);
		PendingPickup.Reset();
	}
	// A queued cargo of a type with fewer pending flights never flew or was cancelled: deliver its oldest at once.
	for (int32 Index = 0; Index < ToSurface.Num();)
	{
		const FGameplayTag Type = ToSurface[Index];
		const int32 InFlight = Handover.IsValid() ? Handover->PendingSurfaceCount(Type) : 0;
		if (Algo::Count(ToSurface, Type) > InFlight)
		{
			ScheduleDelivery(Type);
			ToSurface.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
}

void USKKBRoundSfxComponent::HandleFact(const FDeliveryFact& Fact)
{
	const USKKBSfxProfile& Profile = USKKBSfxProfile::Get();
	const FGameplayTag CargoType = CargoTypeOf(Fact);
	const auto TypeEntry = Profile.ResolveCargoSounds(CargoType);
	if (PendingPickup && PickupOrder == Fact.OrderId.Value &&
		(Fact.Type == DeliveryTags::CargoDropped || Fact.Type == DeliveryTags::CargoLaunched || Fact.Type == DeliveryTags::OrderWithdrawn))
	{
		PendingPickup.Reset();
	}
	if (Fact.Type == DeliveryTags::OrderOffered && !Fact.bInitialRoundOffer)
	{
		SKKB_SFX_PLAY(this, Profile, Order, Offered);
	}
	else if (Fact.Type == DeliveryTags::OrderCompleted)
	{
		SKKB_SFX_PLAY(this, Profile, Order, Completed);
	}
	else if (Fact.Type == DeliveryTags::OrderRuleFailed)
	{
		if (TypeEntry)
		{
			SKKB_SFX_TYPE_PLAY(this, *TypeEntry, CargoType, Failed);
		}
		SKKB_SFX_PLAY(this, Profile, Order, RuleFailed);
		if (CargoType == DeliveryTags::CargoTypeFood)
		{
			SKKB_SFX_PLAY(this, Profile, Cargo, FoodSpill);
		}
		else if (CargoType == DeliveryTags::CargoTypeExpress)
		{
			SKKB_SFX_PLAY(this, Profile, Cargo, ExpressExpired);
		}
	}
	else if (Fact.Type == DeliveryTags::OrderWithdrawn)
	{
		SKKB_SFX_PLAY(this, Profile, Order, Withdrawn);
	}
	else if (Fact.Type == DeliveryTags::CargoPickedUp)
	{
		if (Fact.Ship.IsValid())
		{
			BindHandover(Fact.Ship.Get());
		}
		LastPhase.Reset();
		if (Handover.IsValid())
		{
			if (PendingPickup)
			{
				PlayCargoCue(*PendingPickup, false);
			}
			PendingPickup = CargoType;
			PickupOrder = Fact.OrderId.Value;
		}
		else
		{
			PlayCargoCue(CargoType, false);
		}
	}
	else if (Fact.Type == DeliveryTags::CargoDelivered)
	{
		if (Fact.Ship.IsValid())
		{
			BindHandover(Fact.Ship.Get());
		}
		if (Fact.DeliveryMethod == EDestinationKind::ShipArrival && Handover.IsValid())
		{
			ToSurface.Add(CargoType);
		}
		else
		{
			ScheduleDelivery(CargoType);
		}
		if (Fact.DeliveryMethod == EDestinationKind::GateShot)
		{
			const TOptional<FVector> At(Fact.Location);
			if (TypeEntry)
			{
				SKKB_SFX_TYPE_PLAY_AT(this, *TypeEntry, CargoType, ShotHit, At);
			}
			FShotAudio Pending;
			if (ShotsByOrder.RemoveAndCopyValue(Fact.OrderId.Value, Pending))
			{
				if (Pending.PopLeftS > 0.0)
				{
					SKKB_SFX_PLAY(this, Profile, GateShot, BubblePop);
				}
				if (!Pending.bCaptured)
				{
					SKKB_SFX_PLAY_AT(this, Profile, GateShot, Capture, At);
				}
			}
			SKKB_SFX_PLAY_AT(this, Profile, GateShot, Impact, At);
		}
	}
	else if (Fact.Type == DeliveryTags::CargoDropped)
	{
		SKKB_SFX_PLAY(this, Profile, Cargo, Dropped);
	}
	else if (Fact.Type == DeliveryTags::CargoLaunched)
	{
		if (TypeEntry)
		{
			SKKB_SFX_TYPE_PLAY_AT(this, *TypeEntry, CargoType, Launched, TOptional<FVector>(Fact.Location));
		}
		const FShotAudio* Existing = ShotsByOrder.Find(Fact.OrderId.Value);
		if (Fact.ShotId && (!Existing || Existing->Id != Fact.ShotId))
		{
			const USlowMotionPreset* Slow = Fact.CargoType.IsValid() ? Fact.CargoType->LaunchSlowMotion.Get() : nullptr;
			const double PopS = Slow ? Slow->GetTotalDurationS() : 1.0;
			ShotsByOrder.Add(Fact.OrderId.Value, FShotAudio{Fact.ShotId, PopS});
			SKKB_SFX_PLAY(this, Profile, GateShot, BubbleForm);
			if (PopS <= 0.0)
			{
				SKKB_SFX_PLAY(this, Profile, GateShot, BubblePop);
			}
			AdvanceShots(0.0);
		}
	}
}

void USKKBRoundSfxComponent::AdvanceShots(double RealSeconds)
{
	if (ShotsByOrder.IsEmpty())
	{
		return;
	}
	const auto* Shots = GetOwner()->FindComponentByClass<UCargoShotComponent>();
	const auto* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	for (const FCargoShot& Shot : Shots ? Shots->GetShots() : TConstArrayView<FCargoShot>())
	{
		FShotAudio* Pending = ShotsByOrder.Find(Shot.OrderId.Value);
		if (!Pending || Pending->Id != Shot.ShotId)
		{
			continue;
		}
		if (Pending->PopLeftS > 0.0)
		{
			Pending->PopLeftS -= RealSeconds;
			if (Pending->PopLeftS <= 0.0)
			{
				SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), GateShot, BubblePop);
			}
		}
		if (Pending->bCaptured)
		{
			continue;
		}
		const UCargoShotMotion* Motion = Shot.CargoType ? Shot.CargoType->ShotMotion.Get() : nullptr;
		const double Remaining = SKKBCargoShotCapture::RemainingRealS(Shot.DurationS - Shot.ElapsedS,
			GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation());
		if (Motion && Motion->CaptureClosingS > 0.f && Remaining > Motion->CaptureClosingS)
		{
			continue;
		}
		const UDeliveryOrder* Order = Board ? Board->FindOrder(Shot.OrderId) : nullptr;
		const FDeliveryDestination* Target = Order ? Order->FindUnservedDestination(EDestinationKind::GateShot) : nullptr;
		if (Target && Target->Place == Shot.Target && Order->GetActiveShotId() == Shot.ShotId && Shot.Ship.IsValid()
			&& (!Order->GetRule() || Order->GetRule()->CanDeliver()) && UGameRoundClockComponent::IsRoundInPlayOn(*GetOwner()))
		{
			Pending->bCaptured = true;
			SKKB_SFX_PLAY_AT(this, USKKBSfxProfile::Get(), GateShot, Capture, TOptional<FVector>(Shots->GetTargetLocation(Shot)));
		}
	}
}

void USKKBRoundSfxComponent::HandleRoundEnded()
{
	ShotsByOrder.Reset();
	SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Round, End);
}

void USKKBRoundSfxComponent::HandleShotEndedUndelivered(const FCargoShot& Shot)
{
	if (const FShotAudio* Pending = ShotsByOrder.Find(Shot.OrderId.Value); Pending && Pending->Id == Shot.ShotId)
	{
		ShotsByOrder.Remove(Shot.OrderId.Value);
	}
	const UCargoTypeDefinition* ShotType = Shot.CargoType.Get();
	const FGameplayTag CargoType = ShotType ? ShotType->TypeId : FGameplayTag();
	if (const auto TypeEntry = USKKBSfxProfile::Get().ResolveCargoSounds(CargoType))
	{
		const UCargoShotComponent* Shots = GetOwner() ? GetOwner()->FindComponentByClass<UCargoShotComponent>() : nullptr;
		const FVector At = Shots ? Shots->GetTargetLocation(Shot) : Shot.StartLocation;
		SKKB_SFX_TYPE_PLAY_AT(this, *TypeEntry, CargoType, ShotMissed, TOptional<FVector>(At));
	}
}

void USKKBRoundSfxComponent::HandleCargoReceived(const UCargoReceiverComponent& Receiver, const FVector& HitDirection)
{
	SKKB_SFX_PLAY_AT(this, USKKBSfxProfile::Get(), Cargo, Received, TOptional<FVector>(Receiver.GetComponentLocation()));
}

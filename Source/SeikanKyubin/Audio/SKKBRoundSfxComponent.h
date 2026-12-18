#pragma once

#include "CoreMinimal.h"
#include "Audio/SKKBSfx.h"
#include "Components/ActorComponent.h"
#include "Delivery/Presentation/DestinationGuide.h"
#include "GameplayTagContainer.h"
#include "SKKBRoundSfxComponent.generated.h"

class APawn;
class UCargoHandoverMotionComponent;
class AFlightShipPawn;
class UCargoReceiverComponent;
struct FCargoShot;
class UCargoRule;
class UMinSpeedRule;
class UNoContactRule;
class UTimeLimitRule;
struct FDeliveryFact;

/** What the sounds need to know of a carried cargo's rule, whatever the rule class. */
struct FSKKBRulePhase
{
	bool bArming = false;
	bool bWarning = false;
	/** 1 when the warning has just begun, 0 when nothing is left. */
	float WarningLeft01 = 0.f;
	bool bFailed = false;
	int32 SeedCount = INDEX_NONE;
	bool bSeedReady = false;
};

/** What one tick decides the carried cargo's sounds from. An invalid CargoType means nothing is carried. */
struct FSKKBCarryInput
{
	bool bInGameplayView = false;
	FGameplayTag CargoType;
	FSKKBRulePhase Phase;
};

namespace SKKBCarryRules
{
SEIKANKYUBIN_API FSKKBRulePhase FromMinSpeed(const UMinSpeedRule& Rule);
SEIKANKYUBIN_API FSKKBRulePhase FromTimeLimit(const UTimeLimitRule& Rule, float WarningLeadSeconds);
SEIKANKYUBIN_API FSKKBRulePhase FromNoContact(const UNoContactRule& Rule);

/** The phase of any rule class; a null or unknown rule gives the all-false phase. */
SEIKANKYUBIN_API FSKKBRulePhase FromRule(const UCargoRule* Rule, float WarningLeadSeconds);
}

/** What one tick decides the round's sounds from. Without a clock the round sounds stay silent. */
struct FSKKBRoundInput
{
	bool bInGameplayView = false;
	bool bHasClock = false;
	bool bInPlay = false;
	bool bRunning = false;
	bool bIntroPlaying = false;
	/** Seconds until the round intro ends. */
	float IntroLeftS = 0.f;
	float TimeLeftS = 0.f;
	float RoundDurationS = 0.f;
	bool bSlowMotionPlaying = false;
	/** The stop the destination arrow points to; unset when the guide has none. */
	TOptional<DestinationGuide::FStop> GuideTargetStop;
};

/** Requests the order, cargo and round sounds from the owner's delivery facts and round clock, and the carried cargo's sounds from its rule. Only reads gameplay. */
UCLASS()
class SEIKANKYUBIN_API USKKBRoundSfxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBRoundSfxComponent();

#if WITH_DEV_AUTOMATION_TESTS
	void AdvanceCargoForTest(float Seconds) { AdvanceCargo(Seconds); }
	void AdvanceShotsForTest(double RealSeconds) { AdvanceShots(RealSeconds); }
	void StepRoundForTest(const FSKKBRoundInput& Input) { StepRound(Input); }
	FSKKBRoundInput ReadRoundForTest(bool bInGameplayView, const APawn* Ship) const { return ReadRound(bInGameplayView, Ship); }
	void StepCarryForTest(const FSKKBCarryInput& Input, float DeltaTime) { StepCarry(Input, DeltaTime); }
	FSKKBCarryInput ReadCarriedForTest(const APawn& Ship, bool bInGameplayView) const { return ReadCarried(Ship, bInGameplayView); }
	const FSKKBSfxLoopVoice& GetCarryVoiceForTest() const { return CarryVoice; }
	void StepShotLoopForTest(const FGameplayTag& WantedType, bool bInGameplayView) { StepShotLoop(WantedType, bInGameplayView); }
	FGameplayTag ReadFirstShotTypeForTest() const { return ReadFirstShotType(); }
	const FSKKBSfxLoopVoice& GetShotVoiceForTest() const { return ShotVoice; }
#endif

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void HandleFact(const FDeliveryFact& Fact);
	void BindHandover(APawn* Ship);
	void PlayCargoCue(FGameplayTag Type, bool bDelivery);
	void ScheduleDelivery(FGameplayTag Type);
	void AdvanceCargo(float RealSeconds);
	UFUNCTION()
	void ResetCargoSounds();

	struct FPendingDelivery
	{
		FGameplayTag Type;
		float SecondsLeft;
	};
	TWeakObjectPtr<AFlightShipPawn> AudioShip;
	TWeakObjectPtr<UCargoHandoverMotionComponent> Handover;
	TOptional<FGameplayTag> PendingPickup;
	int32 PickupOrder = INDEX_NONE;
	TArray<FGameplayTag> ToSurface;
	TArray<FPendingDelivery> AfterContact;
	struct FShotAudio
	{
		uint64 Id;
		double PopLeftS;
		bool bCaptured = false;
	};
	TMap<int32, FShotAudio> ShotsByOrder;
	void AdvanceShots(double RealSeconds);
	void HandleRoundEnded();
	void HandleShotEndedUndelivered(const FCargoShot& Shot);
	void HandleCargoReceived(const UCargoReceiverComponent& Receiver, const FVector& HitDirection);

	/** The cargo type of the first shot in flight; invalid when none flies. */
	FGameplayTag ReadFirstShotType() const;
	TOptional<DestinationGuide::FStop> ReadGuideTargetStop(const APawn* Ship) const;

	/** Switches the shot flight loop of WantedType; ponytail: one voice follows the first shot, so a second shot in flight adds no loop. */
	void StepShotLoop(const FGameplayTag& WantedType, bool bInGameplayView);

	FSKKBCarryInput ReadCarried(const APawn& Ship, bool bInGameplayView) const;
	FSKKBRoundInput ReadRound(bool bInGameplayView, const APawn* Ship) const;

	/** Requests the round's edge sounds against the last input; the first input only records. Outside the gameplay view it records only. */
	void StepRound(const FSKKBRoundInput& Input);

	/** Switches the carry loop and requests the rule's edge sounds; a tick of DeltaTime game seconds. */
	void StepCarry(const FSKKBCarryInput& Input, float DeltaTime);
	void StepCarryLoop(const FGameplayTag& WantedType, bool bWanted);
	void StepRuleEdges(const FSKKBCargoTypeSfx& Entry, const FGameplayTag& CargoType, const FSKKBRulePhase& Phase, float DeltaTime);

	UPROPERTY(Transient)
	FSKKBSfxLoopVoice CarryVoice;

	UPROPERTY(Transient)
	FSKKBSfxLoopVoice LeakVoice;

	UPROPERTY(Transient)
	FSKKBSfxLoopVoice FrostVoice;

	/** The type whose carry slot started the voice, so the same slot ends it. */
	FGameplayTag CarryVoiceType;

	UPROPERTY(Transient)
	FSKKBSfxLoopVoice ShotVoice;

	/** The type whose shot flight slot started the voice. */
	FGameplayTag ShotVoiceType;

	FDelegateHandle CargoReceivedHandle;

	FSKKBViewGateCache ViewGate;

	TOptional<FSKKBRoundInput> LastRound;

	/** The rule phase of the last tick; unset until the first sample of a carried cargo. */
	TOptional<FSKKBRulePhase> LastPhase;
	FGameplayTag LastCargoType;
	float WarningTickLeftS = 0.f;
};

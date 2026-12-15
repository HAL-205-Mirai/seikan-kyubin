#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "FlightCoreMath.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ScopeLock.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.h"
#include "ViewFlowInterfaces.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipFlowControlSpec, "SKKB.Ship.FlowControl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;

	void PublishCarry(FName Reason, const FVector& AppliedMs)
	{
		Ship->SetCarryVelocity(Reason, AppliedMs * 2.0, 1000.f);
		const FFlightCarryCommand* Command = Ship->Carries.FindByPredicate([Reason](const FFlightCarryCommand& Entry)
		{
			return Entry.Reason == Reason;
		});
		if (!TestNotNull(TEXT("carry command"), Command))
		{
			return;
		}
		FScopeLock Lock(&Ship->CommandLock);
		Ship->CarrySnapshot.Generation = Ship->CarryGeneration;
		FFlightCarryState& State = Ship->CarrySnapshot.States.AddDefaulted_GetRef();
		State.Reason = Reason;
		State.Serial = Command->Serial;
		State.VelocityMs = AppliedMs;
	}

	static constexpr int32 FlowBlockedInput = static_cast<int32>(EFlightInputMask::Pitch | EFlightInputMask::Turn | EFlightInputMask::Throttle
		| EFlightInputMask::Afterburner | EFlightInputMask::FreeLook | EFlightInputMask::Handbrake);

	void ExpectSpeedTarget(const TCHAR* Label, float ExpectedMs)
	{
		float SpeedMs = -1.f;
		float RateMs2 = 0.f;
		TestTrue(TEXT("speed override installed"), Ship->GetSpeedOverride(SpeedMs, RateMs2));
		TestEqual(Label, SpeedMs, ExpectedMs, 1e-3f);
	}

END_DEFINE_SPEC(FSKKBShipFlowControlSpec)

void FSKKBShipFlowControlSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		if (!TestNotNull(TEXT("test world"), World))
		{
			return;
		}
		// AActor::ProcessEvent, which the interface's Execute_ calls go through, does nothing before the actors are initialized.
		World->InitializeActorsForPlay(FURL());
		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass);
		Ship = ShipClass ? World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity) : nullptr;
		TestNotNull(TEXT("a BP_SKKBShip instance"), Ship);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
	});

	It("blocks every player input when the flow takes BP_SKKBShip over and leaves the speed to the scale", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(2000.0, 0.0, 0.0));
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		const float EntrySpeedMs = Ship->GetTelemetry().SpeedMs;
		TestTrue(TEXT("the ship flies at take-over"), EntrySpeedMs > 1.f);

		IViewFlowControllable::Execute_SetFlowControlled(Ship, true);
		TestEqual(TEXT("every player input blocked, the level-off left on"), Ship->GetBlockedInput(), FlowBlockedInput);
		float SpeedMs = 0.f;
		float RateMs2 = 0.f;
		TestFalse(TEXT("no speed override before the first scale"), Ship->GetSpeedOverride(SpeedMs, RateMs2));

		IViewFlowControllable::Execute_SetFlowSpeedScale(Ship, 0.5f);
		TestTrue(TEXT("the scale sets the speed override"), Ship->GetSpeedOverride(SpeedMs, RateMs2));
		TestEqual(TEXT("half of the speed at take-over"), SpeedMs, 0.5f * EntrySpeedMs, 1e-3f);
	});

	It("levels the ship off while the flow controls BP_SKKBShip", [this]()
	{
		if (!Ship)
		{
			return;
		}
		IViewFlowControllable::Execute_SetFlowControlled(Ship, true);
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		TestTrue(TEXT("the flight command levels the pitch"), Ship->GetTelemetry().bAutoLevel);
	});

	It("gives the input and the speed back when the flow releases BP_SKKBShip", [this]()
	{
		if (!Ship)
		{
			return;
		}
		IViewFlowControllable::Execute_SetFlowControlled(Ship, true);
		IViewFlowControllable::Execute_SetFlowSpeedScale(Ship, 1.f);
		IViewFlowControllable::Execute_SetFlowControlled(Ship, false);
		TestEqual(TEXT("no input blocked"), Ship->GetBlockedInput(), 0);
		float SpeedMs = 0.f;
		float RateMs2 = 0.f;
		TestFalse(TEXT("no speed override"), Ship->GetSpeedOverride(SpeedMs, RateMs2));
	});

	struct FTakeoverCase
	{
		const TCHAR* Name;
		FVector BodyMs;
		FVector CarryMs;
		FVector SideCarryMs;
		float OwnSpeedMs;
	};
	const FTakeoverCase Cases[] = {
		{TEXT("uses body speed in free flight"), FVector(20, 0, 0), FVector::ZeroVector, FVector::ZeroVector, 20.f},
		{TEXT("counts an aligned carry once"), FVector(300, 0, 0), FVector(250, 0, 0), FVector::ZeroVector, 50.f},
		{TEXT("subtracts multiple carries as vectors"), FVector(130, 70, 0), FVector(100, 0, 0), FVector(0, 30, 0), 50.f},
		{TEXT("recovers own speed against opposing carry"), FVector(-25, 0, 0), FVector(-75, 0, 0), FVector::ZeroVector, 50.f},
		{TEXT("keeps own speed zero when only the carry moves the ship"), FVector(0, 200, 0), FVector(0, 200, 0), FVector::ZeroVector, 0.f},
		{TEXT("recovers own speed when carry cancels body movement"), FVector::ZeroVector, FVector(-50, 0, 0), FVector::ZeroVector, 50.f},
	};
	for (const FTakeoverCase& Case : Cases)
	{
		It(Case.Name, [this, Case]()
		{
			if (!Ship)
			{
				return;
			}
			if (!Case.CarryMs.IsZero())
			{
				PublishCarry(SKKBShipReasons::ExpresswayFlow, Case.CarryMs);
			}
			if (!Case.SideCarryMs.IsZero())
			{
				PublishCarry(SKKBShipReasons::ExpresswayStrafe, Case.SideCarryMs);
			}
			Ship->GetBody()->SetPhysicsLinearVelocity(Case.BodyMs * FlightCoreMath::CmPerMeter);
			static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
			TestTrue(TEXT("fixture has applied carry"), Ship->GetTotalCarryVelocity().Equals(Case.CarryMs + Case.SideCarryMs, 1e-3));
			TestTrue(TEXT("fixture has the requested body velocity"), (Ship->GetFlightVelocity() / FlightCoreMath::CmPerMeter).Equals(Case.BodyMs, 1e-3));

			IViewFlowControllable::Execute_SetFlowControlled(Ship, true);
			IViewFlowControllable::Execute_SetFlowSpeedScale(Ship, 1.f);
			ExpectSpeedTarget(TEXT("full scale holds the own speed at takeover"), Case.OwnSpeedMs);
			IViewFlowControllable::Execute_SetFlowSpeedScale(Ship, 0.25f);
			ExpectSpeedTarget(TEXT("quarter scale uses the same entry speed"), Case.OwnSpeedMs * 0.25f);
			IViewFlowControllable::Execute_SetFlowSpeedScale(Ship, 0.f);
			ExpectSpeedTarget(TEXT("zero scale holds zero own speed"), 0.f);
		});
	}

	It("starts ending and holds own speed immediately while an expressway carry is active", [this]()
	{
		if (!Ship)
		{
			return;
		}
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		AViewFlowDirector* Director = World->SpawnActor<AViewFlowDirector>();
		if (!TestNotNull(TEXT("player controller"), Controller) || !TestNotNull(TEXT("ViewFlow director"), Director))
		{
			return;
		}
		Controller->Possess(Ship);
		if (!TestTrue(TEXT("director can find the possessed ship"), World->GetFirstPlayerController() == Controller && Controller->GetPawn() == Ship))
		{
			return;
		}
		Director->Flow = NewObject<UViewFlowAsset>(Director);
		Director->Flow->Defaults.DurationSec = 1.f;
		Director->Flow->Defaults.Ease = EViewFlowEase::Linear;
		Director->Flow->Views.SetNum(2);
		Director->Flow->Views[0].Id = TEXT("gameplay");
		Director->Flow->Views[1].Id = TEXT("ending");
		Director->Flow->Views[1].SubjectPose.bControlled = true;
		Director->Snap(TEXT("gameplay"));

		PublishCarry(SKKBShipReasons::ExpresswayFlow, FVector(250, 0, 0));
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(300, 0, 0) * FlightCoreMath::CmPerMeter);
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
		TestTrue(TEXT("the ending starts on the GoTo call"), Director->GoTo(TEXT("ending")) && Director->IsTransitioning());
		TestEqual(TEXT("the transition targets ending"), Director->GetTargetView(), FName(TEXT("ending")));
		TestEqual(TEXT("flight input is already blocked"), Ship->GetBlockedInput(), FlowBlockedInput);
		ExpectSpeedTarget(TEXT("the initial hold excludes the carry"), 50.f);
		Director->Advance(0.5f);
		ExpectSpeedTarget(TEXT("the transition halves own speed halfway through"), 25.f);
		Director->Advance(0.5f);
		TestEqual(TEXT("the transition settles on ending"), Director->GetCurrentView(), FName(TEXT("ending")));
		ExpectSpeedTarget(TEXT("ending holds zero own speed"), 0.f);
		TestTrue(TEXT("the expressway is still carrying the ship"), Ship->GetTotalCarryVelocity().Equals(FVector(250, 0, 0), 1e-3));
	});
}

#endif

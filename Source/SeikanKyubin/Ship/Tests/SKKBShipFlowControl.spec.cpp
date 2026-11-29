#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Ship/SKKBShipPawn.h"
#include "ViewFlowInterfaces.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipFlowControlSpec, "SKKB.Ship.FlowControl",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;

END_DEFINE_SPEC(FSKKBShipFlowControlSpec)

void FSKKBShipFlowControlSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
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

	It("blocks every input when the flow takes BP_SKKBShip over and leaves the speed to the scale", [this]()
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
		TestEqual(TEXT("every input blocked"), Ship->GetBlockedInput(), 127);
		float SpeedMs = 0.f;
		float RateMs2 = 0.f;
		TestFalse(TEXT("no speed override before the first scale"), Ship->GetSpeedOverride(SpeedMs, RateMs2));

		IViewFlowControllable::Execute_SetFlowSpeedScale(Ship, 0.5f);
		TestTrue(TEXT("the scale sets the speed override"), Ship->GetSpeedOverride(SpeedMs, RateMs2));
		TestEqual(TEXT("half of the speed at take-over"), SpeedMs, 0.5f * EntrySpeedMs, 1e-3f);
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
}

#endif

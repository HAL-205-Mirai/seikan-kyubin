#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Ship/SeikanShipModuleComponent.h"
#include "Ship/SeikanShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSeikanShipModuleSpec, "SeikanKyubin.Ship.SeikanShipModule",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	ASeikanShipPawn* SpawnShip()
	{
		return World ? World->SpawnActor<ASeikanShipPawn>(ASeikanShipPawn::StaticClass(), FTransform::Identity) : nullptr;
	}

	/** A module of Owner with one mapping context, not registered yet; OutContext is the context it adds. */
	USeikanShipModuleComponent* MakeModule(AActor* Owner, UInputMappingContext*& OutContext)
	{
		USeikanShipModuleComponent* Module = NewObject<USeikanShipModuleComponent>(Owner);
		OutContext = NewObject<UInputMappingContext>(Module);
		FSeikanShipInputContext& Entry = Module->InputContexts.AddDefaulted_GetRef();
		Entry.Context = OutContext;
		Entry.Priority = 1;
		return Module;
	}

END_DEFINE_SPEC(FSeikanShipModuleSpec)

void FSeikanShipModuleSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world, like the ship's own spec: no game mode and no player controller.
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("registers a module's contexts with the ship and drops them with the component", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		UInputMappingContext* Context = nullptr;
		USeikanShipModuleComponent* Module = MakeModule(Ship, Context);
		Module->RegisterComponent();

		const TArray<FSeikanShipInputContext> Contexts = Ship->GetModuleInputContexts();
		if (TestEqual(TEXT("one context after the component registers"), Contexts.Num(), 1))
		{
			TestTrue(TEXT("the module's context"), Contexts[0].Context == Context);
			TestEqual(TEXT("the module's priority"), Contexts[0].Priority, 1);
		}

		Ship->RegisterModule(Module);
		Ship->RegisterModule(Module);
		TestEqual(TEXT("registering the same module twice keeps one entry"), Ship->GetModuleInputContexts().Num(), 1);

		Module->DestroyComponent();
		TestEqual(TEXT("the context goes with the component"), Ship->GetModuleInputContexts().Num(), 0);
	});

	It("binds a module that joins a ship already holding an enhanced input component", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		TestNull(TEXT("no input component before possession"), Ship->InputComponent);

		UInputMappingContext* FirstContext = nullptr;
		USeikanShipModuleComponent* First = MakeModule(Ship, FirstContext);
		First->RegisterComponent();
		TestEqual(TEXT("no binding without an input component"), First->GetBindCount(), 0);

		Ship->InputComponent = NewObject<UEnhancedInputComponent>(Ship);
		UInputMappingContext* SecondContext = nullptr;
		USeikanShipModuleComponent* Second = MakeModule(Ship, SecondContext);
		Second->RegisterComponent();
		TestEqual(TEXT("a module joining later binds at once"), Second->GetBindCount(), 1);
		TestEqual(TEXT("the earlier module stays unbound"), First->GetBindCount(), 0);

		Ship->BindModuleInput(Cast<UEnhancedInputComponent>(Ship->InputComponent));
		TestEqual(TEXT("binding the input binds every module"), First->GetBindCount(), 1);
		TestEqual(TEXT("binding the input binds every module again"), Second->GetBindCount(), 2);

		// A module that leaves the ship must not keep its action bindings: a module that registers again would bind
		// a second time, and its handler would fire twice per input.
		UEnhancedInputComponent* const Input = Cast<UEnhancedInputComponent>(Ship->InputComponent);
		if (!TestNotNull(TEXT("the ship's enhanced input component"), Input))
		{
			return;
		}
		const auto CountBindingsFor = [Input](const UObject* Object)
		{
			int32 Count = 0;
			for (const TUniquePtr<FEnhancedInputActionEventBinding>& Binding : Input->GetActionEventBindings())
			{
				if (Binding && Binding->IsBoundToObject(Object))
				{
					++Count;
				}
			}
			return Count;
		};

		UInputAction* const Action = NewObject<UInputAction>(Second);
		Input->BindAction(Action, ETriggerEvent::Started, Second, TEXT("BindShipInput"));
		TestEqual(TEXT("the module's binding is on the input component"), CountBindingsFor(Second), 1);

		Ship->UnregisterModule(Second);
		TestEqual(TEXT("unregistering takes the module's bindings off the input component"), CountBindingsFor(Second), 0);

		Input->BindAction(Action, ETriggerEvent::Started, First, TEXT("BindShipInput"));
		TestEqual(TEXT("the first module's binding is on the input component"), CountBindingsFor(First), 1);

		First->DestroyComponent();
		TestEqual(TEXT("destroying the module takes its bindings off the input component"), CountBindingsFor(First), 0);
	});

	It("warns when a module is put on an actor that is not a ship", [this]()
	{
		AddExpectedMessagePlain(TEXT("not a SeikanShipPawn"), EAutomationExpectedMessageFlags::Contains, 1);

		AActor* NotAShip = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
		if (!TestNotNull(TEXT("plain actor spawned"), NotAShip))
		{
			return;
		}

		UInputMappingContext* Context = nullptr;
		USeikanShipModuleComponent* Module = MakeModule(NotAShip, Context);
		Module->RegisterComponent();
	});

	It("reports no active module context without a local player", [this]()
	{
		ASeikanShipPawn* Ship = SpawnShip();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		UInputMappingContext* Context = NewObject<UInputMappingContext>(Ship);
		TestFalse(TEXT("no local player, no active context"), Ship->IsInputContextActive(Context));
		TestFalse(TEXT("a null context is not active"), Ship->IsInputContextActive(nullptr));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

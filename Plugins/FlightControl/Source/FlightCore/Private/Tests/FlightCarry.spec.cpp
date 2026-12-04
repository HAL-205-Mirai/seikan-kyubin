#include "Misc/AutomationTest.h"
#include "FlightCarry.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightCarrySpec, "FlightControl.Core.Carry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static FName ReasonA()
	{
		return FName(TEXT("A"));
	}

	static FName ReasonB()
	{
		return FName(TEXT("B"));
	}

	static FFlightCarryCommand Command(FName Reason, uint32 Serial, const FVector& TargetMs = FVector::ZeroVector, float RateMs2 = 0.f)
	{
		FFlightCarryCommand Out;
		Out.Reason = Reason;
		Out.Serial = Serial;
		Out.TargetMs = TargetMs;
		Out.RateMs2 = RateMs2;
		return Out;
	}

	static FFlightCarryState State(FName Reason, uint32 Serial, const FVector& VelocityMs)
	{
		FFlightCarryState Out;
		Out.Reason = Reason;
		Out.Serial = Serial;
		Out.VelocityMs = VelocityMs;
		return Out;
	}

END_DEFINE_SPEC(FFlightCarrySpec)

void FFlightCarrySpec::Define()
{
	Describe("StepToward", [this]()
	{
		It("moves at most max(rate, 0) x Dt toward the target", [this]()
		{
			TestEqual(TEXT("372 m/s at 250 m/s^2 over one 120 Hz step"),
				FlightCarry::StepToward(FVector::ZeroVector, FVector(372.0, 0.0, 0.0), 250.f, 1.f / 120.f),
				FVector(2.083333, 0.0, 0.0), 1e-4f);
		});

		It("stops at the target instead of overshooting", [this]()
		{
			TestEqual(TEXT("half a metre per second short"),
				FlightCarry::StepToward(FVector(371.5, 0.0, 0.0), FVector(372.0, 0.0, 0.0), 250.f, 1.f / 120.f),
				FVector(372.0, 0.0, 0.0), 1e-9f);
		});

		It("returns the current velocity for a negative or non-finite rate, a non-finite target, or Dt <= 0", [this]()
		{
			const FVector Current(10.0, 20.0, 30.0);
			const FVector Target(50.0, 0.0, 0.0);
			const double NotANumber = std::numeric_limits<double>::quiet_NaN();
			const double Infinity = std::numeric_limits<double>::infinity();
			TestEqual(TEXT("negative rate"), FlightCarry::StepToward(Current, Target, -1.f, 1.f / 120.f), Current, 0.f);
			TestEqual(TEXT("NaN rate"), FlightCarry::StepToward(Current, Target, std::numeric_limits<float>::quiet_NaN(), 1.f / 120.f), Current, 0.f);
			TestEqual(TEXT("infinite rate"), FlightCarry::StepToward(Current, Target, std::numeric_limits<float>::infinity(), 1.f / 120.f), Current, 0.f);
			TestEqual(TEXT("NaN target"), FlightCarry::StepToward(Current, FVector(NotANumber, 20.0, 30.0), 250.f, 1.f / 120.f), Current, 0.f);
			TestEqual(TEXT("infinite target"), FlightCarry::StepToward(Current, FVector(Infinity, 0.0, 0.0), 250.f, 1.f / 120.f), Current, 0.f);
			TestEqual(TEXT("zero Dt"), FlightCarry::StepToward(Current, Target, 250.f, 0.f), Current, 0.f);
			TestEqual(TEXT("negative Dt"), FlightCarry::StepToward(Current, Target, 250.f, -1.f / 120.f), Current, 0.f);
		});
	});

	Describe("Reconcile", [this]()
	{
		It("removes a state whose reason is missing from the commands", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			const TArray<FFlightCarryCommand> Commands;
			FlightCarry::Reconcile(States, Commands);
			TestEqual(TEXT("absorbed"), States.Num(), 0);
		});

		It("replaces a state whose serial changed with a zero state of the new serial", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonA(), 2));
			FlightCarry::Reconcile(States, Commands);
			TestEqual(TEXT("one state"), States.Num(), 1);
			if (States.Num() == 1)
			{
				TestEqual(TEXT("reason"), States[0].Reason, ReasonA());
				TestEqual(TEXT("serial"), States[0].Serial, 2u);
				TestEqual(TEXT("velocity"), States[0].VelocityMs, FVector::ZeroVector, 0.f);
			}
		});

		It("adds a zero state for a command with no state", [this]()
		{
			TArray<FFlightCarryState> States;
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonA(), 7));
			FlightCarry::Reconcile(States, Commands);
			TestEqual(TEXT("one state"), States.Num(), 1);
			if (States.Num() == 1)
			{
				TestEqual(TEXT("reason"), States[0].Reason, ReasonA());
				TestEqual(TEXT("serial"), States[0].Serial, 7u);
				TestEqual(TEXT("velocity"), States[0].VelocityMs, FVector::ZeroVector, 0.f);
			}
		});

		It("keeps the reasons the commands still name and drops the cleared one", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			States.Add(State(ReasonB(), 2, FVector(0.0, 50.0, 0.0)));
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonB(), 2));
			FlightCarry::Reconcile(States, Commands);
			TestEqual(TEXT("one left"), States.Num(), 1);
			if (States.Num() == 1)
			{
				TestEqual(TEXT("B kept"), States[0].Reason, ReasonB());
				TestEqual(TEXT("B's velocity untouched"), States[0].VelocityMs, FVector(0.0, 50.0, 0.0), 0.f);
			}
		});
	});

	Describe("Fly", [this]()
	{
		It("flies the own velocity through the law and adds the carries back", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(372.0, 0.0, 0.0)));
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonA(), 1, FVector(372.0, 0.0, 0.0)));
			FVector SeenOwn(1.0, 2.0, 3.0);
			const FVector Next = FlightCarry::Fly(States, Commands, FVector(372.0, 0.0, 0.0),
				[&SeenOwn](const FVector& OwnMs) { SeenOwn = OwnMs; return OwnMs; }, 1.f / 120.f);
			TestEqual(TEXT("the law sees the own velocity"), SeenOwn, FVector::ZeroVector, 1e-9f);
			TestEqual(TEXT("the carry comes back"), Next, FVector(372.0, 0.0, 0.0), 1e-9f);
		});

		It("absorbs a carry whose command is gone and flies the own velocity alone", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			const TArray<FFlightCarryCommand> Commands;
			FVector SeenOwn = FVector::ZeroVector;
			const FVector Next = FlightCarry::Fly(States, Commands, FVector(100.0, 0.0, 0.0),
				[&SeenOwn](const FVector& OwnMs) { SeenOwn = OwnMs; return FlightCarry::StepToward(OwnMs, FVector(60.0, 0.0, 0.0), 446.f, 1.f / 120.f); },
				1.f / 120.f);
			TestEqual(TEXT("the law sees the whole body velocity"), SeenOwn, FVector(100.0, 0.0, 0.0), 1e-9f);
			TestEqual(TEXT("the law's step is the whole change"), Next, FVector(96.283333, 0.0, 0.0), 1e-4f);
		});

		It("absorbs a carry whose serial changed and starts its replacement at zero", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonA(), 2, FVector::ZeroVector, 10.f));
			const FVector Next = FlightCarry::Fly(States, Commands, FVector(100.0, 0.0, 0.0),
				[](const FVector& OwnMs) { return OwnMs; }, 1.f / 120.f);
			TestEqual(TEXT("the absorbed velocity stays in the body"), Next, FVector(100.0, 0.0, 0.0), 1e-9f);
			TestEqual(TEXT("one state"), States.Num(), 1);
			if (States.Num() == 1)
			{
				TestEqual(TEXT("new serial"), States[0].Serial, 2u);
				TestEqual(TEXT("started at zero"), States[0].VelocityMs, FVector::ZeroVector, 0.f);
			}
		});

		It("changes the body only by the carry that steps", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			States.Add(State(ReasonB(), 5, FVector::ZeroVector));
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonA(), 1, FVector(100.0, 0.0, 0.0)));
			Commands.Add(Command(ReasonB(), 5, FVector(50.0, 0.0, 0.0), 250.f));
			const FVector Next = FlightCarry::Fly(States, Commands, FVector(100.0, 0.0, 0.0),
				[](const FVector& OwnMs) { return OwnMs; }, 1.f / 120.f);
			TestEqual(TEXT("B's step"), Next - FVector(100.0, 0.0, 0.0), FVector(2.083333, 0.0, 0.0), 1e-4f);
		});

		It("returns the body untouched and changes nothing when Dt is not positive", [this]()
		{
			TArray<FFlightCarryState> States;
			States.Add(State(ReasonA(), 1, FVector(1.0, 2.0, 3.0)));
			TArray<FFlightCarryCommand> Commands;
			Commands.Add(Command(ReasonA(), 2));
			bool bLawCalled = false;
			const FVector Next = FlightCarry::Fly(States, Commands, FVector(5.0, 6.0, 7.0),
				[&bLawCalled](const FVector& OwnMs) { bLawCalled = true; return OwnMs; }, 0.f);
			TestEqual(TEXT("body returned"), Next, FVector(5.0, 6.0, 7.0), 0.f);
			TestFalse(TEXT("the law is not called"), bLawCalled);
			TestEqual(TEXT("one state"), States.Num(), 1);
			if (States.Num() == 1)
			{
				TestEqual(TEXT("serial unchanged"), States[0].Serial, 1u);
				TestEqual(TEXT("velocity unchanged"), States[0].VelocityMs, FVector(1.0, 2.0, 3.0), 0.f);
			}
		});
	});
}

#endif

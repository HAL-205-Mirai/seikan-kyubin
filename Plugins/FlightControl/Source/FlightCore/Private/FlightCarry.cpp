#include "FlightCarry.h"

namespace FlightCarry
{
	namespace
	{
		const FFlightCarryCommand* FindCarryCommand(const TArray<FFlightCarryCommand>& Commands, FName Reason)
		{
			return Commands.FindByPredicate([Reason](const FFlightCarryCommand& Command) { return Command.Reason == Reason; });
		}
	}

	FVector StepToward(const FVector& CurrentMs, const FVector& TargetMs, float RateMs2, float Dt)
	{
		if (Dt <= 0.f || !FMath::IsFinite(RateMs2) || TargetMs.ContainsNaN())
		{
			return CurrentMs;
		}
		const FVector Delta = TargetMs - CurrentMs;
		const double Distance = Delta.Size();
		if (Distance <= 0.0)
		{
			return CurrentMs;
		}
		const double Step = FMath::Max(static_cast<double>(RateMs2), 0.0) * static_cast<double>(Dt);
		if (Step >= Distance)
		{
			return TargetMs;
		}
		return CurrentMs + Delta * (Step / Distance);
	}

	void Reconcile(TArray<FFlightCarryState>& States, const TArray<FFlightCarryCommand>& Commands)
	{
		for (int32 Index = States.Num() - 1; Index >= 0; --Index)
		{
			const FFlightCarryCommand* Command = FindCarryCommand(Commands, States[Index].Reason);
			if (!Command || Command->Serial != States[Index].Serial)
			{
				States.RemoveAt(Index);
			}
		}
		for (const FFlightCarryCommand& Command : Commands)
		{
			const bool bHasState = States.ContainsByPredicate([&Command](const FFlightCarryState& State) { return State.Reason == Command.Reason; });
			if (!bHasState)
			{
				FFlightCarryState NewState;
				NewState.Reason = Command.Reason;
				NewState.Serial = Command.Serial;
				States.Add(NewState);
			}
		}
	}

	FVector Sum(const TArray<FFlightCarryState>& States)
	{
		FVector Total = FVector::ZeroVector;
		for (const FFlightCarryState& State : States)
		{
			Total += State.VelocityMs;
		}
		return Total;
	}

	FVector Fly(TArray<FFlightCarryState>& States, const TArray<FFlightCarryCommand>& Commands, const FVector& BodyMs, TFunctionRef<FVector(const FVector& OwnMs)> FlyOwn, float Dt)
	{
		if (Dt <= 0.f)
		{
			return BodyMs;
		}
		Reconcile(States, Commands);
		const FVector OwnNext = FlyOwn(BodyMs - Sum(States));
		for (FFlightCarryState& State : States)
		{
			const FFlightCarryCommand* Command = FindCarryCommand(Commands, State.Reason);
			if (Command)
			{
				State.VelocityMs = StepToward(State.VelocityMs, Command->TargetMs, Command->RateMs2, Dt);
			}
		}
		return OwnNext + Sum(States);
	}
}

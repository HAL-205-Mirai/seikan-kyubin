#include "SeparatorFog/FogFlowMath.h"

namespace FogFlowMathPrivate
{
	using namespace FogFlowMath;

	/** In body radii: the cloud is gone inside the first and untouched past the second. */
	constexpr double ClearInner = 0.6;
	constexpr double ClearOuter = 1.4;
	/** In body radii: the push rises from the path to the first and holds to the second; it ends at the body's reach. */
	constexpr double PushRise = 0.5;
	constexpr double PushHold = 1.0;

	const FIntVector Size(CellsX, CellsY, CellsZ);

	bool IsInside(const FIntVector& Cell)
	{
		return Cell.X >= 0 && Cell.Y >= 0 && Cell.Z >= 0 && Cell.X < CellsX && Cell.Y < CellsY && Cell.Z < CellsZ;
	}

	int32 IndexOf(const FIntVector& Cell)
	{
		return (Cell.Z * CellsY + Cell.Y) * CellsX + Cell.X;
	}

	FIntVector CellOf(const FVector& World)
	{
		return FIntVector(FMath::FloorToInt32(World.X / CellCm), FMath::FloorToInt32(World.Y / CellCm), FMath::FloorToInt32(World.Z / CellCm));
	}
}

FogFlowMath::FGrid FogFlowMath::MakeGrid()
{
	FGrid Grid;
	Grid.Cells.SetNum(CellsX * CellsY * CellsZ);
	return Grid;
}

FIntVector FogFlowMath::OriginCellFor(const FVector& Centre)
{
	return FogFlowMathPrivate::CellOf(Centre) - FogFlowMathPrivate::Size / 2;
}

void FogFlowMath::MoveGrid(FGrid& Grid, const FIntVector& NewOriginCell)
{
	using namespace FogFlowMathPrivate;
	const FIntVector Shift = NewOriginCell - Grid.OriginCell;
	Grid.OriginCell = NewOriginCell;
	if (Shift == FIntVector::ZeroValue || !Grid.bDisturbed) return;
	TArray<FCell> Moved;
	Moved.SetNum(Grid.Cells.Num());
	for (int32 Z = 0; Z < CellsZ; ++Z) for (int32 Y = 0; Y < CellsY; ++Y) for (int32 X = 0; X < CellsX; ++X)
	{
		const FIntVector From = FIntVector(X, Y, Z) + Shift;
		if (IsInside(From)) Moved[IndexOf(FIntVector(X, Y, Z))] = Grid.Cells[IndexOf(From)];
	}
	Grid.Cells = MoveTemp(Moved);
}

FVector FogFlowMath::PathEnd(const FVector& Position, const FVector& Velocity, const double LeadSeconds)
{
	return Position + Velocity * LeadSeconds;
}

void FogFlowMath::Stamp(FGrid& Grid, const FVector& From, const FVector& To, const FBody& Body, const double OpenShare)
{
	using namespace FogFlowMathPrivate;
	const double RadiusCm = Body.RadiusCm;
	const double PushReach = Body.PushReachRadii;
	const FVector Reach(RadiusCm * PushReach);
	const FVector Heading = (To - From).GetSafeNormal();
	const FIntVector Low = (CellOf(From.ComponentMin(To) - Reach) - Grid.OriginCell).ComponentMax(FIntVector::ZeroValue);
	const FIntVector High = (CellOf(From.ComponentMax(To) + Reach) - Grid.OriginCell).ComponentMin(Size - FIntVector(1));
	for (int32 Z = Low.Z; Z <= High.Z; ++Z) for (int32 Y = Low.Y; Y <= High.Y; ++Y) for (int32 X = Low.X; X <= High.X; ++X)
	{
		const FVector Centre = (FVector(Grid.OriginCell + FIntVector(X, Y, Z)) + 0.5) * CellCm;
		const FVector FromPath = Centre - FMath::ClosestPointOnSegment(Centre, From, To);
		const double Distance = FromPath.Size();
		const double InRadii = Distance / RadiusCm;
		if (InRadii >= PushReach) continue;
		FCell& Cell = Grid.Cells[IndexOf(FIntVector(X, Y, Z))];
		const float Clear = float(1.0 - FMath::SmoothStep(ClearInner, ClearOuter, InRadii));
		Cell.Clear = FMath::Max(Cell.Clear, FMath::Min(Clear, Cell.Clear + float(OpenShare)));
		const double Push = FMath::SmoothStep(0.0, PushRise, InRadii) * (1.0 - FMath::SmoothStep(PushHold, PushReach, InRadii));
		const double Pushed = Cell.Push.Size();
		if (Push > Pushed) Cell.Push = FVector3f(FMath::Lerp(FromPath / Distance, Heading, Body.Drag).GetSafeNormal() * FMath::Min(Push, Pushed + OpenShare));
		Grid.bDisturbed = true;
	}
}

void FogFlowMath::Decay(FGrid& Grid, const double DeltaSeconds, const double RegrowSeconds)
{
	if (!Grid.bDisturbed) return;
	const float Step = float(DeltaSeconds / RegrowSeconds);
	bool bAnyLeft = false;
	for (FCell& Cell : Grid.Cells)
	{
		Cell.Clear = FMath::Max(Cell.Clear - Step, 0.f);
		const float Push = Cell.Push.Size();
		Cell.Push = Push > Step ? Cell.Push * ((Push - Step) / Push) : FVector3f::ZeroVector;
		bAnyLeft |= Cell.Clear > 0.f || Push > Step;
	}
	Grid.bDisturbed = bAnyLeft;
}

FogFlowMath::FCell FogFlowMath::CellAt(const FGrid& Grid, const FVector& World)
{
	using namespace FogFlowMathPrivate;
	const FIntVector Cell = CellOf(World) - Grid.OriginCell;
	return IsInside(Cell) ? Grid.Cells[IndexOf(Cell)] : FCell();
}

FIntPoint FogFlowMath::TexelOf(const int32 X, const int32 Y, const int32 Z)
{
	return FIntPoint(X + (Z % TilesPerRow) * CellsX, Y + (Z / TilesPerRow) * CellsY);
}

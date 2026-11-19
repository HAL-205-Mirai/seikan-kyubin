#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "SeparatorFog/FogFlowMath.h"

BEGIN_DEFINE_SPEC(FFogFlowMathSpec, "SKKB.SeparatorFog.Flow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	const FVector Ship = FVector(123456.0, -65432.0, 4321.0);
	const double Radius = 3000.0;

	FogFlowMath::FGrid GridAroundShip() const
	{
		FogFlowMath::FGrid Grid = FogFlowMath::MakeGrid();
		FogFlowMath::MoveGrid(Grid, FogFlowMath::OriginCellFor(Ship));
		return Grid;
	}

	FogFlowMath::FBody Body(const double Drag = 0.0, const double PushReachRadii = 2.5) const
	{
		return FogFlowMath::FBody{ Radius, PushReachRadii, Drag };
	}
END_DEFINE_SPEC(FFogFlowMathSpec)

void FFogFlowMathSpec::Define()
{
	It("centres the grid on the ship in whole cells", [this]()
	{
		using namespace FogFlowMath;
		const FIntVector Origin = OriginCellFor(Ship);
		const FVector Centre = (FVector(Origin) + FVector(CellsX, CellsY, CellsZ) * 0.5) * CellCm;
		TestTrue(TEXT("within one cell of the ship"), (Centre - Ship).GetAbsMax() <= CellCm);
		TestEqual(TEXT("a move smaller than a cell keeps the origin"), OriginCellFor(Ship + FVector(1.0, 1.0, 1.0)), Origin);
		TestEqual(TEXT("a move of three cells shifts the origin by three"), OriginCellFor(Ship + FVector(3.0 * CellCm, 0.0, 0.0)), Origin + FIntVector(3, 0, 0));
	});

	It("clears the path of a body and leaves the cloud beyond its reach alone", [this]()
	{
		FogFlowMath::FGrid Grid = GridAroundShip();
		const FVector To = Ship + FVector(20000.0, 0.0, 0.0);
		FogFlowMath::Stamp(Grid, Ship, To, Body());
		TestTrue(TEXT("grid is disturbed"), Grid.bDisturbed);
		TestEqual(TEXT("start of the path"), FogFlowMath::CellAt(Grid, Ship).Clear, 1.f, 0.01f);
		TestEqual(TEXT("middle of the path"), FogFlowMath::CellAt(Grid, Ship + FVector(10000.0, 0.0, 0.0)).Clear, 1.f, 0.01f);
		TestEqual(TEXT("end of the path"), FogFlowMath::CellAt(Grid, To).Clear, 1.f, 0.01f);
		TestEqual(TEXT("far to the side"), FogFlowMath::CellAt(Grid, Ship + FVector(10000.0, 12000.0, 0.0)).Clear, 0.f, 0.001f);
		TestEqual(TEXT("far above"), FogFlowMath::CellAt(Grid, Ship + FVector(10000.0, 0.0, 9000.0)).Clear, 0.f, 0.001f);
	});

	It("clears a slanted path the same as a level one", [this]()
	{
		FogFlowMath::FGrid Grid = GridAroundShip();
		const FVector Slant = FVector(12000.0, 9000.0, 7000.0);
		FogFlowMath::Stamp(Grid, Ship - Slant, Ship + Slant, Body());
		for (const double Along : { -1.0, -0.5, 0.0, 0.5, 1.0 })
		{
			TestEqual(*FString::Printf(TEXT("on the path at %.1f"), Along), FogFlowMath::CellAt(Grid, Ship + Slant * Along).Clear, 1.f, 0.01f);
		}
		// The same height as the far end of the path, but under its start: a vertical column would clear this.
		TestEqual(TEXT("off the path"), FogFlowMath::CellAt(Grid, Ship + FVector(-Slant.X, -Slant.Y, Slant.Z)).Clear, 0.f, 0.001f);
	});

	It("pushes the cloud beside the path away from it", [this]()
	{
		FogFlowMath::FGrid Grid = GridAroundShip();
		FogFlowMath::Stamp(Grid, Ship, Ship + FVector(20000.0, 0.0, 0.0), Body());
		const FVector3f Left = FogFlowMath::CellAt(Grid, Ship + FVector(10000.0, 4000.0, 0.0)).Push;
		const FVector3f Below = FogFlowMath::CellAt(Grid, Ship + FVector(10000.0, 0.0, -4000.0)).Push;
		TestTrue(TEXT("left of the path is pushed left"), Left.Y > 0.2f && FMath::Abs(Left.X) < 0.2f);
		TestTrue(TEXT("below the path is pushed down"), Below.Z < -0.2f);
		TestTrue(TEXT("never more than the full push"), Left.Size() <= 1.001f && Below.Size() <= 1.001f);
		TestTrue(TEXT("no push far away"), FogFlowMath::CellAt(Grid, Ship + FVector(10000.0, 15000.0, 0.0)).Push.IsNearlyZero());
	});

	It("drags the cloud beside the path along the heading", [this]()
	{
		const FVector To = Ship + FVector(20000.0, 0.0, 0.0);
		const FVector Beside = Ship + FVector(10000.0, 4000.0, 0.0);
		FogFlowMath::FGrid Dragged = GridAroundShip();
		FogFlowMath::Stamp(Dragged, Ship, To, Body(0.5));
		const FVector3f Push = FogFlowMath::CellAt(Dragged, Beside).Push;
		TestTrue(TEXT("still pushed away from the path"), Push.Y > 0.2f);
		TestTrue(TEXT("and carried along the heading"), Push.X > 0.2f);
		TestTrue(TEXT("never more than the full push"), Push.Size() <= 1.001f);
		FogFlowMath::FGrid Still = GridAroundShip();
		FogFlowMath::Stamp(Still, Ship, Ship, Body(0.5));
		const FVector Probe = Ship + FVector(0.0, 4000.0, 0.0);
		const FVector ProbeCellCentre = (FVector(FMath::FloorToDouble(Probe.X / FogFlowMath::CellCm), FMath::FloorToDouble(Probe.Y / FogFlowMath::CellCm),
			FMath::FloorToDouble(Probe.Z / FogFlowMath::CellCm)) + 0.5) * FogFlowMath::CellCm;
		const FVector3f StraightOut = FVector3f((ProbeCellCentre - Ship).GetSafeNormal());
		TestTrue(TEXT("a body at rest pushes straight out, with no heading"), (FogFlowMath::CellAt(Still, Probe).Push.GetSafeNormal() | StraightOut) > 0.9999f);
	});

	It("opens the cloud ahead of a moving body, and only around a body at rest", [this]()
	{
		const FVector End = FogFlowMath::PathEnd(Ship, FVector(6000.0, 0.0, 0.0), 1.5);
		TestEqual(TEXT("the path ends where the body is after the lead time"), End, Ship + FVector(9000.0, 0.0, 0.0));
		TestEqual(TEXT("a body at rest has no lead"), FogFlowMath::PathEnd(Ship, FVector::ZeroVector, 1.5), Ship);
		FogFlowMath::FGrid Grid = GridAroundShip();
		FogFlowMath::Stamp(Grid, Ship, End, Body());
		TestEqual(TEXT("clear at the end of the lead"), FogFlowMath::CellAt(Grid, End).Clear, 1.f, 0.01f);
		TestEqual(TEXT("untouched far ahead"), FogFlowMath::CellAt(Grid, Ship + FVector(17000.0, 0.0, 0.0)).Clear, 0.f, 0.001f);
	});

	It("pushes the cloud out to the reach of the body", [this]()
	{
		const FVector Beside = Ship + FVector(10000.0, 9000.0, 0.0);
		FogFlowMath::FGrid Narrow = GridAroundShip();
		FogFlowMath::Stamp(Narrow, Ship, Ship + FVector(20000.0, 0.0, 0.0), Body(0.0, 2.5));
		TestTrue(TEXT("three radii away is past a reach of 2.5"), FogFlowMath::CellAt(Narrow, Beside).Push.IsNearlyZero());
		FogFlowMath::FGrid Wide = GridAroundShip();
		FogFlowMath::Stamp(Wide, Ship, Ship + FVector(20000.0, 0.0, 0.0), Body(0.0, 4.0));
		TestTrue(TEXT("and inside a reach of 4"), FogFlowMath::CellAt(Wide, Beside).Push.Y > 0.1f);
		TestEqual(TEXT("the cleared width does not follow the reach"), FogFlowMath::CellAt(Wide, Ship + FVector(10000.0, 6000.0, 0.0)).Clear, 0.f, 0.001f);
	});

	It("fades a hole in over several calls", [this]()
	{
		const FVector Beside = Ship + FVector(0.0, 3000.0, 0.0);
		FogFlowMath::FGrid Grid = GridAroundShip();
		FogFlowMath::Stamp(Grid, Ship, Ship, Body(), 0.25);
		TestEqual(TEXT("one call opens a quarter"), FogFlowMath::CellAt(Grid, Ship).Clear, 0.25f, 0.01f);
		TestEqual(TEXT("and pushes a quarter"), FogFlowMath::CellAt(Grid, Beside).Push.Size(), 0.25f, 0.01f);
		for (int32 Call = 0; Call < 5; ++Call) FogFlowMath::Stamp(Grid, Ship, Ship, Body(), 0.25);
		TestEqual(TEXT("further calls open it fully and no more"), FogFlowMath::CellAt(Grid, Ship).Clear, 1.f, 0.01f);
		TestEqual(TEXT("the push ends at its full share"), FogFlowMath::CellAt(Grid, Beside).Push.Size(), 1.f, 0.01f);
	});

	It("returns the cloud after the regrow time and not much sooner", [this]()
	{
		FogFlowMath::FGrid Grid = GridAroundShip();
		FogFlowMath::Stamp(Grid, Ship, Ship, Body());
		for (int32 Step = 0; Step < 105; ++Step) FogFlowMath::Decay(Grid, 1.0 / 30.0, 7.0);
		TestTrue(TEXT("half way: still mostly clear"), FogFlowMath::CellAt(Grid, Ship).Clear > 0.4f);
		TestTrue(TEXT("half way: still disturbed"), Grid.bDisturbed);
		for (int32 Step = 0; Step < 110; ++Step) FogFlowMath::Decay(Grid, 1.0 / 30.0, 7.0);
		TestEqual(TEXT("after the regrow time"), FogFlowMath::CellAt(Grid, Ship).Clear, 0.f, 0.001f);
		TestTrue(TEXT("push is gone too"), FogFlowMath::CellAt(Grid, Ship + FVector(0.0, 4000.0, 0.0)).Push.IsNearlyZero());
		TestFalse(TEXT("grid is at rest"), Grid.bDisturbed);
	});

	It("keeps a hole in place when the grid moves, and starts new cells at rest", [this]()
	{
		using namespace FogFlowMath;
		FGrid Grid = GridAroundShip();
		Stamp(Grid, Ship, Ship, Body());
		const FIntVector Shift(5, -3, 2);
		MoveGrid(Grid, Grid.OriginCell + Shift);
		TestEqual(TEXT("hole stays at its world position"), CellAt(Grid, Ship).Clear, 1.f, 0.01f);
		// Moving back and forth by the whole grid brings in only new cells.
		MoveGrid(Grid, Grid.OriginCell + FIntVector(CellsX, 0, 0));
		MoveGrid(Grid, Grid.OriginCell - FIntVector(CellsX, 0, 0));
		TestEqual(TEXT("a hole that left the grid is forgotten"), CellAt(Grid, Ship).Clear, 0.f, 0.001f);
		TestEqual(TEXT("outside the grid is at rest"), CellAt(Grid, Ship + FVector(CellsX * CellCm, 0.0, 0.0)).Clear, 0.f, 0.001f);
	});

	It("gives every cell its own texel inside the texture", [this]()
	{
		using namespace FogFlowMath;
		TSet<FIntPoint> Texels;
		bool bInside = true;
		for (int32 Z = 0; Z < CellsZ; ++Z) for (int32 Y = 0; Y < CellsY; Y += 19) for (int32 X = 0; X < CellsX; X += 19)
		{
			const FIntPoint Texel = TexelOf(X, Y, Z);
			bInside &= Texel.X >= 0 && Texel.Y >= 0 && Texel.X < TextureWidth && Texel.Y < TextureHeight;
			Texels.Add(Texel);
		}
		TestTrue(TEXT("inside the texture"), bInside);
		TestEqual(TEXT("no two cells share a texel"), Texels.Num(), CellsZ * 6 * 6);
		TestEqual(TEXT("layers go left to right, then down"), TexelOf(1, 2, TilesPerRow + 1), FIntPoint(CellsX + 1, CellsY + 2));
	});
}

#endif

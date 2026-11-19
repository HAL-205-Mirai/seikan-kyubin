#pragma once

#include "CoreMinimal.h"

/**
 * How bodies clear and push the clouds of the fog areas: a grid of cells that follows the ship. A body writes its path
 * into the grid; every cell then returns to rest on its own. There is no fluid solve. Lengths are cm.
 */
namespace FogFlowMath
{
	constexpr int32 CellsX = 96;
	constexpr int32 CellsY = 96;
	constexpr int32 CellsZ = 24;
	constexpr double CellCm = 1000.0;
	/** The grid is stored as one 2D tile per Z layer, this many tiles to a row. */
	constexpr int32 TilesPerRow = 8;

	struct FCell
	{
		/** 0 leaves the cloud alone, 1 removes it. */
		float Clear = 0.f;
		/** Which way the cloud is pushed, and how far as a share of the full push distance. */
		FVector3f Push = FVector3f::ZeroVector;
	};

	struct FGrid
	{
		/** The cell at the grid's lowest corner, in whole cells from the world origin. */
		FIntVector OriginCell = FIntVector::ZeroValue;
		TArray<FCell> Cells;
		/** False while every cell is at rest, so nothing needs to decay or upload. */
		bool bDisturbed = false;
	};

	SEIKANKYUBIN_API FGrid MakeGrid();

	/** The origin cell that centres the grid on a point. */
	SEIKANKYUBIN_API FIntVector OriginCellFor(const FVector& Centre);

	/** Moves the grid by whole cells: every cell keeps its world position, and cells that enter are at rest. */
	SEIKANKYUBIN_API void MoveGrid(FGrid& Grid, const FIntVector& NewOriginCell);

	struct FBody
	{
		/** The cloud is gone within about this distance of the path. */
		double RadiusCm = 3000.0;
		/** In radii: the cloud is pushed out to this distance from the path. */
		double PushReachRadii = 2.5;
		/** Share of the push that follows the heading, 0 to 1. */
		double Drag = 0.0;
	};

	/** Where the path of a moving body ends: ahead of it, so the cloud opens before it arrives. */
	SEIKANKYUBIN_API FVector PathEnd(const FVector& Position, const FVector& Velocity, double LeadSeconds);

	/**
	 * A body moved from one point to another: clears its path and pushes the cloud around it away. One call opens the
	 * cloud by at most OpenShare of the whole way, so a hole fades in over several calls; 1 opens it at once.
	 */
	SEIKANKYUBIN_API void Stamp(FGrid& Grid, const FVector& From, const FVector& To, const FBody& Body, double OpenShare = 1.0);

	/** Returns every cell toward rest; a fully cleared cell is back after RegrowSeconds. */
	SEIKANKYUBIN_API void Decay(FGrid& Grid, double DeltaSeconds, double RegrowSeconds);

	/** The cell that holds a world position; a cell at rest outside the grid. */
	SEIKANKYUBIN_API FCell CellAt(const FGrid& Grid, const FVector& World);

	/** Where a cell sits in the 2D texture. */
	SEIKANKYUBIN_API FIntPoint TexelOf(int32 X, int32 Y, int32 Z);
	constexpr int32 TextureWidth = CellsX * TilesPerRow;
	constexpr int32 TextureHeight = CellsY * (CellsZ / TilesPerRow);
	static_assert(CellsZ % TilesPerRow == 0, "Every texture row of tiles holds whole layers");
}

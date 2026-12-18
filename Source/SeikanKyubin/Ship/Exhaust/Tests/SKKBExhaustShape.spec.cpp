#include "CoreMinimal.h"

#include "Misc/AutomationTest.h"

#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "KismetProceduralMeshLibrary.h"
#include "ProceduralMeshComponent.h"
#include "Ship/Exhaust/SKKBExhaustNozzle.h"
#include "Ship/Exhaust/SKKBExhaustShape.h"
#include "Ship/Exhaust/Tests/Golden/SKKBExhaustGoldenMotion.h"
#include "Ship/Exhaust/Tests/Golden/SKKBExhaustGoldenParams.h"
#include "Ship/Exhaust/Tests/Golden/SKKBExhaustGoldenShape.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBExhaustShapeSpecValues
{
	/** How many triangles above the area floor a mesh has, and how many of them face the way their normals do. */
	struct FMeshFaceCounts
	{
		int32 Considered = 0;
		int32 Outward = 0;
	};

	/** A golden vector in prototype axes, mapped the way the shape maps its own output. */
	FVector ToUe(const double P[3])
	{
		return FVector(P[2], -P[0], P[1]);
	}

	bool IsFinite(const FVector& V)
	{
		return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y) && FMath::IsFinite(V.Z);
	}

	bool IsFinite(const FVector2D& V)
	{
		return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y);
	}

	bool IsFinite(const FSKKBExhaustMeshData& Mesh)
	{
		for (const FVector& Position : Mesh.Positions)
		{
			if (!IsFinite(Position))
			{
				return false;
			}
		}
		for (const FVector& Normal : Mesh.Normals)
		{
			if (!IsFinite(Normal))
			{
				return false;
			}
		}
		for (const TArray<FVector2D>* UVs : { &Mesh.UV0, &Mesh.UV1, &Mesh.UV2 })
		{
			for (const FVector2D& UV : *UVs)
			{
				if (!IsFinite(UV))
				{
					return false;
				}
			}
		}
		return true;
	}
}

BEGIN_DEFINE_SPEC(FSKKBExhaustShapeSpec, "SKKB.Ship.Exhaust.Shape",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** Compares a rolled piece's shape fields with a golden rolled piece. */
	void CheckRolledPiece(const FString& Prefix, const FSKKBExhaustRolledPiece& Actual,
		const SKKBExhaustGolden::FRolledPiece& Expected);

	/** Compares a built piece with a golden scale row's piece (visible pieces only; the central piece's material-default uniforms are skipped). */
	void CheckPiece(const FString& Prefix, const FSKKBExhaustPiece& Actual, const SKKBExhaustGolden::FPieceUniforms& Expected);

	/** Compares a scaled frame's root glow and sparkles with a golden scale row. */
	void CheckFrame(const FString& Prefix, const FSKKBExhaustFrame& Actual, const SKKBExhaustGolden::FScaleRow& Expected);

	/** Builds every visible piece of Frame into OutMeshes (indexed by piece). */
	void BuildVisiblePieces(const FSKKBExhaustFrame& Frame, float UnitsToCm, TArray<FSKKBExhaustMeshData>& OutMeshes);

	/** Adds Mesh's triangles above the area floor to Counts, counting those that face the way their vertex normals do. */
	void AddMeshFaces(const FSKKBExhaustMeshData& Mesh, const TArray<int32>& Triangles,
		SKKBExhaustShapeSpecValues::FMeshFaceCounts& InOutCounts);

	/** Tests that at least 99% of the frame's triangles above the area floor face the way their normals do. */
	void TestMeshFaces(const FString& Label, const SKKBExhaustShapeSpecValues::FMeshFaceCounts& Counts);

END_DEFINE_SPEC(FSKKBExhaustShapeSpec)

void FSKKBExhaustShapeSpec::CheckRolledPiece(const FString& Prefix, const FSKKBExhaustRolledPiece& Actual,
	const SKKBExhaustGolden::FRolledPiece& Expected)
{
	TestEqual(*FString::Printf(TEXT("%s: bCentral"), *Prefix), Actual.bCentral ? 1 : 0, Expected.bCentral ? 1 : 0);
	TestEqual(*FString::Printf(TEXT("%s: Tier"), *Prefix), Actual.Tier, Expected.Tier);
	TestEqual(*FString::Printf(TEXT("%s: PhiCenter"), *Prefix), Actual.PhiCenter, Expected.PhiCenter, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: HalfArc"), *Prefix), Actual.HalfArc, Expected.HalfArc, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: LenJitter"), *Prefix), Actual.LenJitter, Expected.LenJitter, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: FlareJitter"), *Prefix), Actual.FlareJitter, Expected.FlareJitter, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: ThickMult"), *Prefix), Actual.ThickMult, Expected.ThickMult, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: ArchDepth"), *Prefix), Actual.ArchDepth, Expected.ArchDepth, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: LeanX"), *Prefix), Actual.LeanX, Expected.LeanX, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: LeanY"), *Prefix), Actual.LeanY, Expected.LeanY, 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: SpikeA.x"), *Prefix), Actual.SpikeA.X, Expected.SpikeA[0], 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: SpikeA.y"), *Prefix), Actual.SpikeA.Y, Expected.SpikeA[1], 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: SpikeA.z"), *Prefix), Actual.SpikeA.Z, Expected.SpikeA[2], 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: SpikeB.x"), *Prefix), Actual.SpikeB.X, Expected.SpikeB[0], 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: SpikeB.y"), *Prefix), Actual.SpikeB.Y, Expected.SpikeB[1], 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: SpikeB.z"), *Prefix), Actual.SpikeB.Z, Expected.SpikeB[2], 1e-9);
	TestEqual(*FString::Printf(TEXT("%s: Seed"), *Prefix), Actual.Seed, Expected.Seed, 1e-9);
}

void FSKKBExhaustShapeSpec::CheckPiece(const FString& Prefix, const FSKKBExhaustPiece& Actual,
	const SKKBExhaustGolden::FPieceUniforms& Expected)
{
	TestEqual(*FString::Printf(TEXT("%s: bVisible"), *Prefix), Actual.bVisible ? 1 : 0, Expected.bVisible ? 1 : 0);
	if (!Expected.bVisible)
	{
		return;
	}

	TestEqual(*FString::Printf(TEXT("%s: RenderOrder"), *Prefix), Actual.RenderOrder, Expected.RenderOrder);
	TestEqual(*FString::Printf(TEXT("%s: AnchorDz"), *Prefix), static_cast<double>(Actual.AnchorDz), Expected.AnchorDz, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: IsCentral"), *Prefix), static_cast<double>(Actual.IsCentral), Expected.IsCentral, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: RootRadius"), *Prefix), static_cast<double>(Actual.RootRadius), Expected.RootRadius, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: RootThick"), *Prefix), static_cast<double>(Actual.RootThick), Expected.RootThick, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: MinTipThick"), *Prefix), static_cast<double>(Actual.MinTipThick), Expected.MinTipThick, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: Length"), *Prefix), static_cast<double>(Actual.Length), Expected.Length, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: FlareSlope"), *Prefix), static_cast<double>(Actual.FlareSlope), Expected.FlareSlope, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: ArchDepth"), *Prefix), static_cast<double>(Actual.ArchDepth), Expected.ArchDepth, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: LeanX"), *Prefix), static_cast<double>(Actual.Lean.X), Expected.LeanX, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: LeanY"), *Prefix), static_cast<double>(Actual.Lean.Y), Expected.LeanY, 1e-5);
	if (Expected.IsCentral <= 0.5)
	{
		TestEqual(*FString::Printf(TEXT("%s: PhiCenter"), *Prefix), static_cast<double>(Actual.PhiCenter), Expected.PhiCenter, 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: HalfArc"), *Prefix), static_cast<double>(Actual.HalfArc), Expected.HalfArc, 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: SpikeA.x"), *Prefix), static_cast<double>(Actual.SpikeA.X), Expected.SpikeA[0], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: SpikeA.y"), *Prefix), static_cast<double>(Actual.SpikeA.Y), Expected.SpikeA[1], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: SpikeA.z"), *Prefix), static_cast<double>(Actual.SpikeA.Z), Expected.SpikeA[2], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: SpikeB.x"), *Prefix), static_cast<double>(Actual.SpikeB.X), Expected.SpikeB[0], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: SpikeB.y"), *Prefix), static_cast<double>(Actual.SpikeB.Y), Expected.SpikeB[1], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: SpikeB.z"), *Prefix), static_cast<double>(Actual.SpikeB.Z), Expected.SpikeB[2], 1e-5);
	}
	TestEqual(*FString::Printf(TEXT("%s: Seed"), *Prefix), static_cast<double>(Actual.Seed), Expected.Seed, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: SkirtIndex"), *Prefix), static_cast<double>(Actual.SkirtIndex), Expected.SkirtIndex, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: TeethAmp"), *Prefix), static_cast<double>(Actual.TeethAmp), Expected.TeethAmp, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: PieceFade"), *Prefix), static_cast<double>(Actual.PieceFade), Expected.PieceFade, 1e-5);
	TestEqual(*FString::Printf(TEXT("%s: Intensity"), *Prefix), static_cast<double>(Actual.Intensity), Expected.Intensity, 1e-5);
}

void FSKKBExhaustShapeSpec::CheckFrame(const FString& Prefix, const FSKKBExhaustFrame& Actual,
	const SKKBExhaustGolden::FScaleRow& Expected)
{
	TestEqual(*FString::Printf(TEXT("%s: bRootGlowVisible"), *Prefix), Actual.bRootGlowVisible ? 1 : 0,
		Expected.bRootGlowVisible ? 1 : 0);
	if (Expected.bRootGlowVisible)
	{
		TestEqual(*FString::Printf(TEXT("%s: RootGlowWidth"), *Prefix), static_cast<double>(Actual.RootGlowWidth),
			Expected.RootGlowWidth, 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: RootGlowDepth"), *Prefix), static_cast<double>(Actual.RootGlowDepth),
			Expected.RootGlowDepth, 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: RootGlowPower"), *Prefix), static_cast<double>(Actual.RootGlowPower),
			Expected.RootGlowPower, 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: RootGlowDz"), *Prefix), static_cast<double>(Actual.RootGlowDz),
			Expected.RootGlowDz, 1e-5);
	}

	TestEqual(*FString::Printf(TEXT("%s: SparkleFade"), *Prefix), static_cast<double>(Actual.SparkleFade),
		Expected.SparkleFade, 1e-5);
	for (int32 SparkleIndex = 0; SparkleIndex < SKKBExhaustShape::SparkleCount; ++SparkleIndex)
	{
		TestEqual(*FString::Printf(TEXT("%s: sparkle %d visible"), *Prefix, SparkleIndex),
			Actual.bSparkleVisible[SparkleIndex] ? 1 : 0, Expected.bSparkleVisible[SparkleIndex] ? 1 : 0);
		if (!Expected.bSparkleVisible[SparkleIndex])
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s: sparkle %d alpha"), *Prefix, SparkleIndex),
			static_cast<double>(Actual.SparkleAlpha[SparkleIndex]), Expected.SparkleAlpha[SparkleIndex], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: sparkle %d size"), *Prefix, SparkleIndex),
			static_cast<double>(Actual.SparkleSizeP[SparkleIndex]), Expected.SparkleSize[SparkleIndex], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: sparkle %d offset x"), *Prefix, SparkleIndex),
			static_cast<double>(Actual.SparkleOffsetP[SparkleIndex].X), Expected.SparkleOffset[SparkleIndex][0], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: sparkle %d offset y"), *Prefix, SparkleIndex),
			static_cast<double>(Actual.SparkleOffsetP[SparkleIndex].Y), Expected.SparkleOffset[SparkleIndex][1], 1e-5);
		TestEqual(*FString::Printf(TEXT("%s: sparkle %d offset z"), *Prefix, SparkleIndex),
			static_cast<double>(Actual.SparkleOffsetP[SparkleIndex].Z), Expected.SparkleOffset[SparkleIndex][2], 1e-5);
	}
}

void FSKKBExhaustShapeSpec::BuildVisiblePieces(const FSKKBExhaustFrame& Frame, const float UnitsToCm,
	TArray<FSKKBExhaustMeshData>& OutMeshes)
{
	OutMeshes.SetNum(SKKBExhaustShape::PieceCount);
	for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
	{
		if (Frame.Pieces[PieceIndex].bVisible)
		{
			SKKBExhaustShape::BuildPiece(Frame.Pieces[PieceIndex], UnitsToCm, OutMeshes[PieceIndex]);
		}
	}
}

void FSKKBExhaustShapeSpec::AddMeshFaces(const FSKKBExhaustMeshData& Mesh, const TArray<int32>& Triangles,
	SKKBExhaustShapeSpecValues::FMeshFaceCounts& InOutCounts)
{
	for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
	{
		const FVector A = Mesh.Positions[Triangles[Index]];
		const FVector B = Mesh.Positions[Triangles[Index + 1]];
		const FVector C = Mesh.Positions[Triangles[Index + 2]];
		const FVector CrossCB = FVector::CrossProduct(C - A, B - A);
		if (0.5 * CrossCB.Size() <= 1e-6)
		{
			continue;
		}
		++InOutCounts.Considered;
		const FVector NormalSum = Mesh.Normals[Triangles[Index]] + Mesh.Normals[Triangles[Index + 1]]
			+ Mesh.Normals[Triangles[Index + 2]];
		if (FVector::DotProduct(CrossCB, NormalSum) > 0.0)
		{
			++InOutCounts.Outward;
		}
	}
}

void FSKKBExhaustShapeSpec::TestMeshFaces(const FString& Label, const SKKBExhaustShapeSpecValues::FMeshFaceCounts& Counts)
{
	AddInfo(FString::Printf(TEXT("%s: %d of %d triangles above the area floor face outward (%.2f%%), %d inward"),
		*Label, Counts.Outward, Counts.Considered,
		Counts.Considered > 0 ? 100.0 * Counts.Outward / Counts.Considered : 0.0,
		Counts.Considered - Counts.Outward));
	TestTrue(*FString::Printf(TEXT("%s: has triangles above the area floor"), *Label), Counts.Considered > 0);
	TestTrue(*FString::Printf(TEXT("%s: at least 99%% face outward (%d/%d)"), *Label, Counts.Outward, Counts.Considered),
		static_cast<double>(Counts.Outward) >= 0.99 * Counts.Considered);
}

void FSKKBExhaustShapeSpec::Define()
{
	It("leaves a straight frame alone", [this]()
	{
		FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(SKKBExhaustShape::Roll(0), 1.f, 1.f, *MakeSKKBExhaustProtoTuning());
		uint8 Original[sizeof(Frame)];
		FMemory::Memcpy(Original, &Frame, sizeof(Frame));
		SKKBExhaustShape::ApplyTurnBend(Frame, FVector2f::ZeroVector);
		TestEqual(TEXT("every frame byte is unchanged"), FMemory::Memcmp(Original, &Frame, sizeof(Frame)), 0);
	});

	It("leans every piece by tan theta", [this]()
	{
		const FSKKBExhaustFrame Straight = SKKBExhaustShape::Scale(SKKBExhaustShape::Roll(0), 1.f, 1.f,
			*MakeSKKBExhaustProtoTuning());
		FSKKBExhaustFrame Right = Straight;
		FSKKBExhaustFrame Up = Straight;
		SKKBExhaustShape::ApplyTurnBend(Right, FVector2f(10.f, 0.f));
		SKKBExhaustShape::ApplyTurnBend(Up, FVector2f(0.f, 10.f));
		for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
		{
			const FVector2f RightDelta = Right.Pieces[Index].Lean - Straight.Pieces[Index].Lean;
			const FVector2f UpDelta = Up.Pieces[Index].Lean - Straight.Pieces[Index].Lean;
			TestTrue(FString::Printf(TEXT("piece %d leans along prototype -X for yaw"), Index),
				RightDelta.Equals(FVector2f(-0.176327f, 0.f), 1e-6f));
			TestTrue(FString::Printf(TEXT("piece %d leans along prototype +Y for pitch"), Index),
				UpDelta.Equals(FVector2f(0.f, 0.176327f), 1e-6f));
		}
	});

	It("moves the sparkles along the bend", [this]()
	{
		const FSKKBExhaustFrame Straight = SKKBExhaustShape::Scale(SKKBExhaustShape::Roll(0), 1.f, 1.f,
			*MakeSKKBExhaustProtoTuning());
		FSKKBExhaustFrame Bent = Straight;
		SKKBExhaustShape::ApplyTurnBend(Bent, FVector2f(10.f, 0.f));
		for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
		{
			const FVector3f& Offset = Straight.SparkleOffsetP[Index];
			const float Depth = -Offset.Z;
			const float ExpectedX = -0.176327f * Depth * Depth / Straight.Pieces[0].Length;
			TestTrue(FString::Printf(TEXT("sparkle %d moves across the flame with its squared depth"), Index),
				(Bent.SparkleOffsetP[Index] - Offset).Equals(FVector3f(ExpectedX, 0.f, 0.f), 1e-5f));
		}
	});

	It("bends the built tail toward the turn", [this]()
	{
		constexpr float UnitsToCm = 25.66146f;
		const FSKKBExhaustFrame Straight = SKKBExhaustShape::Scale(SKKBExhaustShape::Roll(0), 1.f, 1.f,
			*MakeSKKBExhaustProtoTuning());
		FSKKBExhaustFrame Right = Straight;
		FSKKBExhaustFrame Up = Straight;
		SKKBExhaustShape::ApplyTurnBend(Right, FVector2f(10.f, 0.f));
		SKKBExhaustShape::ApplyTurnBend(Up, FVector2f(0.f, 10.f));
		FSKKBExhaustMeshData StraightMesh, RightMesh, UpMesh;
		SKKBExhaustShape::BuildPiece(Straight.Pieces[0], UnitsToCm, StraightMesh);
		SKKBExhaustShape::BuildPiece(Right.Pieces[0], UnitsToCm, RightMesh);
		SKKBExhaustShape::BuildPiece(Up.Pieces[0], UnitsToCm, UpMesh);
		const double ShiftCm = 0.176327 * Straight.Pieces[0].Length * UnitsToCm;
		constexpr int32 LastRow = SKKBExhaustShape::SegU * (SKKBExhaustShape::SegAlpha + 1);
		for (int32 Index = LastRow; Index < StraightMesh.Positions.Num(); ++Index)
		{
			const FVector RightDelta = RightMesh.Positions[Index] - StraightMesh.Positions[Index];
			const FVector UpDelta = UpMesh.Positions[Index] - StraightMesh.Positions[Index];
			TestTrue(FString::Printf(TEXT("tail vertex %d moves toward UE +Y"), Index),
				RightDelta.Equals(FVector(0.0, ShiftCm, 0.0), 1e-3));
			TestTrue(FString::Printf(TEXT("tail vertex %d moves toward UE +Z"), Index),
				UpDelta.Equals(FVector(0.0, 0.0, ShiftCm), 1e-3));
		}
	});

	It("draws the prototype's random numbers", [this]()
	{
		for (const SKKBExhaustGolden::FRngRow& Row : SKKBExhaustGolden::RngRows)
		{
			FSKKBExhaustRng Rng(Row.Step, Row.Salt);
			for (int32 Draw = 0; Draw < 8; ++Draw)
			{
				TestEqual(*FString::Printf(TEXT("step %u, draw %d"), Row.Step, Draw), Rng.Next(), Row.Values[Draw], 1e-12);
			}
		}
	});

	It("rolls the prototype's pieces and sparkles", [this]()
	{
		for (const SKKBExhaustGolden::FRollRow& Row : SKKBExhaustGolden::RollRows)
		{
			const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(Row.Step);
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				CheckRolledPiece(FString::Printf(TEXT("step %u piece %d"), Row.Step, PieceIndex),
					Rolled.Pieces[PieceIndex], Row.Pieces[PieceIndex]);
			}
			for (int32 SparkleIndex = 0; SparkleIndex < SKKBExhaustShape::SparkleCount; ++SparkleIndex)
			{
				const FSKKBExhaustRolledSparkle& Actual = Rolled.Sparkles[SparkleIndex];
				const SKKBExhaustGolden::FRolledSparkle& Expected = Row.Sparkles[SparkleIndex];
				const FString Prefix = FString::Printf(TEXT("step %u sparkle %d"), Row.Step, SparkleIndex);
				TestEqual(*FString::Printf(TEXT("%s: bActive"), *Prefix), Actual.bActive ? 1 : 0, Expected.bActive ? 1 : 0);
				TestEqual(*FString::Printf(TEXT("%s: X"), *Prefix), Actual.X, Expected.X, 1e-9);
				TestEqual(*FString::Printf(TEXT("%s: Y"), *Prefix), Actual.Y, Expected.Y, 1e-9);
				TestEqual(*FString::Printf(TEXT("%s: Z"), *Prefix), Actual.Z, Expected.Z, 1e-9);
				TestEqual(*FString::Printf(TEXT("%s: Size"), *Prefix), Actual.Size, Expected.Size, 1e-9);
				TestEqual(*FString::Printf(TEXT("%s: Alpha"), *Prefix), Actual.Alpha, Expected.Alpha, 1e-9);
			}
		}
	});

	It("moves the pieces like the prototype's refined lifecycle", [this]()
	{
		for (const SKKBExhaustGolden::FMotionRollRow& Row : SKKBExhaustGolden::MotionRollRows)
		{
			const FSKKBExhaustRoll Rolled = SKKBExhaustShape::LifecycleRoll(Row.TimeS);
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				const FSKKBExhaustRolledPiece& Actual = Rolled.Pieces[PieceIndex];
				const SKKBExhaustGolden::FMotionRolledPiece& Expected = Row.Pieces[PieceIndex];
				const FString Prefix = FString::Printf(TEXT("t %.4f s piece %d"), Row.TimeS, PieceIndex);
				CheckRolledPiece(Prefix, Actual, Expected.Rolled);
				TestEqual(*FString::Printf(TEXT("%s: has a packet"), *Prefix), Actual.Packet.IsSet() ? 1 : 0,
					Expected.bHasPacket ? 1 : 0);
				if (Actual.Packet.IsSet() && Expected.bHasPacket)
				{
					TestEqual(*FString::Printf(TEXT("%s: Packet.Start"), *Prefix), Actual.Packet->Start, Expected.PacketStart, 1e-9);
					TestEqual(*FString::Printf(TEXT("%s: Packet.End"), *Prefix), Actual.Packet->End, Expected.PacketEnd, 1e-9);
					TestEqual(*FString::Printf(TEXT("%s: Packet.Fade"), *Prefix), Actual.Packet->Fade, Expected.PacketFade, 1e-9);
				}
				TestEqual(*FString::Printf(TEXT("%s: FlowPhase"), *Prefix), Actual.FlowPhase, Expected.FlowPhase, 1e-9);
				TestEqual(*FString::Printf(TEXT("%s: FlowAmount"), *Prefix), Actual.FlowAmount, Expected.FlowAmount, 1e-9);
			}
		}
	});

	It("hands the downward tongue over late", [this]()
	{
		constexpr int32 HandoffPiece = 6;
		const auto Tongue = [](const double Frame)
		{
			return SKKBExhaustShape::LifecycleRoll(Frame / 60.0).Pieces[HandoffPiece];
		};
		TestEqual(TEXT("frame 11: the packet has not detached"), Tongue(11.0).Packet->Start, 0.0, 1e-9);
		TestTrue(TEXT("frame 12: the packet has detached"), Tongue(12.0).Packet->Start > 0.0);
		TestTrue(TEXT("frame 12: the tongue is still visible"), Tongue(12.0).Packet->Fade > 0.25);
		TestEqual(TEXT("just before frame 13: the tongue is invisible"), Tongue(13.0 - 0.42).Packet->Fade, 0.0, 1e-9);
		TestTrue(TEXT("frame 13: the tongue has turned"),
			!FMath::IsNearlyEqual(Tongue(13.0).PhiCenter, Tongue(12.0).PhiCenter, 1e-9));
	});

	It("turns a tongue only while it is invisible", [this]()
	{
		constexpr int32 LastStep = 520;
		FSKKBExhaustRoll Previous = SKKBExhaustShape::LifecycleRoll(0.0);
		for (int32 Step = 1; Step <= LastStep; ++Step)
		{
			const double Frame = Step * 0.25;
			const FSKKBExhaustRoll Next = SKKBExhaustShape::LifecycleRoll(Frame / 60.0);
			for (int32 PieceIndex = 1; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				const FSKKBExhaustRolledPiece& Before = Previous.Pieces[PieceIndex];
				const FSKKBExhaustRolledPiece& After = Next.Pieces[PieceIndex];
				if (FMath::Abs(After.PhiCenter - Before.PhiCenter) > 1e-6)
				{
					TestTrue(*FString::Printf(TEXT("piece %d turns between frames %.2f and %.2f while visible (fade %.3f, %.3f)"),
						PieceIndex, Frame - 0.25, Frame, Before.Packet->Fade, After.Packet->Fade),
						Before.Packet->Fade < 0.05 && After.Packet->Fade < 0.05);
				}
			}
			Previous = Next;
		}
	});

	It("gives the same roll for the same time", [this]()
	{
		const auto Flatten = [](const FSKKBExhaustRolledPiece& Piece)
		{
			return TArray<double>{ Piece.PhiCenter, Piece.HalfArc, Piece.LenJitter, Piece.FlareJitter, Piece.ThickMult,
				Piece.ArchDepth, Piece.LeanX, Piece.LeanY, Piece.SpikeA.X, Piece.SpikeA.Y, Piece.SpikeA.Z, Piece.SpikeB.X,
				Piece.SpikeB.Y, Piece.SpikeB.Z, Piece.Seed, Piece.FlowPhase, Piece.FlowAmount,
				Piece.Packet.IsSet() ? 1.0 : 0.0, Piece.Packet.IsSet() ? Piece.Packet->Start : 0.0,
				Piece.Packet.IsSet() ? Piece.Packet->End : 0.0, Piece.Packet.IsSet() ? Piece.Packet->Fade : 0.0 };
		};
		constexpr double Time = 37.0 / 60.0;
		const FSKKBExhaustRoll First = SKKBExhaustShape::LifecycleRoll(Time);
		for (const double OtherTime : { 0.3, 1.7, 0.0 })
		{
			SKKBExhaustShape::LifecycleRoll(OtherTime);
		}
		const FSKKBExhaustRoll Second = SKKBExhaustShape::LifecycleRoll(Time);
		for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
		{
			const TArray<double> FirstValues = Flatten(First.Pieces[PieceIndex]);
			const TArray<double> SecondValues = Flatten(Second.Pieces[PieceIndex]);
			for (int32 ValueIndex = 0; ValueIndex < FirstValues.Num(); ++ValueIndex)
			{
				TestEqual(*FString::Printf(TEXT("piece %d value %d"), PieceIndex, ValueIndex),
					FirstValues[ValueIndex], SecondValues[ValueIndex], 0.0);
			}
		}
	});

	It("scales the pieces like the prototype", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		for (int32 RowIndex = 0; RowIndex < static_cast<int32>(UE_ARRAY_COUNT(SKKBExhaustGolden::ScaleRows)); ++RowIndex)
		{
			const SKKBExhaustGolden::FScaleRow& Row = SKKBExhaustGolden::ScaleRows[RowIndex];
			const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(Row.Step);
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, static_cast<float>(Row.Throttle),
				static_cast<float>(Row.Burner), *Tuning);
			const FString Prefix = FString::Printf(TEXT("row %d (step %u, throttle %.3f, burner %.3f)"),
				RowIndex, Row.Step, Row.Throttle, Row.Burner);
			CheckFrame(Prefix, Frame, Row);
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				CheckPiece(FString::Printf(TEXT("%s piece %d"), *Prefix, PieceIndex), Frame.Pieces[PieceIndex],
					Row.Pieces[PieceIndex]);
			}
		}
	});

	It("scales the moving pieces like the prototype", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		for (const SKKBExhaustGolden::FMotionScaleRow& Row : SKKBExhaustGolden::MotionScaleRows)
		{
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(SKKBExhaustShape::LifecycleRoll(Row.TimeS),
				static_cast<float>(Row.Throttle), static_cast<float>(Row.Burner), *Tuning);
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				const FSKKBExhaustPiece& Actual = Frame.Pieces[PieceIndex];
				const SKKBExhaustGolden::FMotionPieceUniforms& Expected = Row.Pieces[PieceIndex];
				const FString Prefix = FString::Printf(TEXT("t %.4f s (throttle %.3f, burner %.3f) piece %d"),
					Row.TimeS, Row.Throttle, Row.Burner, PieceIndex);
				CheckPiece(Prefix, Actual, Expected.Uniforms);
				if (!Expected.Uniforms.bVisible || !Actual.bVisible)
				{
					continue;
				}
				TestEqual(*FString::Printf(TEXT("%s: has a packet"), *Prefix), Actual.Packet.IsSet() ? 1 : 0,
					Expected.bHasPacket ? 1 : 0);
				if (Actual.Packet.IsSet() && Expected.bHasPacket)
				{
					TestEqual(*FString::Printf(TEXT("%s: Packet.Start"), *Prefix), Actual.Packet->Start, Expected.PacketStart, 1e-5);
					TestEqual(*FString::Printf(TEXT("%s: Packet.End"), *Prefix), Actual.Packet->End, Expected.PacketEnd, 1e-5);
					TestEqual(*FString::Printf(TEXT("%s: Packet.Fade"), *Prefix), Actual.Packet->Fade, Expected.PacketFade, 1e-5);
				}
				TestEqual(*FString::Printf(TEXT("%s: FlowPhase"), *Prefix), static_cast<double>(Actual.FlowPhase),
					Expected.FlowPhase, 1e-5);
				TestEqual(*FString::Printf(TEXT("%s: FlowAmount"), *Prefix), static_cast<double>(Actual.FlowAmount),
					Expected.FlowAmount, 1e-5);
			}
		}
	});

	It("bounds the sparkle size", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const float MaxSize = SKKBExhaustShape::MaxSparkleSizeP(*Tuning);
		TestTrue(TEXT("the bound is positive"), MaxSize > 0.f);

		const float Levels[2][2] = { { 1.f, 1.f }, { 0.f, 1.f } };
		double Largest = 0.0;
		int32 VisibleCount = 0;
		for (uint32 Step = 0; Step < 300; ++Step)
		{
			const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(Step);
			for (const float (&Level)[2] : Levels)
			{
				const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, Level[0], Level[1], *Tuning);
				for (int32 SparkleIndex = 0; SparkleIndex < SKKBExhaustShape::SparkleCount; ++SparkleIndex)
				{
					if (!Frame.bSparkleVisible[SparkleIndex])
					{
						continue;
					}
					++VisibleCount;
					const double Size = Frame.SparkleSizeP[SparkleIndex];
					TestTrue(*FString::Printf(TEXT("step %u sparkle %d size %.6f <= the bound %.6f"),
						Step, SparkleIndex, Size, MaxSize), Size <= MaxSize);
					Largest = FMath::Max(Largest, Size);
				}
			}
		}
		TestTrue(TEXT("some sparkles are visible"), VisibleCount > 0);
		TestTrue(*FString::Printf(TEXT("the largest drawn size %.6f is within 10%% of the bound %.6f"),
			Largest, MaxSize), Largest >= 0.9 * MaxSize);
	});

	It("grows from 7 to 10 to 13 pieces", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const auto CountVisiblePieces = [](const FSKKBExhaustFrame& Frame)
		{
			int32 Count = 0;
			for (const FSKKBExhaustPiece& Piece : Frame.Pieces)
			{
				Count += Piece.bVisible ? 1 : 0;
			}
			return Count;
		};

		const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(0);
		const FSKKBExhaustFrame Dark = SKKBExhaustShape::Scale(Rolled, 0.f, 0.f, *Tuning);
		TestEqual(TEXT("visible pieces at rest"), CountVisiblePieces(Dark), 0);
		TestFalse(TEXT("the root glow is hidden at rest"), Dark.bRootGlowVisible);

		const FSKKBExhaustFrame Half = SKKBExhaustShape::Scale(Rolled, 0.5f, 0.f, *Tuning);
		TestEqual(TEXT("visible pieces at half throttle"), CountVisiblePieces(Half), 7);

		const FSKKBExhaustFrame Full = SKKBExhaustShape::Scale(Rolled, 1.f, 0.f, *Tuning);
		TestEqual(TEXT("visible pieces at full throttle"), CountVisiblePieces(Full), 10);

		const FSKKBExhaustFrame Burner = SKKBExhaustShape::Scale(Rolled, 1.f, 1.f, *Tuning);
		TestEqual(TEXT("visible pieces at afterburner"), CountVisiblePieces(Burner), 13);
	});

	It("narrows the outer pieces' flare in normal flight", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		Tuning->ExhaustNormalFlareMult = 0.75f;

		const FSKKBExhaustRoll Rolled = SKKBExhaustShape::LifecycleRoll(0.123);
		const FSKKBExhaustFrame Scaled = SKKBExhaustShape::Scale(Rolled, 1.f, 0.f, *Tuning);

		const auto CheckFactor = [this, &Scaled, Tuning](const TCHAR* Label, const float Burner, const float WarpMix,
			const float ExpectedFactor)
		{
			FSKKBExhaustFrame Focused = Scaled;
			SKKBExhaustShape::FocusFlare(Focused, Burner, WarpMix, *Tuning);
			int32 OuterWithFlare = 0;
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				const float Before = Scaled.Pieces[PieceIndex].FlareSlope;
				const float After = Focused.Pieces[PieceIndex].FlareSlope;
				const float Factor = Scaled.Pieces[PieceIndex].IsCentral > 0.5f ? 1.f : ExpectedFactor;
				TestEqual(*FString::Printf(TEXT("%s: piece %d's flare slope"), Label, PieceIndex), After, Before * Factor, 1e-6f);
				OuterWithFlare += (Scaled.Pieces[PieceIndex].IsCentral < 0.5f && Before > 0.f) ? 1 : 0;
			}
			TestTrue(*FString::Printf(TEXT("%s: the frame has outer pieces with a flare"), Label), OuterWithFlare > 0);
		};

		CheckFactor(TEXT("burner 0, warp 0"), 0.f, 0.f, 0.75f);
		CheckFactor(TEXT("burner 0.5, warp 0"), 0.5f, 0.f, 0.875f);
		CheckFactor(TEXT("burner 0, warp 0.5"), 0.f, 0.5f, 0.875f);
		CheckFactor(TEXT("burner 1, warp 0"), 1.f, 0.f, 1.f);
		CheckFactor(TEXT("burner 0, warp 1"), 0.f, 1.f, 1.f);
	});

	It("builds the prototype's vertices", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}

		// The export's four vertex requests (proto:scripts/export-ue-golden.mjs VERTEX_REQUESTS): each exports the
		// (8 IU x 12 IA) probe grid for every visible piece, in piece order. The request layout is 7 pieces for the
		// half states and 13 for the burner states: 672, 672, 1248 and 1248 rows.
		struct FRequest
		{
			uint32 Step;
			float Throttle;
			float Burner;
			int32 FirstRow;
			int32 RowCount;
		};
		const FRequest Requests[4] = {
			{ 0, 0.25f, 0.0f, 0, 672 },
			{ 0, 0.5f, 0.0f, 672, 672 },
			{ 0, 1.0f, 1.0f, 1344, 1248 },
			{ 123, 1.0f, 1.0f, 2592, 1248 },
		};
		const int32 SampleCount = static_cast<int32>(UE_ARRAY_COUNT(SKKBExhaustGolden::VertexSamples));
		TestEqual(TEXT("the golden vertex sample count"), SampleCount, 3840);
		TestEqual(TEXT("the requests cover every sample"), Requests[3].FirstRow + Requests[3].RowCount, SampleCount);

		// The normal-dot diagnostics: the per-state statistics and the ten worst samples.
		struct FNormalSample
		{
			int32 State;
			int32 Piece;
			int32 IU;
			int32 IA;
			double Dot;
		};
		TArray<FNormalSample> NormalSamples;
		NormalSamples.Reserve(SampleCount);

		for (int32 RequestIndex = 0; RequestIndex < 4; ++RequestIndex)
		{
			const FRequest& Request = Requests[RequestIndex];
			const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(Request.Step);
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, Request.Throttle, Request.Burner, *Tuning);
			TArray<FSKKBExhaustMeshData> Meshes;
			BuildVisiblePieces(Frame, 1.0f, Meshes);
			for (int32 Row = Request.FirstRow; Row < Request.FirstRow + Request.RowCount; ++Row)
			{
				const SKKBExhaustGolden::FVertexSample& Sample = SKKBExhaustGolden::VertexSamples[Row];
				const FString Prefix = FString::Printf(TEXT("request %d sample %d (piece %d, IU %d, IA %d)"),
					RequestIndex, Row, Sample.Piece, Sample.IU, Sample.IA);
				TestTrue(*FString::Printf(TEXT("%s: the piece is visible"), *Prefix), Frame.Pieces[Sample.Piece].bVisible);

				const FSKKBExhaustMeshData& Mesh = Meshes[Sample.Piece];
				const int32 VertexIndex = Sample.IU * (SKKBExhaustShape::SegAlpha + 1) + Sample.IA;
				if (!Mesh.Positions.IsValidIndex(VertexIndex))
				{
					TestTrue(*FString::Printf(TEXT("%s: the vertex is built"), *Prefix), false);
					continue;
				}
				TestEqual(*FString::Printf(TEXT("%s: position"), *Prefix), Mesh.Positions[VertexIndex],
					SKKBExhaustShapeSpecValues::ToUe(Sample.Position), 1e-3);
				const double NormalDot = FVector::DotProduct(Mesh.Normals[VertexIndex],
					SKKBExhaustShapeSpecValues::ToUe(Sample.Normal));
				NormalSamples.Add({ RequestIndex, Sample.Piece, Sample.IU, Sample.IA, NormalDot });
				TestTrue(*FString::Printf(TEXT("%s: normal dot %.9f >= 0.999"), *Prefix, NormalDot), NormalDot >= 0.999);
				TestEqual(*FString::Printf(TEXT("%s: UV0.x"), *Prefix), Mesh.UV0[VertexIndex].X, Sample.U, 1e-3);
				TestEqual(*FString::Printf(TEXT("%s: UV0.y"), *Prefix), Mesh.UV0[VertexIndex].Y, Sample.S, 1e-3);
				TestEqual(*FString::Printf(TEXT("%s: UV1.x"), *Prefix), Mesh.UV1[VertexIndex].X, Sample.Alpha, 1e-3);
				TestEqual(*FString::Printf(TEXT("%s: UV1.y"), *Prefix), Mesh.UV1[VertexIndex].Y, Sample.Thickness, 1e-3);
				TestEqual(*FString::Printf(TEXT("%s: UV2.x"), *Prefix), Mesh.UV2[VertexIndex].X, Sample.Spike, 1e-3);
			}
		}

		// The measured normal statistics: per state the minimum, 1st percentile and median (a sorted sample at
		// floor(0.01 * (N - 1)) and N / 2), then the ten worst samples with their grid coordinates.
		for (int32 State = 0; State < 4; ++State)
		{
			TArray<double> Dots;
			for (const FNormalSample& NormalSample : NormalSamples)
			{
				if (NormalSample.State == State)
				{
					Dots.Add(NormalSample.Dot);
				}
			}
			Dots.Sort();
			const int32 Count = Dots.Num();
			const int32 P1Index = FMath::Clamp(static_cast<int32>(FMath::FloorToDouble(0.01 * (Count - 1))), 0, Count - 1);
			const double P1 = Dots[P1Index];
			int32 Below099 = 0;
			for (const double Dot : Dots)
			{
				Below099 += Dot < 0.99 ? 1 : 0;
			}
			AddInfo(FString::Printf(TEXT("Normal stats, state %d: N=%d min=%.6f p1=%.6f median=%.6f below 0.99: %d (%.3f%%)"),
				State, Count, Dots[0], P1, Dots[Count / 2], Below099, 100.0 * Below099 / Count));
		}
		TArray<FNormalSample> WorstSamples = NormalSamples;
		WorstSamples.Sort([](const FNormalSample& A, const FNormalSample& B) { return A.Dot < B.Dot; });
		for (int32 Rank = 0; Rank < FMath::Min(10, WorstSamples.Num()); ++Rank)
		{
			const FNormalSample& Worst = WorstSamples[Rank];
			AddInfo(FString::Printf(TEXT("Worst normal %d: state %d piece %d IU %d IA %d dot %.6f"),
				Rank + 1, Worst.State, Worst.Piece, Worst.IU, Worst.IA, Worst.Dot));
		}
	});

	It("builds the same surface as the direct evaluation", [this]()
	{
		// BuildPiece's hoisted path must reproduce the direct EvalSurface path (the line-by-line reference) for every
		// vertex of the golden's four states.
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}

		struct FState
		{
			uint32 Step;
			float Throttle;
			float Burner;
			const TCHAR* Label;
			bool bMoving = false;
		};
		const FState States[6] = {
			{ 0, 0.5f, 0.0f, TEXT("half") },
			{ 0, 1.0f, 0.0f, TEXT("full") },
			{ 0, 1.0f, 1.0f, TEXT("burner") },
			{ 123, 1.0f, 1.0f, TEXT("step 123 burner") },
			{ 0, 1.0f, 0.0f, TEXT("moving"), true },
			{ 0, 1.0f, 1.0f, TEXT("moving burner"), true },
		};
		// Frame 12: the downward tongue has started to detach, so a packet with a non-zero start is covered.
		constexpr double MovingTimeS = 12.0 / 60.0;

		double WorstPosition = 0.0;
		double WorstNormalDot = 1.0;
		double WorstUV = 0.0;
		for (const FState& State : States)
		{
			const FSKKBExhaustRoll Rolled = State.bMoving
				? SKKBExhaustShape::LifecycleRoll(MovingTimeS) : SKKBExhaustShape::Roll(State.Step);
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, State.Throttle, State.Burner, *Tuning);
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				const FSKKBExhaustPiece& Piece = Frame.Pieces[PieceIndex];
				if (!Piece.bVisible)
				{
					continue;
				}
				FSKKBExhaustMeshData Hoisted;
				SKKBExhaustShape::BuildPiece(Piece, 1.0f, Hoisted);
				for (int32 IU = 0; IU <= SKKBExhaustShape::SegU; ++IU)
				{
					const double U = static_cast<double>(IU) / SKKBExhaustShape::SegU;
					for (int32 IA = 0; IA <= SKKBExhaustShape::SegAlpha; ++IA)
					{
						const double Alpha = (static_cast<double>(IA) / SKKBExhaustShape::SegAlpha) * 6.2831853;
						const FString Prefix = FString::Printf(TEXT("%s piece %d IU %d IA %d"),
							State.Label, PieceIndex, IU, IA);
						const int32 VertexIndex = IU * (SKKBExhaustShape::SegAlpha + 1) + IA;

						double Thickness = 0.0;
						double Spike = 0.0;
						double Displacement = 0.0;
						const FVector3d P0 = SKKBExhaustShape::EvalSurface(Piece, U, Alpha, Thickness, Spike, Displacement);

						// The reference normal: the direct path's five evaluations with the same clamps and fallback.
						double DummyThickness = 0.0;
						double DummySpike = 0.0;
						double DummyDisplacement = 0.0;
						const FVector3d PU1 = SKKBExhaustShape::EvalSurface(Piece, FMath::Min(1.0, U + 0.012), Alpha,
							DummyThickness, DummySpike, DummyDisplacement);
						const FVector3d PU0 = SKKBExhaustShape::EvalSurface(Piece, FMath::Max(0.0, U - 0.012), Alpha,
							DummyThickness, DummySpike, DummyDisplacement);
						const FVector3d PA1 = SKKBExhaustShape::EvalSurface(Piece, U, Alpha + 0.025,
							DummyThickness, DummySpike, DummyDisplacement);
						const FVector3d PA0 = SKKBExhaustShape::EvalSurface(Piece, U, Alpha - 0.025,
							DummyThickness, DummySpike, DummyDisplacement);
						const FVector3d NRaw = FVector3d::CrossProduct(PA1 - PA0, PU1 - PU0);
						const double NLen = NRaw.Size();
						const FVector3d ReferenceNormal = NLen > 1e-5
							? NRaw / NLen
							: FVector3d(P0.X, P0.Y, -0.25).GetSafeNormal();

						// The hoisted mesh is built at UnitsToCm 1, so its positions are the direct positions in P.
						const FVector ExpectedPosition = SKKBExhaustShape::ToUe(
							FVector3d(P0.X, P0.Y, P0.Z + Piece.AnchorDz), 1.0);
						const FVector PositionActual = Hoisted.Positions[VertexIndex];
						const double PositionDiff = FMath::Max3(FMath::Abs(PositionActual.X - ExpectedPosition.X),
							FMath::Abs(PositionActual.Y - ExpectedPosition.Y),
							FMath::Abs(PositionActual.Z - ExpectedPosition.Z));
						WorstPosition = FMath::Max(WorstPosition, PositionDiff);
						TestTrue(*FString::Printf(TEXT("%s: position diff %.3e <= 1e-9"), *Prefix, PositionDiff),
							PositionDiff <= 1e-9);

						const double NormalDot = FVector::DotProduct(Hoisted.Normals[VertexIndex],
							SKKBExhaustShape::ToUe(ReferenceNormal, 1.0));
						WorstNormalDot = FMath::Min(WorstNormalDot, NormalDot);
						TestTrue(*FString::Printf(TEXT("%s: normal dot %.15f >= 1 - 1e-12"), *Prefix, NormalDot),
							NormalDot >= 1.0 - 1e-12);

						const double UVDiff = FMath::Max3(
							FMath::Max(FMath::Abs(Hoisted.UV0[VertexIndex].X - U),
								FMath::Abs(Hoisted.UV0[VertexIndex].Y - FMath::Cos(Alpha))),
							FMath::Max(FMath::Abs(Hoisted.UV1[VertexIndex].X - Alpha),
								FMath::Abs(Hoisted.UV1[VertexIndex].Y - Thickness)),
							FMath::Abs(Hoisted.UV2[VertexIndex].X - Spike));
						WorstUV = FMath::Max(WorstUV, UVDiff);
						TestTrue(*FString::Printf(TEXT("%s: UV and varying diff %.3e <= 1e-12"), *Prefix, UVDiff),
							UVDiff <= 1e-12);
					}
				}
			}
		}
		AddInfo(FString::Printf(
			TEXT("Hoisted-path equivalence: worst position diff %.3e P, worst normal dot %.15f, worst UV/varying diff %.3e"),
			WorstPosition, WorstNormalDot, WorstUV));
	});

	It("builds the moving pieces like the prototype", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}

		constexpr int32 ScaleRowCount = UE_ARRAY_COUNT(SKKBExhaustGolden::MotionScaleRows);
		TArray<FSKKBExhaustFrame> Frames;
		TArray<TArray<FSKKBExhaustMeshData>> Meshes;
		Frames.SetNum(ScaleRowCount);
		Meshes.SetNum(ScaleRowCount);
		for (int32 RowIndex = 0; RowIndex < ScaleRowCount; ++RowIndex)
		{
			const SKKBExhaustGolden::FMotionScaleRow& Row = SKKBExhaustGolden::MotionScaleRows[RowIndex];
			Frames[RowIndex] = SKKBExhaustShape::Scale(SKKBExhaustShape::LifecycleRoll(Row.TimeS),
				static_cast<float>(Row.Throttle), static_cast<float>(Row.Burner), *Tuning);
			BuildVisiblePieces(Frames[RowIndex], 1.0f, Meshes[RowIndex]);
		}

		for (const SKKBExhaustGolden::FMotionVertexSample& Sample : SKKBExhaustGolden::MotionVertexRows)
		{
			const FString Prefix = FString::Printf(TEXT("sample %d (piece %d, IU %d, IA %d)"),
				Sample.Sample, Sample.Piece, Sample.IU, Sample.IA);
			if (!Frames.IsValidIndex(Sample.Sample) || !Frames[Sample.Sample].Pieces[Sample.Piece].bVisible)
			{
				TestTrue(*FString::Printf(TEXT("%s: the piece is visible"), *Prefix), false);
				continue;
			}

			const FSKKBExhaustMeshData& Mesh = Meshes[Sample.Sample][Sample.Piece];
			const int32 VertexIndex = Sample.IU * (SKKBExhaustShape::SegAlpha + 1) + Sample.IA;
			if (!Mesh.Positions.IsValidIndex(VertexIndex))
			{
				TestTrue(*FString::Printf(TEXT("%s: the vertex is built"), *Prefix), false);
				continue;
			}
			TestEqual(*FString::Printf(TEXT("%s: position"), *Prefix), Mesh.Positions[VertexIndex],
				SKKBExhaustShapeSpecValues::ToUe(Sample.Position), 1e-3);
			const double NormalDot = FVector::DotProduct(Mesh.Normals[VertexIndex],
				SKKBExhaustShapeSpecValues::ToUe(Sample.Normal));
			TestTrue(*FString::Printf(TEXT("%s: normal dot %.9f >= 0.999"), *Prefix, NormalDot), NormalDot >= 0.999);
			TestEqual(*FString::Printf(TEXT("%s: UV0.x"), *Prefix), Mesh.UV0[VertexIndex].X, Sample.U, 1e-3);
			TestEqual(*FString::Printf(TEXT("%s: UV0.y"), *Prefix), Mesh.UV0[VertexIndex].Y, Sample.S, 1e-3);
			TestEqual(*FString::Printf(TEXT("%s: UV1.x"), *Prefix), Mesh.UV1[VertexIndex].X, Sample.Alpha, 1e-3);
			TestEqual(*FString::Printf(TEXT("%s: UV1.y"), *Prefix), Mesh.UV1[VertexIndex].Y, Sample.Thickness, 1e-3);
			TestEqual(*FString::Printf(TEXT("%s: UV2.x"), *Prefix), Mesh.UV2[VertexIndex].X, Sample.Spike, 1e-3);
			TestEqual(*FString::Printf(TEXT("%s: UV2.y"), *Prefix), Mesh.UV2[VertexIndex].Y, Sample.Displacement, 1e-3);
		}
	});

	It("leaves a piece with no motion data unchanged", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(SKKBExhaustShape::Roll(0), 1.f, 0.f, *Tuning);
		const double Points[3][2] = { { 0.25, 0.7 }, { 0.6, 2.4 }, { 1.0, 5.1 } };
		for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
		{
			const FSKKBExhaustPiece& Piece = Frame.Pieces[PieceIndex];
			if (!Piece.bVisible)
			{
				continue;
			}
			TestFalse(*FString::Printf(TEXT("piece %d: no packet"), PieceIndex), Piece.Packet.IsSet());
			for (const double (&Point)[2] : Points)
			{
				double Thickness = 0.0;
				double Spike = 0.0;
				double Displacement = 1.0;
				SKKBExhaustShape::EvalSurface(Piece, Point[0], Point[1], Thickness, Spike, Displacement);
				TestEqual(*FString::Printf(TEXT("piece %d (u %.2f, alpha %.2f): displacement"), PieceIndex, Point[0], Point[1]),
					Displacement, 0.0, 0.0);
			}
		}
	});

	It("bakes the root glow like the prototype", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const float Levels[2][2] = { { 1.f, 1.f }, { 0.5f, 0.f } };
		for (int32 SetIndex = 0; SetIndex < 2; ++SetIndex)
		{
			const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(0);
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, Levels[SetIndex][0], Levels[SetIndex][1], *Tuning);
			TestTrue(*FString::Printf(TEXT("set %d: the root glow is visible"), SetIndex), Frame.bRootGlowVisible);
			FSKKBExhaustMeshData Mesh;
			SKKBExhaustShape::BuildRootGlow(Frame, 1.0f, Mesh);
			for (int32 LocalIndex = 0; LocalIndex < 12; ++LocalIndex)
			{
				const SKKBExhaustGolden::FRootGlowSample& Sample = SKKBExhaustGolden::RootGlowSamples[SetIndex * 12 + LocalIndex];
				const FString Prefix = FString::Printf(TEXT("set %d vertex %d"), SetIndex, Sample.Vertex);
				if (!Mesh.Positions.IsValidIndex(Sample.Vertex))
				{
					TestTrue(*FString::Printf(TEXT("%s: the vertex is built"), *Prefix), false);
					continue;
				}
				TestEqual(*FString::Printf(TEXT("%s: position"), *Prefix), Mesh.Positions[Sample.Vertex],
					SKKBExhaustShapeSpecValues::ToUe(Sample.Position), 1e-3);
				const double NormalDot = FVector::DotProduct(Mesh.Normals[Sample.Vertex],
					SKKBExhaustShapeSpecValues::ToUe(Sample.Normal));
				TestTrue(*FString::Printf(TEXT("%s: normal dot %.9f >= 0.999"), *Prefix, NormalDot), NormalDot >= 0.999);
				TestEqual(*FString::Printf(TEXT("%s: UV0.x"), *Prefix), Mesh.UV0[Sample.Vertex].X, Sample.LocalZ, 1e-6);
			}
		}
	});

	It("builds finite meshes", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const float UnitsToCm = SKKBExhaustNozzle::UnitsToCm(SKKBExhaustNozzle::MeasuredAtModelRadiusM);
		const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(0);
		const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, 1.f, 1.f, *Tuning);

		const TArray<int32>& Triangles = SKKBExhaustShape::GetPieceTriangles();
		TestEqual(TEXT("indices per piece"), Triangles.Num(), 3696);
		int32 VisibleCount = 0;
		for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
		{
			if (!Frame.Pieces[PieceIndex].bVisible)
			{
				continue;
			}
			++VisibleCount;
			FSKKBExhaustMeshData Mesh;
			SKKBExhaustShape::BuildPiece(Frame.Pieces[PieceIndex], UnitsToCm, Mesh);
			const FString Prefix = FString::Printf(TEXT("piece %d"), PieceIndex);
			TestEqual(*FString::Printf(TEXT("%s: vertices"), *Prefix), Mesh.Positions.Num(), 675);
			TestEqual(*FString::Printf(TEXT("%s: normals"), *Prefix), Mesh.Normals.Num(), 675);
			TestEqual(*FString::Printf(TEXT("%s: UV0"), *Prefix), Mesh.UV0.Num(), 675);
			TestEqual(*FString::Printf(TEXT("%s: UV1"), *Prefix), Mesh.UV1.Num(), 675);
			TestEqual(*FString::Printf(TEXT("%s: UV2"), *Prefix), Mesh.UV2.Num(), 675);
			TestTrue(*FString::Printf(TEXT("%s: every value is finite"), *Prefix), SKKBExhaustShapeSpecValues::IsFinite(Mesh));
			bool bIndicesInRange = true;
			bool bOpenGrid = true;
			const int32 Stride = SKKBExhaustShape::SegAlpha + 1;
			for (const int32 Index : Triangles)
			{
				bIndicesInRange = bIndicesInRange && Mesh.Positions.IsValidIndex(Index);
			}
			for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
			{
				// The grid's triangles never span more than one row or column: no cap closes the inlet, and the
				// arc's seam is not stitched (the pieces are open at the inlet, hidden inside the nozzle).
				const int32 RowA = Triangles[Index] / Stride;
				const int32 RowB = Triangles[Index + 1] / Stride;
				const int32 RowC = Triangles[Index + 2] / Stride;
				const int32 ColumnA = Triangles[Index] % Stride;
				const int32 ColumnB = Triangles[Index + 1] % Stride;
				const int32 ColumnC = Triangles[Index + 2] % Stride;
				bOpenGrid = bOpenGrid
					&& FMath::Abs(RowB - RowA) <= 1 && FMath::Abs(RowC - RowA) <= 1
					&& FMath::Abs(ColumnB - ColumnA) <= 1 && FMath::Abs(ColumnC - ColumnA) <= 1;
			}
			TestTrue(*FString::Printf(TEXT("%s: every index is in range"), *Prefix), bIndicesInRange);
			TestTrue(*FString::Printf(TEXT("%s: the mesh is an open grid"), *Prefix), bOpenGrid);
		}
		TestEqual(TEXT("visible pieces at afterburner"), VisibleCount, 13);

		FSKKBExhaustMeshData RootGlow;
		SKKBExhaustShape::BuildRootGlow(Frame, UnitsToCm, RootGlow);
		TestEqual(TEXT("root glow vertices"), RootGlow.Positions.Num(), 425);
		TestEqual(TEXT("root glow normals"), RootGlow.Normals.Num(), 425);
		TestEqual(TEXT("root glow UV0"), RootGlow.UV0.Num(), 425);
		TestEqual(TEXT("root glow UV1"), RootGlow.UV1.Num(), 425);
		TestEqual(TEXT("root glow UV2"), RootGlow.UV2.Num(), 425);
		TestTrue(TEXT("root glow values are finite"), SKKBExhaustShapeSpecValues::IsFinite(RootGlow));
		bool bRootIndicesInRange = true;
		for (const int32 Index : SKKBExhaustShape::GetRootGlowTriangles())
		{
			bRootIndicesInRange = bRootIndicesInRange && RootGlow.Positions.IsValidIndex(Index);
		}
		TestTrue(TEXT("root glow indices are in range"), bRootIndicesInRange);

		// A hidden frame leaves the glow's Width and Depth at zero, where the inverse transpose is undefined: the
		// normals fall back to the unit sphere's own, and the mesh must still be finite (the component may build it).
		const FSKKBExhaustFrame HiddenFrame = SKKBExhaustShape::Scale(Rolled, 0.f, 0.f, *Tuning);
		TestFalse(TEXT("root glow is hidden at zero throttle"), HiddenFrame.bRootGlowVisible);
		FSKKBExhaustMeshData HiddenGlow;
		SKKBExhaustShape::BuildRootGlow(HiddenFrame, UnitsToCm, HiddenGlow);
		TestEqual(TEXT("hidden root glow vertices"), HiddenGlow.Positions.Num(), 425);
		TestEqual(TEXT("hidden root glow normals"), HiddenGlow.Normals.Num(), 425);
		TestEqual(TEXT("hidden root glow UV0"), HiddenGlow.UV0.Num(), 425);
		TestEqual(TEXT("hidden root glow UV1"), HiddenGlow.UV1.Num(), 425);
		TestEqual(TEXT("hidden root glow UV2"), HiddenGlow.UV2.Num(), 425);
		TestTrue(TEXT("hidden root glow values are finite"), SKKBExhaustShapeSpecValues::IsFinite(HiddenGlow));
	});

	It("faces every triangle outward", [this]()
	{
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const float UnitsToCm = SKKBExhaustNozzle::UnitsToCm(SKKBExhaustNozzle::MeasuredAtModelRadiusM);
		const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(0);
		const TArray<int32>& Triangles = SKKBExhaustShape::GetPieceTriangles();

		struct FState
		{
			float Throttle;
			float Burner;
			const TCHAR* Label;
		};
		const FState States[3] = {
			{ 0.5f, 0.0f, TEXT("half") },
			{ 1.0f, 0.0f, TEXT("full") },
			{ 1.0f, 1.0f, TEXT("burner") },
		};
		double WorstPiecePercent = -1.0;
		FString WorstPieceLabel;
		for (const FState& State : States)
		{
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, State.Throttle, State.Burner, *Tuning);
			SKKBExhaustShapeSpecValues::FMeshFaceCounts Counts;
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				if (!Frame.Pieces[PieceIndex].bVisible)
				{
					continue;
				}
				FSKKBExhaustMeshData Mesh;
				SKKBExhaustShape::BuildPiece(Frame.Pieces[PieceIndex], UnitsToCm, Mesh);
				SKKBExhaustShapeSpecValues::FMeshFaceCounts PieceCounts;
				AddMeshFaces(Mesh, Triangles, PieceCounts);
				Counts.Considered += PieceCounts.Considered;
				Counts.Outward += PieceCounts.Outward;
				if (PieceCounts.Considered > 0)
				{
					const double PiecePercent = 100.0 * PieceCounts.Outward / PieceCounts.Considered;
					if (WorstPiecePercent < 0.0 || PiecePercent < WorstPiecePercent)
					{
						WorstPiecePercent = PiecePercent;
						WorstPieceLabel = FString::Printf(TEXT("%s frame, piece %d"), State.Label, PieceIndex);
					}
				}
			}
			// The per-frame 99% rule: single pieces may dip below it (the thin near-tangent triangles), the frame's
			// aggregate may not.
			TestMeshFaces(State.Label, Counts);
			if (State.Burner > 0.5f)
			{
				FSKKBExhaustMeshData RootGlow;
				SKKBExhaustShape::BuildRootGlow(Frame, UnitsToCm, RootGlow);
				SKKBExhaustShapeSpecValues::FMeshFaceCounts RootCounts;
				AddMeshFaces(RootGlow, SKKBExhaustShape::GetRootGlowTriangles(), RootCounts);
				AddInfo(FString::Printf(TEXT("root glow: %d of %d triangles above the area floor face outward"),
					RootCounts.Outward, RootCounts.Considered));
				TestEqual(TEXT("root glow triangles above the area floor"), RootCounts.Considered, 720);
				TestEqual(TEXT("root glow triangles facing outward"), RootCounts.Outward, 720);
			}
		}
		AddInfo(FString::Printf(TEXT("worst single piece: %s, %.2f%% of its triangles face outward"),
			*WorstPieceLabel, WorstPiecePercent));
	});

	It("uses the engine's face rule", [this]()
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FProcMeshTangent> Tangents;
		UKismetProceduralMeshLibrary::GenerateBoxMesh(FVector(50.0, 60.0, 70.0), Vertices, Triangles, Normals, UVs, Tangents);
		TestEqual(TEXT("box vertices"), Vertices.Num(), 24);
		TestEqual(TEXT("box indices"), Triangles.Num(), 36);
		int32 Outward = 0;
		for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
		{
			const FVector A = Vertices[Triangles[Index]];
			const FVector B = Vertices[Triangles[Index + 1]];
			const FVector C = Vertices[Triangles[Index + 2]];
			const FVector NormalSum = Normals[Triangles[Index]] + Normals[Triangles[Index + 1]] + Normals[Triangles[Index + 2]];
			if (FVector::DotProduct(FVector::CrossProduct(C - A, B - A), NormalSum) > 0.0)
			{
				++Outward;
			}
		}
		TestEqual(TEXT("every box triangle faces the way its own normals do (the UE face rule)"),
			Outward, Triangles.Num() / 3);
	});

	It("maps prototype axes to UE", [this]()
	{
		const FVector Mapped = SKKBExhaustShape::ToUe(FVector3d(1.0, 2.0, 3.0), 10.0);
		TestEqual(TEXT("ToUe((1, 2, 3), 10)"), Mapped, FVector(30.0, -10.0, 20.0), 1e-9);
	});

	It("measures the burner frame's build cost", [this]()
	{
		// The shape's build cost screen. Logged, never asserted: the cost check reads the median against the 3.0 ms
		// budget.
		USKKBShipTuning* Tuning = MakeSKKBExhaustProtoTuning();
		if (!TestNotNull(TEXT("a transient prototype tuning"), Tuning))
		{
			return;
		}
		const float UnitsToCm = SKKBExhaustNozzle::UnitsToCm(SKKBExhaustNozzle::MeasuredAtModelRadiusM);
		const FSKKBExhaustRoll Rolled = SKKBExhaustShape::Roll(0);
		const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(Rolled, 1.f, 1.f, *Tuning);

		constexpr int32 RunCount = 30;
		TArray<double> Milliseconds;
		Milliseconds.Reserve(RunCount);
		FSKKBExhaustMeshData Mesh;
		for (int32 Run = 0; Run < RunCount; ++Run)
		{
			const double Start = FPlatformTime::Seconds();
			for (int32 PieceIndex = 0; PieceIndex < SKKBExhaustShape::PieceCount; ++PieceIndex)
			{
				SKKBExhaustShape::BuildPiece(Frame.Pieces[PieceIndex], UnitsToCm, Mesh);
			}
			SKKBExhaustShape::BuildRootGlow(Frame, UnitsToCm, Mesh);
			Milliseconds.Add((FPlatformTime::Seconds() - Start) * 1000.0);
		}
		Milliseconds.Sort();
		double Sum = 0.0;
		for (const double Value : Milliseconds)
		{
			Sum += Value;
		}
		const double Mean = Sum / RunCount;
		const double P95 = Milliseconds[FMath::FloorToInt(0.95 * (RunCount - 1))];
		AddInfo(FString::Printf(
			TEXT("cost screen: 13 pieces + root glow median %.3f ms, mean %.3f ms, p95 %.3f ms over %d runs (min %.3f, max %.3f); CPU '%s', %d cores, %d logical, %d task worker threads"),
			Milliseconds[RunCount / 2], Mean, P95, RunCount, Milliseconds[0], Milliseconds.Last(),
			*FPlatformMisc::GetCPUBrand(), FPlatformMisc::NumberOfCores(), FPlatformMisc::NumberOfCoresIncludingHyperthreads(),
			FPlatformMisc::NumberOfWorkerThreadsToSpawn()));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

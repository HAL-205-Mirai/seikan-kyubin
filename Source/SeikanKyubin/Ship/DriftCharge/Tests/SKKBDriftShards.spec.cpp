#include "Misc/AutomationTest.h"

#include "Ship/DriftCharge/SKKBDriftCharge.h"
#include "Ship/DriftCharge/SKKBDriftShards.h"
#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/SKKBShipTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBDriftShardsSpecDetail
{
	using namespace SKKBDriftShards;
	using SKKBDriftCharge::EDriftColour;
	using SKKBDriftCharge::FExplosion;
	using SKKBDriftCharge::FShell;
	using SKKBDriftCharge::FState;

	constexpr double FrameS = 1.0 / SKKBDriftCharge::PrototypeFramesPerSecond;

	/** The prototype's angular margin between neighbouring shards. */
	constexpr double MinimumGapRadians = 8.0 * UE_DOUBLE_PI / 180.0;

	/** The ids the margin is measured over: 32 blocks of the prototype's 128. */
	constexpr int32 DirectionIdCount = 4096;
	constexpr int32 PrototypeBlockSize = 128;
	constexpr int32 PrototypeWindow = 12;

	/** A shard with round numbers, for the mapping and colour checks. */
	FShard PlainShard(const float Angle, const float Depth, const float Tip)
	{
		FShard Shard;
		Shard.Angle = Angle;
		Shard.Depth = Depth;
		Shard.Tip = Tip;
		Shard.Length = 0.2f;
		Shard.Width = 0.1f;
		Shard.Brightness = 1.f;
		return Shard;
	}

	bool AllFinite(const FStrokeMesh& Mesh)
	{
		for (int32 Index = 0; Index < Mesh.NumVertices(); ++Index)
		{
			const FVector& P = Mesh.Positions[Index];
			if (!FMath::IsFinite(P.X) || !FMath::IsFinite(P.Y) || !FMath::IsFinite(P.Z)
				|| !FMath::IsFinite(Mesh.UV0[Index].X) || !FMath::IsFinite(Mesh.UV0[Index].Y)
				|| !FMath::IsFinite(Mesh.UV1[Index].X) || !FMath::IsFinite(Mesh.UV1[Index].Y))
			{
				return false;
			}
		}
		return true;
	}

	double FarthestVertex(const FStrokeMesh& Mesh)
	{
		double Farthest = 0.0;
		for (const FVector& P : Mesh.Positions)
		{
			Farthest = FMath::Max(Farthest, P.Size());
		}
		return Farthest;
	}

	double HighestAlpha(const FStrokeMesh& Mesh)
	{
		double Highest = 0.0;
		for (const FVector2D& UV : Mesh.UV1)
		{
			Highest = FMath::Max(Highest, UV.Y);
		}
		return Highest;
	}

	/** Every corner is its own vertex and the indices count up. */
	bool IsSequentialTriangleList(const FStrokeMesh& Mesh)
	{
		if (Mesh.Triangles.Num() != Mesh.NumVertices() || Mesh.NumVertices() % 3 != 0)
		{
			return false;
		}
		for (int32 Index = 0; Index < Mesh.Triangles.Num(); ++Index)
		{
			if (Mesh.Triangles[Index] != Index)
			{
				return false;
			}
		}
		return true;
	}

	FStrokeColour Tinted(const FLinearColor& Tint)
	{
		FStrokeColour Colour;
		Colour.Tint = Tint;
		return Colour;
	}

	FShell ChargingShell(const double ClockFrames, const float Gain = 1.f)
	{
		FShell Shell;
		Shell.Gain = Gain;
		Shell.ClockFrames = ClockFrames;
		return Shell;
	}

	SKKBDriftCharge::FExplosionPose PoseAt(const int32 Level, const double Frame)
	{
		USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
		FExplosion Explosion;
		Explosion.Level = Level;
		Explosion.AgeS = Frame / SKKBDriftCharge::PrototypeFramesPerSecond;
		return SKKBDriftCharge::ExplosionAt(Explosion, *Numbers);
	}

	/** The red, green and blue of one vertex. */
	FLinearColor VertexColour(const FStrokeMesh& Mesh, const int32 Index)
	{
		return FLinearColor(Mesh.UV0[Index].X, Mesh.UV0[Index].Y, Mesh.UV1[Index].X, 1.f);
	}

	bool ColoursNear(const FLinearColor& A, const FLinearColor& B)
	{
		return FMath::IsNearlyEqual(A.R, B.R, 1e-5f) && FMath::IsNearlyEqual(A.G, B.G, 1e-5f)
			&& FMath::IsNearlyEqual(A.B, B.B, 1e-5f);
	}
}

BEGIN_DEFINE_SPEC(FSKKBDriftShardsSpec, "SKKB.Ship.DriftCharge.Shards",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBDriftShardsSpec)

void FSKKBDriftShardsSpec::Define()
{
	using namespace SKKBDriftShardsSpecDetail;

	Describe("The intake", [this]()
	{
		It("lists the same shard ids as the prototype's shardsAt, also after a stop", [this]()
		{
			const auto IdsAt = [](const double Clock, const double ReleasedFrames)
			{
				TArray<int32> Ids;
				for (const FShard& Shard : ShardsAt(Clock, ReleasedFrames))
				{
					Ids.Add(Shard.Id);
				}
				Ids.Sort();
				return Ids;
			};
			// Printed by the prototype's own shardsAt (seed 731, density 32, pair chance 0.9, travel 16).
			TestEqual(TEXT("frame 10"), IdsAt(10.0, -1.0), TArray<int32>({ 0, 1, 2, 3, 4, 6 }));
			TestEqual(TEXT("frame 40"), IdsAt(40.0, -1.0), TArray<int32>({ 17, 18, 19, 20, 21, 22, 23, 24, 25, 26 }));
			TestEqual(TEXT("frame 100"), IdsAt(100.0, -1.0), TArray<int32>({ 57, 58, 59, 60, 61, 62, 63, 64, 65, 66 }));
			TestEqual(TEXT("frame 250"), IdsAt(250.0, -1.0), TArray<int32>({ 158, 159, 160, 161, 162, 163, 164, 165, 166 }));
			TestEqual(TEXT("frame 40, stopped 5 frames ago"), IdsAt(40.0, 5.0), TArray<int32>({ 17, 18, 19, 20, 21, 22 }));
		});

		It("keeps 6 to 14 shards alive once the first 16 frames have passed", [this]()
		{
			int32 Fewest = MAX_int32;
			int32 Most = 0;
			for (double Clock = 16.0; Clock < 700.0; Clock += 0.37)
			{
				const int32 Count = ShardsAt(Clock, -1.0).Num();
				Fewest = FMath::Min(Fewest, Count);
				Most = FMath::Max(Most, Count);
			}
			TestTrue(*FString::Printf(TEXT("the fewest is %d"), Fewest), Fewest >= 6);
			TestTrue(*FString::Printf(TEXT("the most is %d"), Most), Most <= 14);
			TestTrue(TEXT("and a frame never needs more strokes than the mesh holds"), Most <= MaxShards);
		});

		It("starts with one shard on the first frame and none before", [this]()
		{
			const TArray<FShard> First = ShardsAt(0.0, -1.0);
			if (TestEqual(TEXT("one shard"), First.Num(), 1))
			{
				TestEqual(TEXT("it is the first group's"), First[0].Id, 0);
				TestEqual(TEXT("age 0"), First[0].Age, 0.0, 1e-9);
			}
			TestEqual(TEXT("nothing before the clock starts"), ShardsAt(-1.0, -1.0).Num(), 0);
		});

		It("starts 32 groups in 96 frames and pairs about 9 of 10 with a companion", [this]()
		{
			TSet<int32> Seen;
			for (double Clock = 0.0; Clock <= 110.0; Clock += 1.0)
			{
				for (const FShard& Shard : ShardsAt(Clock, -1.0))
				{
					Seen.Add(Shard.Id);
				}
			}
			for (int32 Group = 0; Group < 32; ++Group)
			{
				TestTrue(*FString::Printf(TEXT("group %d started within 96 frames"), Group), Seen.Contains(2 * Group));
			}

			TSet<int32> Long;
			for (double Clock = 0.0; Clock <= 3000.0; Clock += 1.0)
			{
				for (const FShard& Shard : ShardsAt(Clock, -1.0))
				{
					Long.Add(Shard.Id);
				}
			}
			int32 Primary = 0;
			int32 Companion = 0;
			for (const int32 Id : Long)
			{
				if (Id < 1800)
				{
					++(Id % 2 == 0 ? Primary : Companion);
				}
			}
			const double Ratio = static_cast<double>(Companion) / FMath::Max(1, Primary);
			TestTrue(*FString::Printf(TEXT("companions per primary shard is %.3f"), Ratio), Ratio > 0.85 && Ratio < 0.95);
		});

		It("moves every tip inward with age and keeps it inside the reach of 1.45", [this]()
		{
			int32 Outward = 0;
			int32 BeyondReach = 0;
			for (int32 Id = 0; Id < 200; ++Id)
			{
				double PreviousTip = TNumericLimits<double>::Max();
				for (double Age = 0.0; Age < 15.0; Age += 0.1)
				{
					const FShard Shard = ShardAt(Id, Age);
					Outward += Shard.Tip <= PreviousTip + 1e-6 ? 0 : 1;
					BeyondReach += Shard.Tip <= SKKBDriftShards::IntakeReach ? 0 : 1;
					PreviousTip = Shard.Tip;
				}
				TestTrue(*FString::Printf(TEXT("shard %d arrives nearer than it started"), Id), ShardAt(Id, 14.9).Tip < ShardAt(Id, 1.0).Tip);
			}
			TestEqual(TEXT("steps that move outward"), Outward, 0);
			TestEqual(TEXT("tips beyond the reach"), BeyondReach, 0);
		});

		It("keeps every shard's numbers finite and its fold narrower than long", [this]()
		{
			int32 Bad = 0;
			for (int32 Id = 0; Id < 200; ++Id)
			{
				for (double Age = 0.0; Age < 15.0; Age += 0.25)
				{
					const FShard Shard = ShardAt(Id, Age);
					const bool bFinite = FMath::IsFinite(Shard.Angle) && FMath::IsFinite(Shard.Depth) && FMath::IsFinite(Shard.Tip)
						&& FMath::IsFinite(Shard.Length) && FMath::IsFinite(Shard.Width) && FMath::IsFinite(Shard.Pivot)
						&& FMath::IsFinite(Shard.Fold) && FMath::IsFinite(Shard.Brightness);
					const bool bShaped = Shard.Width >= 0.f && Shard.Width <= 0.29f + 1e-6f && Shard.Length >= 0.f
						&& Shard.Length <= Shard.Width * 3.f + 1e-6f && FMath::Abs(Shard.Depth) <= 0.48f + 1e-6f;
					Bad += bFinite && bShaped ? 0 : 1;
				}
			}
			TestEqual(TEXT("shards with a bad number"), Bad, 0);
		});

		It("gives a companion 0.63 of the light of its primary shard", [this]()
		{
			TestEqual(TEXT("primary"), ShardAt(4, 6.0).Brightness / ShardAt(5, 6.0).Brightness, 1.f / 0.63f, 1e-4f);
		});

		It("keeps 8 degrees between a shard and the last 12 before it", [this]()
		{
			TArray<double> Angles;
			for (int32 Id = 0; Id < DirectionIdCount; ++Id)
			{
				Angles.Add(DirectionOf(Id));
			}
			int32 Closer = 0;
			double Smallest = UE_DOUBLE_PI;
			for (int32 Id = 0; Id < DirectionIdCount; ++Id)
			{
				const int32 InBlock = Id % PrototypeBlockSize;
				double Gap = UE_DOUBLE_PI;
				for (int32 Other = Id - FMath::Min(InBlock, PrototypeWindow); Other < Id; ++Other)
				{
					const double Delta = FMath::Fmod(FMath::Abs(Angles[Id] - Angles[Other]), UE_DOUBLE_PI);
					Gap = FMath::Min3(Gap, Delta, UE_DOUBLE_PI - Delta);
				}
				Closer += Gap >= MinimumGapRadians - 1e-9 ? 0 : 1;
				Smallest = FMath::Min(Smallest, Gap);
			}
			// The prototype tries 24 angles and takes the widest gap when none reaches 8 degrees: 115 of these 4096 ids do.
			TestTrue(*FString::Printf(TEXT("%d of %d shards are closer than 8 degrees"), Closer, DirectionIdCount),
				Closer < DirectionIdCount * 3 / 100);
			TestTrue(*FString::Printf(TEXT("the smallest gap is %.2f degrees"), FMath::RadiansToDegrees(Smallest)),
				Smallest > FMath::DegreesToRadians(5.0));
		});

		It("gives the same angles as the prototype's integer hash", [this]()
		{
			// Values printed by the prototype's own random and direction code (seed 731, blocks of 128).
			TestEqual(TEXT("shard 0"), DirectionOf(0), 4.5728005644583005, 1e-12);
			TestEqual(TEXT("shard 5"), DirectionOf(5), 0.65031812598312, 1e-12);
			TestEqual(TEXT("shard 127"), DirectionOf(127), 3.4079996954724203, 1e-12);
		});

		It("is the same on every call: the hash is integer and the directions are pure", [this]()
		{
			TestEqual(TEXT("random"), Random(731, 40, 2), Random(731, 40, 2), 0.0);
			TestTrue(TEXT("random is in [0, 1)"), Random(731, 40, 2) >= 0.0 && Random(731, 40, 2) < 1.0);
			TestTrue(TEXT("streams differ"), Random(731, 40, 2) != Random(731, 40, 3));
			TestEqual(TEXT("direction"), DirectionOf(300), DirectionOf(300), 0.0);
		});

		It("starts no shard after the layer stopped, and lets those under way finish", [this]()
		{
			TArray<FShard> Running = ShardsAt(40.0, -1.0);
			TArray<FShard> Stopped = ShardsAt(40.0, 5.0);
			TestTrue(TEXT("fewer shards after the stop"), Stopped.Num() < Running.Num());
			for (const FShard& Shard : Stopped)
			{
				TestTrue(*FString::Printf(TEXT("shard %d was born before the stop"), Shard.Id), Shard.Age > 5.0);
			}
			TestEqual(TEXT("a stop longer ago than a shard lives leaves none"), ShardsAt(40.0, 15.0).Num(), 0);
		});
	});

	Describe("One shard's triangles", [this]()
	{
		It("has two folded faces of 21 vertices each with the glow, and 30 without", [this]()
		{
			FStrokeMesh Mesh;
			AppendShard(Mesh, PlainShard(0.7f, 0.2f, 1.f), FLinearColor::White, 0.45f, 0.56f, 0.14f, 1.45f);
			TestEqual(TEXT("vertices with the glow"), Mesh.NumVertices(), VerticesPerStroke);
			TestTrue(TEXT("a plain triangle list"), IsSequentialTriangleList(Mesh));
			TestEqual(TEXT("UV0 count"), Mesh.UV0.Num(), Mesh.NumVertices());
			TestEqual(TEXT("UV1 count"), Mesh.UV1.Num(), Mesh.NumVertices());

			FStrokeMesh NoGlow;
			AppendShard(NoGlow, PlainShard(0.7f, 0.2f, 1.f), FLinearColor::White, 0.45f, 0.56f, 0.f, 1.45f);
			TestEqual(TEXT("vertices without the glow"), NoGlow.NumVertices(), 30);
		});

		It("puts the opacity at the folded centre, nothing at the perimeter and the glow's share beside it", [this]()
		{
			FStrokeMesh Mesh;
			AppendShard(Mesh, PlainShard(0.7f, 0.2f, 1.f), FLinearColor::White, 0.45f, 0.56f, 0.14f, 1.45f);
			TestEqual(TEXT("highest alpha"), HighestAlpha(Mesh), 0.45, 1e-6);
			bool bHasPerimeter = false;
			bool bHasGlow = false;
			for (const FVector2D& UV : Mesh.UV1)
			{
				bHasPerimeter |= FMath::IsNearlyZero(UV.Y, 1e-9);
				bHasGlow |= FMath::IsNearlyEqual(UV.Y, 0.45 * 0.14, 1e-6);
			}
			TestTrue(TEXT("alpha 0 at the perimeter"), bHasPerimeter);
			TestTrue(TEXT("the glow's alpha"), bHasGlow);
		});

		It("lights the dark face with the colour at 0.68 and the bright face at 1.18 plus the white", [this]()
		{
			FStrokeMesh Mesh;
			FShard Shard = PlainShard(0.7f, 0.2f, 1.f);
			Shard.Brightness = 0.5f;
			AppendShard(Mesh, Shard, FLinearColor(1.f, 0.f, 0.f), 1.f, 0.56f, 0.14f, 1.45f);
			// The first vertex of each face is the folded centre's start: core(0, 0).
			if (!TestEqual(TEXT("vertices"), Mesh.NumVertices(), VerticesPerStroke))
			{
				return;
			}
			TestTrue(TEXT("dark face"), ColoursNear(VertexColour(Mesh, 0), FLinearColor(0.68f * 0.5f, 0.f, 0.f)));
			TestTrue(TEXT("bright face"), ColoursNear(VertexColour(Mesh, 21), FLinearColor(1.18f * 0.5f + 0.32f * 0.5f, 0.32f * 0.5f, 0.32f * 0.5f)));

			FStrokeMesh Glinting;
			Shard.bGlint = true;
			AppendShard(Glinting, Shard, FLinearColor(1.f, 0.f, 0.f), 1.f, 0.56f, 0.14f, 1.45f);
			TestEqual(TEXT("the glint's white"), Glinting.UV0[21].Y, 0.87 * 0.5, 1e-5);
		});

		It("maps the view plane onto the camera frame: x right to Y, y up to Z, z to the viewer to -X", [this]()
		{
			FStrokeMesh Mesh;
			AppendShard(Mesh, PlainShard(0.f, 0.5f, 1.f), FLinearColor::White, 1.f, 0.56f, 0.14f, TNumericLimits<float>::Max());
			const double Across = FMath::Sqrt(1.0 - 0.25);
			int32 Wrong = 0;
			for (const FVector& P : Mesh.Positions)
			{
				Wrong += FMath::IsNearlyEqual(P.X, -0.5, 1e-6) && P.Y >= Across - 1e-6 ? 0 : 1;
			}
			TestEqual(TEXT("vertices off the camera-frame mapping"), Wrong, 0);
		});

		It("keeps every vertex within the reach", [this]()
		{
			int32 Beyond = 0;
			int32 Total = 0;
			for (int32 Id = 0; Id < 60; ++Id)
			{
				for (double Age = 0.0; Age < 15.0; Age += 0.5)
				{
					FStrokeMesh Mesh;
					AppendShard(Mesh, ShardAt(Id, Age), FLinearColor::White, 0.45f, 0.56f, 0.14f, SKKBDriftShards::IntakeReach);
					Beyond += FarthestVertex(Mesh) <= SKKBDriftShards::IntakeReach + 1e-4 ? 0 : 1;
					++Total;
				}
			}
			TestTrue(TEXT("sampled"), Total > 0);
			TestEqual(TEXT("shards with a vertex beyond 1.45"), Beyond, 0);
		});

		It("PadTo fills a mesh with triangles that cover nothing and give no light", [this]()
		{
			FStrokeMesh Mesh;
			AppendShard(Mesh, PlainShard(0.7f, 0.2f, 1.f), FLinearColor::White, 0.45f, 0.56f, 0.14f, 1.45f);
			Mesh.PadTo(MaxStrokeVertices);
			TestEqual(TEXT("vertex count"), Mesh.NumVertices(), MaxStrokeVertices);
			TestTrue(TEXT("a plain triangle list"), IsSequentialTriangleList(Mesh));
			if (Mesh.NumVertices() == 0)
			{
				return;
			}
			TestTrue(TEXT("the padding is at the origin"), Mesh.Positions.Last().IsNearlyZero(1e-9));
			TestEqual(TEXT("and has no alpha"), Mesh.UV1.Last().Y, 0.0, 0.0);
			Mesh.PadTo(10);
			TestEqual(TEXT("PadTo never shrinks"), Mesh.NumVertices(), MaxStrokeVertices);
		});
	});

	Describe("The colours", [this]()
	{
		It("takes the tint of the tuning, and the hue wheel at the phase plus the stroke's offset for the rainbow", [this]()
		{
			const USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
			const FStrokeColour Yellow = StrokeColourOf(EDriftColour::Yellow, 0.3f, *Tuning);
			TestTrue(TEXT("yellow"), ColoursNear(Yellow.At(0.2f), Tuning->DriftChargeYellowColour));
			const FStrokeColour Rainbow = StrokeColourOf(EDriftColour::Rainbow, 0.3f, *Tuning);
			TestTrue(TEXT("rainbow at its phase"),
				ColoursNear(Rainbow.At(0.f), SKKBExhaustColour::WarpSlot(0.3f, 1.f, 1.f, Tuning->ExhaustWarpSaturation)));
			TestTrue(TEXT("rainbow offset"),
				ColoursNear(Rainbow.At(0.25f), SKKBExhaustColour::WarpSlot(0.55f, 1.f, 1.f, Tuning->ExhaustWarpSaturation)));
		});
	});

	Describe("The charge's shards", [this]()
	{
		It("draws nothing without gain, and nothing with an intake opacity of 0", [this]()
		{
			FStrokeMesh NoGain;
			AppendChargeShards(NoGain, ChargingShell(60.0, 0.f), Tinted(FLinearColor::White), 0.45f);
			TestEqual(TEXT("no gain"), NoGain.NumVertices(), 0);
			FStrokeMesh NoOpacity;
			AppendChargeShards(NoOpacity, ChargingShell(60.0), Tinted(FLinearColor::White), 0.f);
			TestEqual(TEXT("no opacity"), NoOpacity.NumVertices(), 0);
		});

		It("draws one stroke per shard, with the tuning's opacity times the gain", [this]()
		{
			FStrokeMesh Mesh;
			AppendChargeShards(Mesh, ChargingShell(60.0, 0.5f), Tinted(FLinearColor::White), 0.45f);
			TestEqual(TEXT("vertices"), Mesh.NumVertices(), ShardsAt(60.0, -1.0).Num() * VerticesPerStroke);
			TestEqual(TEXT("opacity"), HighestAlpha(Mesh), 0.45 * 0.5, 1e-6);
		});

		It("takes the charge colour", [this]()
		{
			const USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
			FStrokeMesh Mesh;
			AppendChargeShards(Mesh, ChargingShell(60.0), StrokeColourOf(EDriftColour::Red, 0.f, *Tuning), 0.45f);
			int32 NotRed = 0;
			for (int32 Index = 0; Index < Mesh.NumVertices(); ++Index)
			{
				const FLinearColor Colour = VertexColour(Mesh, Index);
				// Red tint: red above blue above green, whatever the light and the white.
				NotRed += Colour.R >= Colour.B && Colour.B >= Colour.G ? 0 : 1;
			}
			TestEqual(TEXT("vertices that are not the red tint"), NotRed, 0);
		});

		It("gives every rainbow shard a hue of its own", [this]()
		{
			const USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
			FStrokeMesh Mesh;
			AppendChargeShards(Mesh, ChargingShell(60.0), StrokeColourOf(EDriftColour::Rainbow, 0.f, *Tuning), 0.45f);
			TSet<uint32> Hues;
			for (int32 Stroke = 0; Stroke * VerticesPerStroke < Mesh.NumVertices(); ++Stroke)
			{
				Hues.Add(VertexColour(Mesh, Stroke * VerticesPerStroke).ToFColor(false).DWColor());
			}
			TestTrue(TEXT("several hues"), Hues.Num() >= 3);
		});

		It("fades with the layer: no shard starts after the stop, and none is left when the layer is gone", [this]()
		{
			FState State;
			for (int32 Frame = 0; Frame < 30; ++Frame)
			{
				SKKBDriftCharge::FInput Input;
				Input.DriftCharge = 0.4f;
				Input.bDrifting = true;
				Input.Throttle = 1.f;
				SKKBDriftCharge::Advance(State, Input, FrameS);
			}
			const SKKBDriftCharge::FInput Paused;
			for (int32 Frame = 0; Frame < 3; ++Frame)
			{
				SKKBDriftCharge::Advance(State, Paused, FrameS);
			}
			const FShell Fading = SKKBDriftCharge::ShellAt(State);
			TestEqual(TEXT("the shell knows how long ago the layer stopped"), Fading.ReleasedFrames, 3.0, 1e-3);
			TestTrue(TEXT("still faintly there"), Fading.Gain > 0.f && Fading.Gain < 1.f);
			for (const FShard& Shard : ShardsAt(Fading.ClockFrames, Fading.ReleasedFrames))
			{
				TestTrue(*FString::Printf(TEXT("shard %d is older than the stop"), Shard.Id), Shard.Age > Fading.ReleasedFrames);
			}
			for (int32 Frame = 0; Frame < 3; ++Frame)
			{
				SKKBDriftCharge::Advance(State, Paused, FrameS);
			}
			FStrokeMesh Gone;
			AppendChargeShards(Gone, SKKBDriftCharge::ShellAt(State), Tinted(FLinearColor::White), 0.45f);
			TestEqual(TEXT("nothing when the layer is gone"), Gone.NumVertices(), 0);
		});

		It("stays bounded and finite over a long charge", [this]()
		{
			int32 Unbounded = 0;
			int32 NotFinite = 0;
			int32 TooFar = 0;
			for (double Clock = 0.0; Clock < 2000.0; Clock += 0.7)
			{
				FStrokeMesh Mesh;
				AppendChargeShards(Mesh, ChargingShell(Clock), Tinted(FLinearColor::White), 0.45f);
				Unbounded += Mesh.NumVertices() <= MaxShards * VerticesPerStroke ? 0 : 1;
				NotFinite += AllFinite(Mesh) ? 0 : 1;
				TooFar += FarthestVertex(Mesh) <= SKKBDriftShards::IntakeReach + 1e-4 ? 0 : 1;
			}
			TestEqual(TEXT("frames with more vertices than the mesh holds"), Unbounded, 0);
			TestEqual(TEXT("frames with a vertex that is not finite"), NotFinite, 0);
			TestEqual(TEXT("frames with a vertex beyond the reach"), TooFar, 0);
		});
	});

	Describe("The explosion's chips", [this]()
	{
		It("throws 3, 5 and 7 chips for level 1, 2 and 3, and none before the sphere fractures", [this]()
		{
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				FStrokeMesh Mesh;
				AppendExplosionChips(Mesh, PoseAt(Level, 5.0), 100.f, Tinted(FLinearColor::White));
				TestEqual(*FString::Printf(TEXT("level %d chips"), Level), Mesh.NumVertices() / VerticesPerStroke, 1 + 2 * Level);
				TestTrue(*FString::Printf(TEXT("level %d fits the mesh"), Level), Mesh.NumVertices() <= MaxChips * VerticesPerStroke);
				FStrokeMesh Early;
				AppendExplosionChips(Early, PoseAt(Level, 3.0), 100.f, Tinted(FLinearColor::White));
				TestEqual(*FString::Printf(TEXT("level %d at frame 3"), Level), Early.NumVertices(), 0);
			}
		});

		It("uses the chip numbers: opacity 0.45 at the centre, glow 0.14, light from the kick", [this]()
		{
			const SKKBDriftCharge::FExplosionPose Pose = PoseAt(2, 5.0);
			FStrokeMesh Mesh;
			AppendExplosionChips(Mesh, Pose, 100.f, Tinted(FLinearColor::White));
			if (!TestTrue(TEXT("the chips are drawn"), Mesh.NumVertices() > 0))
			{
				return;
			}
			TestEqual(TEXT("opacity"), HighestAlpha(Mesh), 0.45, 1e-6);
			// The first vertex is the dark face's folded centre: white * 0.68 * kick * 1.65.
			TestEqual(TEXT("light of the first chip"), Mesh.UV0[0].X, 0.68 * Pose.Kick * 1.65, 1e-5);
		});

		It("takes the explosion colour", [this]()
		{
			const USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
			FStrokeMesh Mesh;
			AppendExplosionChips(Mesh, PoseAt(3, 5.0), 100.f, StrokeColourOf(EDriftColour::Blue, 0.f, *Tuning));
			int32 NotBlue = 0;
			for (int32 Index = 0; Index < Mesh.NumVertices(); ++Index)
			{
				const FLinearColor Colour = VertexColour(Mesh, Index);
				NotBlue += Colour.B >= Colour.G && Colour.G >= Colour.R ? 0 : 1;
			}
			TestEqual(TEXT("vertices that are not the blue tint"), NotBlue, 0);
		});

		It("gives every rainbow chip a hue of its own", [this]()
		{
			const USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
			FStrokeMesh Mesh;
			AppendExplosionChips(Mesh, PoseAt(3, 5.0), 100.f, StrokeColourOf(EDriftColour::Rainbow, 0.25f, *Tuning));
			TSet<uint32> Hues;
			for (int32 Stroke = 0; Stroke * VerticesPerStroke < Mesh.NumVertices(); ++Stroke)
			{
				Hues.Add(VertexColour(Mesh, Stroke * VerticesPerStroke).ToFColor(false).DWColor());
			}
			TestTrue(TEXT("several hues"), Hues.Num() >= 3);
		});

		It("never leaves the shared bounds of 2.5 shell radii, at any level, frame and pattern", [this]()
		{
			double Farthest = 0.0;
			int32 NotFinite = 0;
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				for (double Frame = 3.5; Frame < 8.0; Frame += 0.1)
				{
					for (int32 Pattern = 0; Pattern < 997; Pattern += 7)
					{
						FStrokeMesh Mesh;
						AppendExplosionChips(Mesh, PoseAt(Level, Frame), static_cast<float>(Pattern), Tinted(FLinearColor::White));
						Farthest = FMath::Max(Farthest, FarthestVertex(Mesh));
						NotFinite += AllFinite(Mesh) ? 0 : 1;
					}
				}
			}
			TestTrue(*FString::Printf(TEXT("the farthest chip vertex is %.3f shell radii"), Farthest),
				Farthest <= SKKBDriftCharge::BoundsRadiusPerShellRadius);
			TestEqual(TEXT("meshes with a vertex that is not finite"), NotFinite, 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

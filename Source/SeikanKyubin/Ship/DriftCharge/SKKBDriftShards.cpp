#include "Ship/DriftCharge/SKKBDriftShards.h"

#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/SKKBShipTuning.h"

namespace
{
	constexpr double TurnRadians = 2.0 * UE_DOUBLE_PI;

	/** intake.ts direction: ids are grouped in blocks that are each reproducible on their own. */
	constexpr int32 DirectionBlockSize = 128;
	/** Both members of the last six groups count, including an omitted companion. */
	constexpr int32 DirectionWindow = 12;
	constexpr int32 DirectionAttempts = 24;
	constexpr double DirectionMinimumGap = 8.0 * UE_DOUBLE_PI / 180.0;
	constexpr int32 DirectionFirstStream = 10;

	/** The streams of intake.ts shardsAt and shardAt. */
	constexpr int32 SourceStream = 1;
	constexpr int32 GroupJitterStream = 2;
	constexpr int32 OmissionOffsetStream = 3;
	constexpr int32 OmissionSlotStream = 4;
	constexpr int32 CompanionDelayStream = 5;
	/** The prototype's sin hash of a shard's size, turn, pivot and depth is Random of the shard's id on a stream from here up. */
	constexpr int32 AttributeStreamBase = 100;
	constexpr int32 SizeAttribute = 7;
	constexpr int32 TurnAttribute = 3;
	constexpr int32 PivotAttribute = 4;
	constexpr int32 DepthAttribute = 5;

	/** The chips' draws: draw.ts hash(seed + offset), here Random of the key on one stream. */
	constexpr int32 ChipHashSeed = 157;

	/** Frame the folded faces' glint shows on: 1 + round((travel - 4) * 0.75). */
	constexpr double GlintFrame = 10;

	double Attribute(const int32 Id, const int32 Which)
	{
		return SKKBDriftShards::Random(SKKBDriftShards::IntakeSeed, Id, AttributeStreamBase + Which);
	}

	double ChipHash(const int32 Key)
	{
		return SKKBDriftShards::Random(ChipHashSeed, Key, 0);
	}

	TArray<double> BuildDirectionBlock(const int32 Base)
	{
		TArray<double> Angles;
		Angles.SetNumUninitialized(DirectionBlockSize);
		for (int32 Index = 0; Index < DirectionBlockSize; ++Index)
		{
			double Best = -1.0;
			for (int32 Attempt = 0; Attempt < DirectionAttempts; ++Attempt)
			{
				const double Candidate = SKKBDriftShards::Random(SKKBDriftShards::IntakeSeed, Base + Index, DirectionFirstStream + Attempt) * TurnRadians;
				double Gap = UE_DOUBLE_PI;
				for (int32 Other = FMath::Max(0, Index - DirectionWindow); Other < Index; ++Other)
				{
					const double Delta = FMath::Fmod(FMath::Abs(Candidate - Angles[Other]), UE_DOUBLE_PI);
					Gap = FMath::Min3(Gap, Delta, UE_DOUBLE_PI - Delta);
				}
				if (Gap > Best)
				{
					Best = Gap;
					Angles[Index] = Candidate;
				}
				if (Gap >= DirectionMinimumGap)
				{
					break;
				}
			}
		}
		return Angles;
	}

	/** A point of the prototype's view space (x right, y up, z to the viewer) in the camera frame (X forward, Y right, Z up). */
	FVector CameraFrameOf(const double ViewX, const double ViewY, const double ViewZ)
	{
		return FVector(-ViewZ, ViewX, ViewY);
	}

	void AppendVertex(SKKBDriftShards::FStrokeMesh& Mesh, const FVector& Position, const double Red, const double Green,
		const double Blue, const double Alpha)
	{
		Mesh.Triangles.Add(Mesh.Positions.Add(Position));
		Mesh.UV0.Add(FVector2D(Red, Green));
		Mesh.UV1.Add(FVector2D(Blue, Alpha));
	}
}

void SKKBDriftShards::FStrokeMesh::PadTo(const int32 VertexCount)
{
	while (Positions.Num() < VertexCount)
	{
		AppendVertex(*this, FVector::ZeroVector, 0.0, 0.0, 0.0, 0.0);
	}
}

FLinearColor SKKBDriftShards::FStrokeColour::At(const float HueOffset) const
{
	return bRainbow ? SKKBExhaustColour::WarpSlot(Phase + HueOffset, 1.f, 1.f, Saturation) : Tint;
}

SKKBDriftShards::FStrokeColour SKKBDriftShards::StrokeColourOf(const SKKBDriftCharge::EDriftColour Colour, const float RainbowPhase,
	const USKKBShipTuning& Tuning)
{
	FStrokeColour Result;
	Result.Tint = SKKBDriftCharge::TintOf(Colour, Tuning);
	Result.bRainbow = Colour == SKKBDriftCharge::EDriftColour::Rainbow;
	Result.Phase = RainbowPhase;
	Result.Saturation = Tuning.ExhaustWarpSaturation;
	return Result;
}

double SKKBDriftShards::Random(const int32 SeedValue, const int32 Index, const int32 Stream)
{
	uint32 Hash = static_cast<uint32>(SeedValue) * 0x9e3779b1u ^ static_cast<uint32>(Index) * 0x85ebca77u
		^ static_cast<uint32>(Stream) * 0xc2b2ae3du;
	Hash = (Hash ^ (Hash >> 16)) * 0x7feb352du;
	Hash = (Hash ^ (Hash >> 15)) * 0x846ca68bu;
	return static_cast<double>(Hash ^ (Hash >> 16)) / 4294967296.0;
}

double SKKBDriftShards::DirectionOf(const int32 Id)
{
	// Game thread only. Every drift restarts at id 0, so the blocks are reused and the map stays small.
	static TMap<int32, TArray<double>> AnglesByBlock;
	const int32 Block = Id / DirectionBlockSize;
	const TArray<double>* Angles = AnglesByBlock.Find(Block);
	if (!Angles)
	{
		Angles = &AnglesByBlock.Add(Block, BuildDirectionBlock(Block * DirectionBlockSize));
	}
	return (*Angles)[Id % DirectionBlockSize];
}

SKKBDriftShards::FShard SKKBDriftShards::ShardAt(const int32 Id, const double Age)
{
	const bool bCompanion = Id % 2 == 1;
	// The point of contact is frozen while the tail closes.
	const double Travel = FMath::Clamp((Age - 1.0) / (IntakeTravelFrames - 4.0), 0.0, 1.0);
	const double Remaining = FMath::Pow(1.0 - Travel, 1.5);
	const double Size = (0.9 + 0.2 * Attribute(Id, SizeAttribute)) * (bCompanion ? 0.69 : 1.0);
	const double Turn = Attribute(Id, TurnAttribute) > 0.5 ? 1.0 : -1.0;
	const double Pivot = Turn * (0.62 + Attribute(Id, PivotAttribute) * 0.52) * FMath::Max(0.0, 1.0 - 3.0 * Travel);
	const double Stretch = FMath::Min(1.0, Travel * 2.0);
	const double Open = FMath::Min(1.0, 0.48 + Age * 0.52);
	const double Close = FMath::Min(1.0, (IntakeTravelFrames - 1.0 - Age) / 2.0);
	const double FaceWidth = FMath::Min(0.29, 0.176 * IntakeWidth * Size) * Open * (1.0 - 0.32 * Travel) * Close;
	const double FaceLength = FMath::Min(FaceWidth * 3.0, IntakeLength * Size * (0.41 + 0.59 * Stretch) * Open * Close);
	const double Source = IntakeReach * (0.72 + 0.19 * Random(IntakeSeed, Id, SourceStream));

	FShard Shard;
	Shard.Id = Id;
	Shard.Age = Age;
	Shard.Angle = static_cast<float>(DirectionOf(Id));
	Shard.Depth = static_cast<float>((Attribute(Id, DepthAttribute) - 0.5) * 0.96);
	Shard.Tip = static_cast<float>(IntakeArrivalTip + (Source - IntakeArrivalTip) * Remaining);
	Shard.Length = static_cast<float>(FaceLength);
	Shard.Width = static_cast<float>(FaceWidth);
	Shard.Pivot = static_cast<float>(Pivot);
	Shard.Fold = static_cast<float>(Turn * 0.2 * (1.0 - Stretch) - 0.17 * Stretch);
	Shard.bGlint = Age >= GlintFrame && Age < GlintFrame + 1.0;
	Shard.Brightness = static_cast<float>((bCompanion ? IntakeCompanionLight : 1.0) * (0.78 + 0.45 * Travel));
	return Shard;
}

TArray<SKKBDriftShards::FShard> SKKBDriftShards::ShardsAt(const double ClockFrames, const double ReleasedFrames)
{
	TArray<FShard> Shards;
	const auto AddIfAlive = [&](const int32 Id, const int32 BornFrame)
	{
		const double Age = ClockFrames - BornFrame;
		if (Age >= 0.0 && Age < IntakeTravelFrames - 1.0 && (ReleasedFrames < 0.0 || Age > ReleasedFrames))
		{
			Shards.Add(ShardAt(Id, Age));
		}
	};

	const double Spacing = IntakeDensityWindowFrames / IntakeDensity;
	const int32 FirstGroup = FMath::Max(0, FMath::FloorToInt32((ClockFrames - IntakeTravelFrames - 3.0) / Spacing));
	const int32 LastGroup = FMath::CeilToInt32(ClockFrames / Spacing);
	for (int32 Group = FirstGroup; Group <= LastGroup; ++Group)
	{
		const int32 Jitter = Group == 0 ? 0 : FMath::FloorToInt32(2.0 * Random(IntakeSeed, Group, GroupJitterStream));
		const int32 BornFrame = FMath::FloorToInt32(Group * Spacing + 0.5) + Jitter;
		AddIfAlive(2 * Group, BornFrame);

		// Omissions stay away from block edges, so two neighbouring blocks never drop companions in quick succession.
		const int32 Batch = Group / 10;
		const int32 Offset = 2 + FMath::FloorToInt32(Random(IntakeSeed, Batch, OmissionOffsetStream) * 5.0);
		const int32 Slot = ((Group + 10 - Offset) * 3) % 10;
		if (Slot + Random(IntakeSeed, Batch, OmissionSlotStream) >= 10.0 * (1.0 - IntakePairChance))
		{
			AddIfAlive(2 * Group + 1, BornFrame + 1 + FMath::FloorToInt32(2.0 * Random(IntakeSeed, Group, CompanionDelayStream)));
		}
	}
	return Shards;
}

void SKKBDriftShards::AppendShard(FStrokeMesh& Mesh, const FShard& Shard, const FLinearColor& Colour, const float Opacity,
	const float Feather, const float Glow, const float Reach)
{
	const double Radius = FMath::Sqrt(FMath::Max(0.0, 1.0 - static_cast<double>(Shard.Depth) * Shard.Depth));
	const double AxisX = FMath::Cos(Shard.Angle);
	const double AxisY = FMath::Sin(Shard.Angle);
	const double AlongX = FMath::Cos(Shard.Angle + Shard.Pivot);
	const double AlongY = FMath::Sin(Shard.Angle + Shard.Pivot);
	const double ViewZ = static_cast<double>(Shard.Depth) * Shard.Tip;

	const auto Point = [&](const double Along, const double Across, const double Light, const double White, const double Alpha)
	{
		const double ViewX = AxisX * Radius * Shard.Tip + AlongX * Along - AlongY * Across;
		const double ViewY = AxisY * Radius * Shard.Tip + AlongY * Along + AlongX * Across;
		const double Scale = FMath::Min(1.0, Reach / FMath::Sqrt(ViewX * ViewX + ViewY * ViewY + ViewZ * ViewZ));
		const double Lit = Light * Shard.Brightness;
		const double Whitened = White * Shard.Brightness;
		AppendVertex(Mesh, CameraFrameOf(ViewX * Scale, ViewY * Scale, ViewZ * Scale), Colour.R * Lit + Whitened,
			Colour.G * Lit + Whitened, Colour.B * Lit + Whitened, Alpha * Opacity);
	};

	for (const int32 Sign : { -1, 1 })
	{
		const double Shoulder = Shard.Length * (0.62 + Sign * 0.08);
		const double Edge = Shard.Width * (0.5 * Sign + Shard.Fold);
		const bool bBrightFace = Sign == 1;
		const double Light = bBrightFace ? 1.18 : 0.68;
		const double White = bBrightFace ? (Shard.bGlint ? 0.87 : 0.32) : 0.0;
		// Both faces are inset about the same point, so the fold stays closed at either end.
		const double Inset = Shard.Length * 0.55 * Feather;
		const double Inner = 1.0 - Feather;
		const auto Core = [&](const double Along, const double Across) { Point(Inset + Along * Inner, Across * Inner, Light, White, 1.0); };
		const auto Outer = [&](const double Along, const double Across) { Point(Along, Across, Light, White, 0.0); };

		Core(0.0, 0.0);
		Core(Shoulder, Edge);
		Core(Shard.Length, 0.0);
		for (const double End : { 0.0, static_cast<double>(Shard.Length) })
		{
			Outer(End, 0.0);
			Core(End, 0.0);
			Core(Shoulder, Edge);
			Outer(End, 0.0);
			Core(Shoulder, Edge);
			Outer(Shoulder, Edge);
			if (Glow > 0.f)
			{
				Point(End, 0.0, 1.0, 0.0, 0.0);
				Point(Shoulder, Edge * Inner, 1.0, 0.0, Glow);
				Point(Shoulder, Edge * 1.8, 1.0, 0.0, 0.0);
			}
		}
	}
}

void SKKBDriftShards::AppendChargeShards(FStrokeMesh& Mesh, const SKKBDriftCharge::FShell& Shell, const FStrokeColour& Colour,
	const float IntakeOpacity)
{
	if (!(Shell.Gain > 0.f) || !(IntakeOpacity > 0.f))
	{
		return;
	}
	const TArray<FShard> Shards = ShardsAt(Shell.ClockFrames, Shell.ReleasedFrames);
	for (int32 Index = 0; Index < FMath::Min(Shards.Num(), MaxShards); ++Index)
	{
		const FShard& Shard = Shards[Index];
		AppendShard(Mesh, Shard, Colour.At(static_cast<float>(Shard.Angle / TurnRadians)), IntakeOpacity * Shell.Gain, IntakeFeather,
			IntakeGlow, IntakeReach);
	}
}

void SKKBDriftShards::AppendExplosionChips(FStrokeMesh& Mesh, const SKKBDriftCharge::FExplosionPose& Pose, const float PatternSeed,
	const FStrokeColour& Colour)
{
	const int32 Pattern = FMath::RoundToInt32(PatternSeed);
	const int32 Count = FMath::Min(Pose.Chips, MaxChips);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const int32 Key = Index + Pattern;
		const double Angle = TurnRadians * (Index + ChipHash(Key) * 0.85) / Count + Pattern;
		const double Depth = 0.32 + 0.28 * ChipHash(Key + 21);
		const double Radius = FMath::Sqrt(1.0 - Depth * Depth);
		const double Unfolded = FMath::Max(0.0, Pose.Fracture - 0.23 * ChipHash(Key + 23));
		const double Length = ChipLength * (0.72 + 0.28 * ChipHash(Key + 31));

		FShard Chip;
		Chip.Id = Index;
		Chip.Angle = static_cast<float>(Angle);
		Chip.Depth = static_cast<float>(Depth);
		Chip.Tip = static_cast<float>(Pose.Scale + 0.16 * Unfolded * (2.0 - Unfolded));
		Chip.Length = static_cast<float>(Length);
		Chip.Width = static_cast<float>(Length * 0.72);
		Chip.Pivot = static_cast<float>((ChipHash(Key + 9) - 0.5) * 1.4);
		Chip.Fold = static_cast<float>(0.22 - 0.4 * Unfolded);
		Chip.Brightness = Pose.Kick * 1.65f;
		const float HueOffset = static_cast<float>(Radius * (0.44 * FMath::Sin(Angle) + 0.27 * FMath::Cos(Angle)));
		AppendShard(Mesh, Chip, Colour.At(HueOffset), ChipOpacity, ChipFeather, ChipGlow, TNumericLimits<float>::Max());
	}
}

#include "SeparatorFog/SeparatorFogNoise.h"

namespace SeparatorFogNoisePrivate
{
	/** Mulberry32: the same stream on every platform, so the clouds look the same everywhere. */
	struct FRandomStream32
	{
		uint32 State;

		double Next()
		{
			State += 0x6d2b79f5u;
			uint32 Value = (State ^ (State >> 15)) * (1u | State);
			Value ^= Value + (Value ^ (Value >> 7)) * (61u | Value);
			return double(Value ^ (Value >> 14)) / 4294967296.0;
		}
	};

	struct FOctave
	{
		int32 Cells;
		float Weight;
	};

	int32 Wrap(const int32 Value, const int32 Cells)
	{
		return ((Value % Cells) + Cells) % Cells;
	}

	TArray<uint8> StretchToBytes(const TArray<float>& Values)
	{
		const float Lowest = FMath::Min(Values);
		const float Range = FMath::Max(Values) - Lowest;
		TArray<uint8> Bytes;
		Bytes.Reserve(Values.Num());
		for (const float Value : Values)
		{
			Bytes.Add(uint8(FMath::RoundToInt((Value - Lowest) / (Range > 0.f ? Range : 1.f) * 255.f)));
		}
		return Bytes;
	}
}

TArray<uint8> SeparatorFogNoise::BuildValueVolume(const int32 Size, const uint32 Seed)
{
	using namespace SeparatorFogNoisePrivate;
	FRandomStream32 Random{ Seed };
	const FOctave Octaves[] = { { 4, 0.55f }, { 8, 0.3f }, { 16, 0.15f } };
	TArray<TArray<float>> Lattices;
	for (const FOctave& Octave : Octaves)
	{
		TArray<float>& Lattice = Lattices.AddDefaulted_GetRef();
		Lattice.Reserve(Octave.Cells * Octave.Cells * Octave.Cells);
		for (int32 Index = 0; Index < Octave.Cells * Octave.Cells * Octave.Cells; ++Index) Lattice.Add(float(Random.Next()));
	}

	TArray<float> Values;
	Values.Reserve(Size * Size * Size);
	for (int32 Z = 0; Z < Size; ++Z)
	{
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				float Sum = 0.f;
				for (int32 OctaveIndex = 0; OctaveIndex < UE_ARRAY_COUNT(Octaves); ++OctaveIndex)
				{
					const int32 Cells = Octaves[OctaveIndex].Cells;
					const TArray<float>& Lattice = Lattices[OctaveIndex];
					const auto At = [&Lattice, Cells](const int32 I, const int32 J, const int32 K)
					{
						return Lattice[((K % Cells) * Cells + (J % Cells)) * Cells + (I % Cells)];
					};
					const float Fx = float(X) / Size * Cells;
					const float Fy = float(Y) / Size * Cells;
					const float Fz = float(Z) / Size * Cells;
					const int32 Ix = FMath::FloorToInt(Fx);
					const int32 Iy = FMath::FloorToInt(Fy);
					const int32 Iz = FMath::FloorToInt(Fz);
					const float Tx = FMath::SmoothStep(0.f, 1.f, Fx - Ix);
					const float Ty = FMath::SmoothStep(0.f, 1.f, Fy - Iy);
					const float Tz = FMath::SmoothStep(0.f, 1.f, Fz - Iz);
					const auto Plane = [&](const int32 K)
					{
						return FMath::Lerp(FMath::Lerp(At(Ix, Iy, K), At(Ix + 1, Iy, K), Tx),
							FMath::Lerp(At(Ix, Iy + 1, K), At(Ix + 1, Iy + 1, K), Tx), Ty);
					};
					Sum += FMath::Lerp(Plane(Iz), Plane(Iz + 1), Tz) * Octaves[OctaveIndex].Weight;
				}
				Values.Add(Sum);
			}
		}
	}
	return StretchToBytes(Values);
}

TArray<uint8> SeparatorFogNoise::BuildWorleyVolume(const int32 Size, const uint32 Seed)
{
	using namespace SeparatorFogNoisePrivate;
	FRandomStream32 Random{ Seed };
	const FOctave Octaves[] = { { 4, 0.625f }, { 8, 0.25f }, { 16, 0.125f } };
	TArray<TArray<float>> FeaturePoints;
	for (const FOctave& Octave : Octaves)
	{
		TArray<float>& Points = FeaturePoints.AddDefaulted_GetRef();
		Points.Reserve(Octave.Cells * Octave.Cells * Octave.Cells * 3);
		for (int32 Index = 0; Index < Octave.Cells * Octave.Cells * Octave.Cells * 3; ++Index) Points.Add(float(Random.Next()));
	}

	TArray<float> Values;
	Values.Reserve(Size * Size * Size);
	for (int32 Z = 0; Z < Size; ++Z)
	{
		for (int32 Y = 0; Y < Size; ++Y)
		{
			for (int32 X = 0; X < Size; ++X)
			{
				float Sum = 0.f;
				for (int32 OctaveIndex = 0; OctaveIndex < UE_ARRAY_COUNT(Octaves); ++OctaveIndex)
				{
					const int32 Cells = Octaves[OctaveIndex].Cells;
					const TArray<float>& Points = FeaturePoints[OctaveIndex];
					const float Fx = float(X) / Size * Cells;
					const float Fy = float(Y) / Size * Cells;
					const float Fz = float(Z) / Size * Cells;
					const int32 Ix = FMath::FloorToInt(Fx);
					const int32 Iy = FMath::FloorToInt(Fy);
					const int32 Iz = FMath::FloorToInt(Fz);
					float NearestSquared = TNumericLimits<float>::Max();
					for (int32 Dz = -1; Dz <= 1; ++Dz)
					{
						for (int32 Dy = -1; Dy <= 1; ++Dy)
						{
							for (int32 Dx = -1; Dx <= 1; ++Dx)
							{
								const int32 Cx = Ix + Dx;
								const int32 Cy = Iy + Dy;
								const int32 Cz = Iz + Dz;
								const int32 Cell = (Wrap(Cz, Cells) * Cells + Wrap(Cy, Cells)) * Cells + Wrap(Cx, Cells);
								const float Px = Cx + Points[Cell * 3] - Fx;
								const float Py = Cy + Points[Cell * 3 + 1] - Fy;
								const float Pz = Cz + Points[Cell * 3 + 2] - Fz;
								NearestSquared = FMath::Min(NearestSquared, Px * Px + Py * Py + Pz * Pz);
							}
						}
					}
					Sum += (1.f - FMath::Min(1.f, FMath::Sqrt(NearestSquared))) * Octaves[OctaveIndex].Weight;
				}
				Values.Add(Sum);
			}
		}
	}
	return StretchToBytes(Values);
}

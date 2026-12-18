#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Ship/Exhaust/SKKBDriftBoost.h"
#include "Ship/Exhaust/SKKBDriftBoostComponent.h"
#include "Ship/Exhaust/SKKBExhaustFlameComponent.h"
#include "Ship/Exhaust/SKKBExhaustMath.h"
#include "Ship/Exhaust/SKKBExhaustNozzle.h"
#include "Ship/Exhaust/SKKBExhaustShape.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_EDITOR
#include "Materials/Material.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBDriftBurstSpecDetail
{
	constexpr double FrameS = 1.0 / SKKBDriftBoost::PrototypeFramesPerSecond;

	SKKBDriftBoost::FRelease ReleaseAtFrames(const int32 Level, const double AgeFrames)
	{
		SKKBDriftBoost::FRelease Release = SKKBDriftBoost::Begin(Level);
		Release.AgeS = AgeFrames * FrameS;
		Release.bFirstFrameShown = true;
		return Release;
	}

	/** The farthest vertex from the nozzle exit, cm. */
	double Reach(const SKKBDriftBoost::FBurstMeshData& Mesh)
	{
		double Farthest = 0.0;
		for (const FVector& Position : Mesh.Positions)
		{
			Farthest = FMath::Max(Farthest, Position.Size());
		}
		return Farthest;
	}

	SKKBDriftBoost::FBurstMeshData MeshAt(const USKKBShipTuning& Tuning, const int32 Level, const double AgeFrames,
		const double UnitsToCm, const FVector2f& Lean = FVector2f::ZeroVector)
	{
		SKKBDriftBoost::FBurstMeshData Mesh;
		SKKBDriftBoost::BuildBurstMesh(SKKBDriftBoost::BurstAt(ReleaseAtFrames(Level, AgeFrames), Tuning), Lean, UnitsToCm, Mesh);
		return Mesh;
	}
}

BEGIN_DEFINE_SPEC(FSKKBDriftBurstSpec, "SKKB.Ship.Exhaust.DriftBurst",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBShipTuning* Tuning = nullptr;

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBExhaustFlameComponent* Exhaust = nullptr;
	USKKBDriftBoostComponent* DriftBoost = nullptr;

	void Redraw(const float WarpMix = 0.f)
	{
		FSKKBExhaustLevels Held;
		Held.Throttle = 1.f;
		Held.WarpMix = WarpMix;
		Held.MotionTimeS = 1.0;
		Exhaust->SetHold(Held);
	}

	UMaterialInstanceDynamic* BurstMid() const
	{
		const UProceduralMeshComponent* Mesh = DriftBoost->GetBurstMesh();
		return Mesh ? Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)) : nullptr;
	}

	float Scalar(const FName Name) const
	{
		UMaterialInstanceDynamic* Mid = BurstMid();
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	bool IsBurstShown() const
	{
		const UProceduralMeshComponent* Mesh = DriftBoost->GetBurstMesh();
		return Mesh && Mesh->IsVisible();
	}

	UCameraComponent* ShipCamera() const
	{
		return Ship ? Ship->FindComponentByClass<UCameraComponent>() : nullptr;
	}

	bool IsWaveShown() const
	{
		const UMaterialBillboardComponent* Wave = DriftBoost->GetWaveBillboard();
		return Wave && Wave->IsVisible();
	}

	float WaveScalar(const FName Name) const
	{
		const UMaterialBillboardComponent* Wave = DriftBoost->GetWaveBillboard();
		const UMaterialInstanceDynamic* Mid = Wave ? Cast<UMaterialInstanceDynamic>(Wave->GetMaterial(0)) : nullptr;
		return Mid ? const_cast<UMaterialInstanceDynamic*>(Mid)->K2_GetScalarParameterValue(Name) : -1.f;
	}

	/** Plays a level burst on the ship for Frames prototype frames: the first tick shows age 0, each next one a frame. */
	void PlayBurstFrames(const int32 Level, const int32 Frames)
	{
		Ship->OnDriftBoost.Broadcast(Level);
		for (int32 Frame = 0; Frame <= Frames; ++Frame)
		{
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
		}
	}

END_DEFINE_SPEC(FSKKBDriftBurstSpec)

void FSKKBDriftBurstSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = NewObject<USKKBShipTuning>();
	});

	Describe("The burst's pose", [this]()
	{
		It("peaks at 10 frames and is gone at 17", [this]()
		{
			const double Widths[3] = { 2.0, 2.5, 3.0 };
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				const auto SpreadAt = [this, Level](const double AgeFrames)
				{
					return SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(Level, AgeFrames), *Tuning).Spread;
				};
				TestEqual(*FString::Printf(TEXT("level %d spread at the peak is its full width"), Level),
					SpreadAt(10.0), Widths[Level - 1], 1e-3);
				TestTrue(*FString::Printf(TEXT("level %d spread rises up to the peak"), Level), SpreadAt(9.0) < SpreadAt(10.0));
				TestTrue(*FString::Printf(TEXT("level %d spread falls after the peak"), Level), SpreadAt(11.0) < SpreadAt(10.0));
				TestEqual(*FString::Printf(TEXT("level %d spread is gone at 17"), Level), SpreadAt(17.01), 0.0, 0.0);
				TestTrue(*FString::Printf(TEXT("level %d still plays at 16.9"), Level),
					SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(Level, 16.9), *Tuning).bActive);
				TestFalse(*FString::Printf(TEXT("level %d is over at 17"), Level),
					SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(Level, 17.01), *Tuning).bActive);
			}
		});

		It("is nothing without a level 1 to 3 event", [this]()
		{
			TestFalse(TEXT("level 0"), SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(0, 3.0), *Tuning).bActive);
			TestFalse(TEXT("level 4"), SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(4, 3.0), *Tuning).bActive);
			TestFalse(TEXT("an unborn release"), SKKBDriftBoost::BurstAt(SKKBDriftBoost::FRelease(), *Tuning).bActive);
		});

		It("grows in spread and reach from level 1 to 3 at the same age", [this]()
		{
			const double UnitsToCm = SKKBExhaustNozzle::UnitsToCm(2.6f);
			for (const double AgeFrames : { 3.0, 6.0, 10.0 })
			{
				const SKKBDriftBoost::FBurst Blue = SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(1, AgeFrames), *Tuning);
				const SKKBDriftBoost::FBurst Yellow = SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(2, AgeFrames), *Tuning);
				const SKKBDriftBoost::FBurst Red = SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(3, AgeFrames), *Tuning);
				const FString Label = FString::Printf(TEXT("age %.0f"), AgeFrames);
				TestTrue(Label + TEXT(": spread L1 < L2"), Blue.Spread < Yellow.Spread);
				TestTrue(Label + TEXT(": spread L2 < L3"), Yellow.Spread < Red.Spread);
				TestTrue(Label + TEXT(": arc reach L1 < L2 < L3"), Blue.ArcReach < Yellow.ArcReach && Yellow.ArcReach < Red.ArcReach);
				const double ReachBlue = SKKBDriftBurstSpecDetail::Reach(SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 1, AgeFrames, UnitsToCm));
				const double ReachYellow = SKKBDriftBurstSpecDetail::Reach(SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 2, AgeFrames, UnitsToCm));
				const double ReachRed = SKKBDriftBurstSpecDetail::Reach(SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 3, AgeFrames, UnitsToCm));
				TestTrue(Label + TEXT(": mesh reach L1 < L2"), ReachBlue < ReachYellow);
				TestTrue(Label + TEXT(": mesh reach L2 < L3"), ReachYellow < ReachRed);
			}
		});

		It("shows the impact pose on the first frame, and on frame 1 of level 3 only", [this]()
		{
			const auto ImpactAt = [this](const int32 Level, const double AgeFrames)
			{
				return SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(Level, AgeFrames), *Tuning).Impact;
			};
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				TestEqual(*FString::Printf(TEXT("level %d, frame 0"), Level), ImpactAt(Level, 0.0), 1);
				TestEqual(*FString::Printf(TEXT("level %d, frame 2"), Level), ImpactAt(Level, 2.0), 0);
			}
			TestEqual(TEXT("level 1, frame 1"), ImpactAt(1, 1.0), 0);
			TestEqual(TEXT("level 2, frame 1"), ImpactAt(2, 1.0), 0);
			TestEqual(TEXT("level 3, frame 1"), ImpactAt(3, 1.0), 2);
			TestEqual(TEXT("a frame count that is only round-off short of 1"), ImpactAt(3, 1.0 - 1e-10), 2);
		});

		It("gives impact 1 on the first rendered frame at 30, 60 and 120 fps", [this]()
		{
			for (const double Fps : { 30.0, 60.0, 120.0 })
			{
				for (int32 Level = 1; Level <= 3; ++Level)
				{
					SKKBDriftBoost::FRelease Burst = SKKBDriftBoost::Begin(Level);
					TestTrue(TEXT("the first advance keeps the burst"), SKKBDriftBoost::AdvanceBurst(Burst, 1.0 / Fps, false, *Tuning));
					TestEqual(*FString::Printf(TEXT("level %d at %.0f fps: the first frame has age 0"), Level, Fps), Burst.AgeS, 0.0, 0.0);
					TestEqual(*FString::Printf(TEXT("level %d at %.0f fps: the first frame is the impact pose"), Level, Fps),
						SKKBDriftBoost::BurstAt(Burst, *Tuning).Impact, 1);
				}
			}
		});

		It("plays its 17 frames, and the warp ends it", [this]()
		{
			SKKBDriftBoost::FRelease Burst = SKKBDriftBoost::Begin(2);
			int32 FramesPlayed = 0;
			while (SKKBDriftBoost::AdvanceBurst(Burst, SKKBDriftBurstSpecDetail::FrameS, false, *Tuning) && FramesPlayed < 100)
			{
				++FramesPlayed;
			}
			TestTrue(TEXT("a 60 fps burst plays 17 frames, within a frame of round-off"), FramesPlayed >= 17 && FramesPlayed <= 18);

			SKKBDriftBoost::FRelease Warped = SKKBDriftBoost::Begin(3);
			TestFalse(TEXT("a warp that is on ends it even on its first frame"),
				SKKBDriftBoost::AdvanceBurst(Warped, SKKBDriftBurstSpecDetail::FrameS, true, *Tuning));
			SKKBDriftBoost::FRelease Playing = SKKBDriftBurstSpecDetail::ReleaseAtFrames(3, 5.0);
			TestFalse(TEXT("a warp that comes on ends a burst in flight"),
				SKKBDriftBoost::AdvanceBurst(Playing, SKKBDriftBurstSpecDetail::FrameS, true, *Tuning));
			TestTrue(TEXT("a frame with no time keeps it"), SKKBDriftBoost::AdvanceBurst(Playing, 0.0, false, *Tuning));
		});
	});

	Describe("The burst's mesh", [this]()
	{
		It("has a constant, finite vertex set whose triangles stay in range", [this]()
		{
			const double UnitsToCm = SKKBExhaustNozzle::UnitsToCm(2.6f);
			const TArray<int32>& Triangles = SKKBDriftBoost::GetBurstTriangles();
			TestTrue(TEXT("the triangle list is whole triangles"), Triangles.Num() > 0 && Triangles.Num() % 3 == 0);
			for (const int32 Index : Triangles)
			{
				if (Index < 0 || Index >= SKKBDriftBoost::BurstVertexCount)
				{
					AddError(FString::Printf(TEXT("triangle index %d is outside 0..%d"), Index, SKKBDriftBoost::BurstVertexCount - 1));
					break;
				}
			}
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				for (double AgeFrames = 0.0; AgeFrames < 17.0; AgeFrames += 0.5)
				{
					const SKKBDriftBoost::FBurstMeshData Mesh = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, Level, AgeFrames, UnitsToCm,
						FVector2f(0.05f, -0.03f));
					const FString Label = FString::Printf(TEXT("level %d, age %.1f"), Level, AgeFrames);
					if (!TestEqual(Label + TEXT(": vertex count"), Mesh.Positions.Num(), SKKBDriftBoost::BurstVertexCount)
						|| !TestEqual(Label + TEXT(": UV count"), Mesh.UV2.Num(), SKKBDriftBoost::BurstVertexCount))
					{
						return;
					}
					for (int32 Index = 0; Index < Mesh.Positions.Num(); ++Index)
					{
						if (Mesh.Positions[Index].ContainsNaN() || Mesh.UV2[Index].ContainsNaN())
						{
							AddError(Label + FString::Printf(TEXT(": vertex %d is not finite"), Index));
							return;
						}
					}
				}
			}
		});

		It("lies inside the shared bounds, whose floor is 20 prototype units, and trails aft of the nozzle", [this]()
		{
			const double UnitsToCm = SKKBExhaustNozzle::UnitsToCm(2.6f);
			double Farthest = 0.0;
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				for (double AgeFrames = 0.0; AgeFrames < 17.0; AgeFrames += 0.25)
				{
					Farthest = FMath::Max(Farthest, SKKBDriftBurstSpecDetail::Reach(
						SKKBDriftBurstSpecDetail::MeshAt(*Tuning, Level, AgeFrames, UnitsToCm, FVector2f(0.3f, 0.3f))));
				}
			}
			AddInfo(FString::Printf(TEXT("the burst's largest extent is %.1f cm; the shared bounds start at %.1f cm"),
				Farthest, 20.0 * UnitsToCm));
			TestTrue(TEXT("the largest extent is inside the bounds' floor"), Farthest <= 20.0 * UnitsToCm);

			const SKKBDriftBoost::FBurstMeshData Mesh = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 2, 10.0, UnitsToCm);
			double MeanX = 0.0;
			for (const FVector& Position : Mesh.Positions)
			{
				MeanX += Position.X / Mesh.Positions.Num();
			}
			TestTrue(TEXT("the burst trails aft of the nozzle (UE -X)"), MeanX < 0.0);
		});

		It("carries the strip coordinates, the kind and phase, and the position hue in its UV channels", [this]()
		{
			const double UnitsToCm = 40.0;
			const SKKBDriftBoost::FBurstMeshData Mesh = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 3, 6.0, UnitsToCm);
			int32 KindCount[3] = {};
			for (int32 Index = 0; Index < Mesh.Positions.Num(); ++Index)
			{
				const int32 Kind = FMath::RoundToInt32(Mesh.UV1[Index].X);
				if (Kind < 0 || Kind > 2)
				{
					AddError(FString::Printf(TEXT("vertex %d has the kind %d"), Index, Kind));
					return;
				}
				++KindCount[Kind];
				TestTrue(TEXT("u is within 0..1"), Mesh.UV0[Index].X >= 0.0 && Mesh.UV0[Index].X <= 1.0);
				TestTrue(TEXT("v is -1 or 1"), FMath::Abs(Mesh.UV0[Index].Y) == 1.0);
				// ToUe maps P to (z, -x, y) * UnitsToCm, so P = (-Y, Z, X) / UnitsToCm.
				const FVector Ue = Mesh.Positions[Index];
				const double Expected = 0.10 * (-Ue.Y / UnitsToCm) + 0.04 * (Ue.Z / UnitsToCm) + 0.095 * (Ue.X / UnitsToCm);
				if (!FMath::IsNearlyEqual(Mesh.UV2[Index].X, Expected, 1e-5))
				{
					AddError(FString::Printf(TEXT("vertex %d: hue term %f, expected %f"), Index, Mesh.UV2[Index].X, Expected));
					return;
				}
			}
			TestEqual(TEXT("the ring's vertices"), KindCount[1], 2 * (SKKBDriftBoost::BurstRingSteps + 1));
			TestEqual(TEXT("the flecks' vertices"), KindCount[2],
				2 * SKKBDriftBoost::BurstFleckCount * (SKKBDriftBoost::BurstFleckSteps + 1));
			TestEqual(TEXT("the tongues' vertices"), KindCount[0],
				2 * (SKKBDriftBoost::BurstLongTongueCount + SKKBDriftBoost::BurstShortTongueCount) * (SKKBDriftBoost::BurstTongueSteps + 1));
		});

		It("is the same mesh every time for the same pose, and a new pose moves it", [this]()
		{
			const double UnitsToCm = 25.0;
			const SKKBDriftBoost::FBurstMeshData First = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 3, 4.0, UnitsToCm);
			const SKKBDriftBoost::FBurstMeshData Second = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 3, 4.0, UnitsToCm);
			const SKKBDriftBoost::FBurstMeshData Later = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 3, 5.0, UnitsToCm);
			TestTrue(TEXT("the same pose gives the same vertices"), First.Positions == Second.Positions);
			TestTrue(TEXT("another frame moves them"), First.Positions != Later.Positions);
		});

		It("leans the aft end with the flame's lean and leaves the nozzle end alone", [this]()
		{
			const double UnitsToCm = 25.0;
			const SKKBDriftBoost::FBurstMeshData Straight = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 2, 8.0, UnitsToCm);
			const SKKBDriftBoost::FBurstMeshData Leaning = SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 2, 8.0, UnitsToCm, FVector2f(0.1f, 0.f));
			TestTrue(TEXT("a lean moves the mesh"), Straight.Positions != Leaning.Positions);
			// Prototype x is UE -Y: a positive X lean moves vertices toward UE -Y, and more so the farther aft they are.
			const FVector Delta = Leaning.Positions.Last() - Straight.Positions.Last();
			TestTrue(TEXT("the shift is along UE -Y only"), Delta.Y < 0.0 && FMath::IsNearlyZero(Delta.X, 1e-4) && FMath::IsNearlyZero(Delta.Z, 1e-4));
		});
	});

	Describe("The central lean", [this]()
	{
		It("is the rolled lean with no bend, and adds the bend's lean", [this]()
		{
			const FSKKBExhaustRoll Roll = SKKBExhaustShape::LifecycleRoll(1.0);
			const FVector2f Rolled = SKKBDriftBoost::CentralLean(FVector2f::ZeroVector, 1.0);
			TestEqual(TEXT("rolled x"), Rolled.X, static_cast<float>(Roll.Pieces[0].LeanX), 1e-6f);
			TestEqual(TEXT("rolled y"), Rolled.Y, static_cast<float>(Roll.Pieces[0].LeanY), 1e-6f);
			const FVector2f Bent = SKKBDriftBoost::CentralLean(FVector2f(10.f, 0.f), 1.0);
			TestTrue(TEXT("a bend to the right leans prototype -x"), Bent.X < Rolled.X);
			TestEqual(TEXT("and leaves y"), Bent.Y, Rolled.Y, 1e-6f);
		});
	});

	Describe("The camera kick and the ripple", [this]()
	{
		const auto BurstAtFrames = [this](const int32 Level, const double AgeFrames)
		{
			return SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(Level, AgeFrames), *Tuning);
		};

		It("are both nothing at level 1, at every age", [this, BurstAtFrames]()
		{
			for (double Age = 0.0; Age < 17.0; Age += 0.5)
			{
				const SKKBDriftBoost::FBurst Burst = BurstAtFrames(1, Age);
				TestEqual(*FString::Printf(TEXT("the kick at frame %.1f"), Age), Burst.Kick, 0.0, 0.0);
				TestEqual(*FString::Printf(TEXT("the ripple at frame %.1f"), Age), Burst.Wave, 0.0, 0.0);
			}
		});

		It("kicks 0.18 m at level 2 and 0.40 m at level 3, both at frame 2", [this, BurstAtFrames]()
		{
			TestEqual(TEXT("level 2 peak"), BurstAtFrames(2, 2.0).Kick, 0.18, 1e-7);
			TestEqual(TEXT("level 3 peak"), BurstAtFrames(3, 2.0).Kick, 0.40, 1e-7);
		});

		It("kicks from 0 on the first frame, peaks at frame 2 and is gone at frame 10, or 7 at level 2", [this, BurstAtFrames]()
		{
			TestEqual(TEXT("level 3, frame 0"), BurstAtFrames(3, 0.0).Kick, 0.0, 0.0);
			TestEqual(TEXT("level 3, frame 1 is half way up"), BurstAtFrames(3, 1.0).Kick, 0.2, 1e-7);
			TestEqual(TEXT("level 3, frame 6 is half way down"), BurstAtFrames(3, 6.0).Kick, 0.2, 1e-7);
			TestEqual(TEXT("level 3, frame 10"), BurstAtFrames(3, 10.0).Kick, 0.0, 1e-12);
			TestEqual(TEXT("level 3, frame 12"), BurstAtFrames(3, 12.0).Kick, 0.0, 0.0);
			TestEqual(TEXT("level 2, frame 4.5 is half way down"), BurstAtFrames(2, 4.5).Kick, 0.09, 1e-7);
			TestEqual(TEXT("level 2, frame 7"), BurstAtFrames(2, 7.0).Kick, 0.0, 1e-12);
			TestEqual(TEXT("level 2, frame 9"), BurstAtFrames(2, 9.0).Kick, 0.0, 0.0);
			TestTrue(TEXT("level 2 is still back at frame 6"), BurstAtFrames(2, 6.0).Kick > 0.0);
		});

		It("ends the kick with a burst that is shorter than 10 frames", [this]()
		{
			Tuning->DriftBoostBurstPeakS = 0.0667f;
			Tuning->DriftBoostBurstDecayS = 0.05f;
			const double DurationFrames = (Tuning->DriftBoostBurstPeakS + Tuning->DriftBoostBurstDecayS) * 60.0;
			const double Age = DurationFrames - 0.5;
			const double Expected = 0.4 * (1.0 - SKKBExhaustMath::Smoothstep(2.0, DurationFrames, Age));
			TestEqual(TEXT("level 3 eases out over the burst's own length"),
				SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(3, Age), *Tuning).Kick, Expected, 1e-7);
			TestTrue(TEXT("and has not ended yet"), Expected > 0.0);
		});

		It("follows the tuning's pullback and refraction", [this, BurstAtFrames]()
		{
			Tuning->DriftBoostCameraPullbackM = 0.2f;
			TestEqual(TEXT("half the pullback"), BurstAtFrames(3, 2.0).Kick, 0.2, 1e-7);
			Tuning->DriftBoostCameraPullbackM = 0.f;
			TestEqual(TEXT("no pullback"), BurstAtFrames(3, 2.0).Kick, 0.0, 0.0);
			Tuning->DriftBoostRefractionPx = 0.f;
			TestEqual(TEXT("no refraction"), BurstAtFrames(3, 5.0).Wave, 0.0, 0.0);
		});

		It("pushes the ripple by the refraction, the level's strength, the ring and what is left of the burst", [this, BurstAtFrames]()
		{
			const SKKBDriftBoost::FBurst Level3 = BurstAtFrames(3, 5.0);
			const double Ring = 4.0 / 9.0;
			TestEqual(TEXT("level 3 frame 5: 2.4 px times the ring's alpha"), Level3.Wave,
				2.4 * FMath::Square(FMath::Sin(UE_DOUBLE_PI * Ring)), 1e-5);
			TestEqual(TEXT("level 2 frame 5 is at the middle of its ring: 45 % of 2.4 px"), BurstAtFrames(2, 5.0).Wave, 2.4 * 0.45, 1e-5);
			TestEqual(TEXT("it is 0 on the first frame, before the ring opens"), BurstAtFrames(3, 0.0).Wave, 0.0, 0.0);
			TestEqual(TEXT("it is 0 once the ring is full grown"), BurstAtFrames(3, 10.0).Wave, 0.0, 0.0);

			Tuning->DriftBoostBurstPeakS = 0.0667f;
			Tuning->DriftBoostBurstDecayS = 0.1167f;
			const SKKBDriftBoost::FBurst Falling = BurstAtFrames(3, 5.0);
			TestTrue(TEXT("a burst that has begun to fall has lost alpha"), Falling.Alpha < 1.0);
			TestEqual(TEXT("and the ripple loses the same share"), Falling.Wave, 2.4 * Falling.RingAlpha * Falling.Alpha, 1e-6);
		});

		It("puts the ring at 1.5 plus 10 arc reaches, times the burst scale, inside the quad's reach", [this, BurstAtFrames]()
		{
			const double Scale = Tuning->DriftBoostBurstScale;
			TestEqual(TEXT("level 3 frame 5"), BurstAtFrames(3, 5.0).WaveRadiusUnits, (1.5 + 1.14 * 10.0 * (4.0 / 9.0)) * Scale, 1e-9);
			for (int32 Level = 1; Level <= 3; ++Level)
			{
				for (double Age = 0.0; Age < 17.0; Age += 0.25)
				{
					const double Radius = BurstAtFrames(Level, Age).WaveRadiusUnits;
					if (Radius > SKKBDriftBoost::MaxWaveRadiusUnits * Scale + 1e-9)
					{
						AddError(FString::Printf(TEXT("level %d frame %.2f: radius %f is past the highest radius"), Level, Age, Radius));
						return;
					}
				}
			}
			TestEqual(TEXT("the highest radius is the full-grown level 3 ring"), 1.5 + 1.14 * 10.0, SKKBDriftBoost::MaxWaveRadiusUnits, 1e-9);
		});
	});

	Describe("On the ship", [this]()
	{
		BeforeEach([this]()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			if (!TestNotNull(TEXT("test world"), World))
			{
				return;
			}
			World->InitializeActorsForPlay(FURL());
			UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
			if (!TestNotNull(TEXT("BP_SKKBShip"), ShipClass))
			{
				return;
			}
			Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
			if (!TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
			{
				return;
			}
			Exhaust = Ship->Exhaust;
			DriftBoost = Ship->DriftBoost;
			if (TestNotNull(TEXT("the exhaust"), Exhaust) && TestNotNull(TEXT("the drift boost component"), DriftBoost))
			{
				Tuning->ModelRadiusM = 2.6f;
				SetShipTuning(Ship, Tuning);
				Ship->DispatchBeginPlay();
				Redraw();
			}
		});

		AfterEach([this]()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
			World = nullptr;
			Ship = nullptr;
			Exhaust = nullptr;
			DriftBoost = nullptr;
		});

		It("has the burst material set", [this]()
		{
			if (DriftBoost)
			{
				TestNotNull(TEXT("M_SKKBDriftBurst, found by the constructor"), DriftBoost->BurstMaterial.Get());
			}
		});

		It("shows nothing without an event, and makes no mesh", [this]()
		{
			if (!DriftBoost)
			{
				return;
			}
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestNull(TEXT("no burst mesh"), DriftBoost->GetBurstMesh());
			TestFalse(TEXT("no burst clock"), DriftBoost->GetBurst().IsSet());
		});

		It("starts on the event, plays its frames after the tint is gone and then hides", [this]()
		{
			if (!DriftBoost || !DriftBoost->BurstMaterial)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(3);
			TestTrue(TEXT("the event starts a burst clock"), DriftBoost->GetBurst().IsSet());
			DriftBoost->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			UProceduralMeshComponent* Mesh = DriftBoost->GetBurstMesh();
			if (!TestNotNull(TEXT("the burst mesh"), Mesh))
			{
				return;
			}
			TestTrue(TEXT("shown on the first frame"), IsBurstShown());
			TestEqual(TEXT("the first frame is the impact pose"), Scalar(SKKBDriftBurstParams::Impact), 1.f, 0.f);
			TestEqual(TEXT("level 3"), Scalar(SKKBDriftBurstParams::Level), 3.f, 0.f);
			TestEqual(TEXT("the first frame has age 0"), Scalar(SKKBDriftBurstParams::AgeFrames), 0.f, 1e-6f);
			const FProcMeshSection* Section = Mesh->GetProcMeshSection(0);
			TestEqual(TEXT("the uploaded vertex count"), Section ? Section->ProcVertexBuffer.Num() : 0, SKKBDriftBoost::BurstVertexCount);

			// The telemetry has no boost running, so the tint's release ends after its 0.1 s fade; the burst goes on.
			DriftBoost->TickComponent(0.05f, LEVELTICK_All, nullptr);
			DriftBoost->TickComponent(0.06f, LEVELTICK_All, nullptr);
			TestFalse(TEXT("the tint's release is gone"), DriftBoost->HasRelease());
			TestTrue(TEXT("the burst is still playing"), IsBurstShown());
			TestEqual(TEXT("past the impact frames"), Scalar(SKKBDriftBurstParams::Impact), 0.f, 0.f);

			DriftBoost->TickComponent(0.2f, LEVELTICK_All, nullptr);
			TestFalse(TEXT("the burst is over after 0.28 s"), IsBurstShown());
			TestFalse(TEXT("its clock is gone"), DriftBoost->GetBurst().IsSet());
		});

		It("sorts in front of every flame piece and sparkle and shares the exhaust's bounds", [this]()
		{
			if (!DriftBoost || !DriftBoost->BurstMaterial)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(1);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			const UProceduralMeshComponent* Mesh = DriftBoost->GetBurstMesh();
			if (!TestNotNull(TEXT("the burst mesh"), Mesh))
			{
				return;
			}
			TestTrue(TEXT("attached to the exhaust's bounds"), Mesh->GetAttachParent() == Exhaust->GetBoundsParent());
			TestTrue(TEXT("uses the parent's bounds"), Mesh->bUseAttachParentBound);
			TestEqual(TEXT("no collision"), static_cast<int32>(Mesh->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::NoCollision));
			TestFalse(TEXT("casts no shadow"), Mesh->CastShadow);
			TestFalse(TEXT("receives no decals"), Mesh->bReceivesDecals);
			for (int32 Index = 0; Index < SKKBExhaustShape::SparkleCount; ++Index)
			{
				const UPrimitiveComponent* Sparkle = Exhaust->GetSparkle(Index);
				TestTrue(*FString::Printf(TEXT("in front of sparkle %d"), Index),
					Sparkle && Mesh->TranslucencySortDistanceOffset < Sparkle->TranslucencySortDistanceOffset);
			}
			for (int32 Index = 0; Index < SKKBExhaustShape::PieceCount; ++Index)
			{
				const UPrimitiveComponent* Piece = Exhaust->GetPiece(Index);
				TestTrue(*FString::Printf(TEXT("in front of piece %d"), Index),
					Piece && Mesh->TranslucencySortDistanceOffset < Piece->TranslucencySortDistanceOffset);
			}
			const USphereComponent* Bounds = Exhaust->GetBoundsParent();
			TestTrue(TEXT("the burst fits the shared sphere"),
				Bounds && SKKBDriftBurstSpecDetail::Reach(SKKBDriftBurstSpecDetail::MeshAt(*Tuning, 3, 10.0,
					SKKBExhaustNozzle::UnitsToCm(2.6f))) <= Bounds->GetUnscaledSphereRadius());
		});

		It("replaces a burst with a new event, which starts at its first frame", [this]()
		{
			if (!DriftBoost || !DriftBoost->BurstMaterial)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(1);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("the old burst has aged"), DriftBoost->GetBurst()->AgeS > 0.0);
			Ship->OnDriftBoost.Broadcast(3);
			TestEqual(TEXT("the new level"), DriftBoost->GetBurst()->Level, 3);
			TestFalse(TEXT("its first frame is still to come"), DriftBoost->GetBurst()->bFirstFrameShown);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestEqual(TEXT("level 3 shows"), Scalar(SKKBDriftBurstParams::Level), 3.f, 0.f);
			TestEqual(TEXT("its first frame is the impact pose"), Scalar(SKKBDriftBurstParams::Impact), 1.f, 0.f);
		});

		It("ends the burst on the warp and on a relocation, and ignores events during the warp", [this]()
		{
			if (!DriftBoost || !DriftBoost->BurstMaterial)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(2);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("playing"), IsBurstShown());
			Redraw(1.f);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestFalse(TEXT("the warp hides the burst"), IsBurstShown());
			TestFalse(TEXT("the warp drops its clock"), DriftBoost->GetBurst().IsSet());
			Ship->OnDriftBoost.Broadcast(2);
			TestFalse(TEXT("an event during the warp starts no burst"), DriftBoost->GetBurst().IsSet());

			Redraw();
			Ship->OnDriftBoost.Broadcast(3);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("playing again"), IsBurstShown());
			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
			TestFalse(TEXT("a relocation hides the burst"), IsBurstShown());
			TestFalse(TEXT("a relocation drops its clock"), DriftBoost->GetBurst().IsSet());
		});

		It("holds a burst at a frame for captures and drops it at the end of the hold", [this]()
		{
			if (!DriftBoost || !DriftBoost->BurstMaterial)
			{
				return;
			}
			DriftBoost->SetHold(3, 1.0);
			TestTrue(TEXT("shown at once"), IsBurstShown());
			TestEqual(TEXT("level 3 frame 1 is the faceted pose"), Scalar(SKKBDriftBurstParams::Impact), 2.f, 0.f);
			DriftBoost->TickComponent(1.f, LEVELTICK_All, nullptr);
			Ship->OnDriftBoost.Broadcast(1);
			TestEqual(TEXT("the hold keeps its age and ignores events"), Scalar(SKKBDriftBurstParams::AgeFrames), 1.f, 1e-4f);
			DriftBoost->SetHold(1, 10.0);
			TestEqual(TEXT("frame 10 is not an impact pose"), Scalar(SKKBDriftBurstParams::Impact), 0.f, 0.f);
			DriftBoost->SetHold(2, 17.01);
			TestFalse(TEXT("frame 17 is over"), IsBurstShown());
			DriftBoost->SetHold(2, 6.0);
			TestTrue(TEXT("shown again"), IsBurstShown());
			DriftBoost->ClearHold();
			TestFalse(TEXT("the end of the hold hides it"), IsBurstShown());
		});

		It("moves the ship's camera back along its view axis by the kick, and returns it at the end of a hold", [this]()
		{
			UCameraComponent* Camera = ShipCamera();
			if (!DriftBoost || !TestNotNull(TEXT("the ship's camera"), Camera))
			{
				return;
			}
			const FVector BaseLocation = Camera->GetComponentLocation();
			const FVector BaseRelative = Camera->GetRelativeLocation();
			TestEqual(TEXT("the component keeps the BeginPlay location"),
				DriftBoost->GetCameraBaseRelativeLocation().X, BaseRelative.X, 0.0);
			TestTrue(TEXT("the pullback moves this camera"), DriftBoost->GetPullbackCamera() == Camera);

			const auto BackCm = [Camera, BaseLocation]()
			{
				return -FVector::DotProduct(Camera->GetComponentLocation() - BaseLocation, Camera->GetForwardVector());
			};
			DriftBoost->SetHold(3, 2.0);
			TestEqual(TEXT("level 3 frame 2 is 40 cm back"), BackCm(), 40.0, 0.01);
			TestEqual(TEXT("and only along the view axis"), (Camera->GetComponentLocation() - BaseLocation).Size(), 40.0, 0.01);
			DriftBoost->SetHold(2, 2.0);
			TestEqual(TEXT("level 2 frame 2 is 18 cm back"), BackCm(), 18.0, 0.01);
			DriftBoost->SetHold(1, 2.0);
			TestEqual(TEXT("level 1 does not move it"), BackCm(), 0.0, 0.01);
			DriftBoost->SetHold(3, 6.0);
			TestEqual(TEXT("level 3 frame 6 is half way back"), BackCm(), 20.0, 0.01);
			DriftBoost->SetHold(3, 17.01);
			TestEqual(TEXT("a burst that is over is back"), BackCm(), 0.0, 0.01);
			DriftBoost->SetHold(3, 2.0);
			DriftBoost->ClearHold();
			TestTrue(TEXT("the end of the hold gives the BeginPlay location back"), Camera->GetRelativeLocation().Equals(BaseRelative, 1e-6));
		});

		It("returns the camera at the end of the burst, on the warp, on a relocation, on a new event and at EndPlay", [this]()
		{
			UCameraComponent* Camera = ShipCamera();
			if (!DriftBoost || !TestNotNull(TEXT("the ship's camera"), Camera))
			{
				return;
			}
			const FVector BaseRelative = Camera->GetRelativeLocation();
			const auto IsBack = [Camera, BaseRelative]() { return Camera->GetRelativeLocation().Equals(BaseRelative, 1e-6); };
			const auto IsPulled = [Camera, BaseRelative]() { return Camera->GetRelativeLocation().X < BaseRelative.X - 1e-3; };

			PlayBurstFrames(3, 3);
			TestTrue(TEXT("pulled back while it plays"), IsPulled());
			DriftBoost->TickComponent(0.3f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("back when the burst's clock ends"), IsBack());

			PlayBurstFrames(3, 3);
			TestTrue(TEXT("pulled back again"), IsPulled());
			Redraw(1.f);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("back on the warp"), IsBack());
			Redraw();

			PlayBurstFrames(3, 3);
			TestTrue(TEXT("pulled back a third time"), IsPulled());
			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
			TestTrue(TEXT("back on a relocation, before the next tick"), IsBack());

			PlayBurstFrames(3, 3);
			TestTrue(TEXT("pulled back a fourth time"), IsPulled());
			Ship->OnDriftBoost.Broadcast(2);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("back on a replaced event, whose first frame has no kick"), IsBack());

			PlayBurstFrames(3, 3);
			TestTrue(TEXT("pulled back a fifth time"), IsPulled());
			DriftBoost->EndPlay(EEndPlayReason::Destroyed);
			TestTrue(TEXT("back at EndPlay"), IsBack());
		});

		It("moves the camera by no more than the kick: no field of view change", [this]()
		{
			UCameraComponent* Camera = ShipCamera();
			if (!DriftBoost || !TestNotNull(TEXT("the ship's camera"), Camera))
			{
				return;
			}
			const float BaseFov = Camera->FieldOfView;
			const FRotator BaseRotation = Camera->GetComponentRotation();
			DriftBoost->SetHold(3, 2.0);
			TestEqual(TEXT("the field of view"), Camera->FieldOfView, BaseFov, 0.f);
			TestTrue(TEXT("the view direction"), Camera->GetComponentRotation().Equals(BaseRotation, 1e-3f));
			DriftBoost->ClearHold();
		});

		It("has the ripple material set", [this]()
		{
			if (DriftBoost)
			{
				TestNotNull(TEXT("M_SKKBDriftWave, found by the constructor"), DriftBoost->WaveMaterial.Get());
			}
		});

		It("shows a ripple quad at the nozzle exit with the ring's radius and push", [this]()
		{
			if (!DriftBoost || !DriftBoost->WaveMaterial)
			{
				return;
			}
			DriftBoost->SetHold(3, 5.0);
			const UMaterialBillboardComponent* Wave = DriftBoost->GetWaveBillboard();
			if (!TestNotNull(TEXT("the ripple quad"), Wave))
			{
				return;
			}
			TestTrue(TEXT("shown"), IsWaveShown());
			TestTrue(TEXT("attached to the exhaust's bounds"), Wave->GetAttachParent() == Exhaust->GetBoundsParent());
			TestTrue(TEXT("uses the parent's bounds"), Wave->bUseAttachParentBound);
			TestTrue(TEXT("at the nozzle exit"), Wave->GetRelativeLocation().IsNearlyZero(1e-4));
			TestEqual(TEXT("no collision"), static_cast<int32>(Wave->GetCollisionEnabled()), static_cast<int32>(ECollisionEnabled::NoCollision));
			TestFalse(TEXT("casts no shadow"), Wave->CastShadow);

			const SKKBDriftBoost::FBurst Burst = SKKBDriftBoost::BurstAt(SKKBDriftBurstSpecDetail::ReleaseAtFrames(3, 5.0), *Tuning);
			const float UnitsToCm = Exhaust->GetUnitsToCm();
			TestEqual(TEXT("the push"), WaveScalar(SKKBDriftWaveParams::PushPx), static_cast<float>(Burst.Wave), 1e-4f);
			TestEqual(TEXT("the radius"), WaveScalar(SKKBDriftWaveParams::RadiusCm), static_cast<float>(Burst.WaveRadiusUnits * UnitsToCm), 1e-3f);

			const float HalfCm = WaveScalar(SKKBDriftWaveParams::HalfExtentCm);
			TestEqual(TEXT("the quad's half size is the material's half size"), Wave->Elements[0].BaseSizeX, HalfCm, 1e-3f);
			TestEqual(TEXT("and square"), Wave->Elements[0].BaseSizeY, HalfCm, 1e-3f);
			const double WidestRingCm = SKKBDriftBoost::MaxWaveRadiusUnits * Tuning->DriftBoostBurstScale * UnitsToCm;
			TestTrue(TEXT("the quad holds the widest ring and its band (a 24 % band, and the quad edge beyond it)"), HalfCm >= 1.24 * WidestRingCm);
		});

		It("hides the ripple at level 1, on the first frame, with no refraction, and when the hold ends", [this]()
		{
			if (!DriftBoost || !DriftBoost->WaveMaterial)
			{
				return;
			}
			DriftBoost->SetHold(3, 5.0);
			TestTrue(TEXT("shown at level 3 frame 5"), IsWaveShown());
			DriftBoost->SetHold(1, 5.0);
			TestFalse(TEXT("level 1 has no ripple"), IsWaveShown());
			DriftBoost->SetHold(3, 0.0);
			TestFalse(TEXT("the first frame has no ripple yet"), IsWaveShown());
			DriftBoost->SetHold(3, 10.0);
			TestFalse(TEXT("the grown ring has no ripple left"), IsWaveShown());
			Tuning->DriftBoostRefractionPx = 0.f;
			DriftBoost->SetHold(3, 5.0);
			TestFalse(TEXT("no refraction, no ripple"), IsWaveShown());
			Tuning->DriftBoostRefractionPx = 2.4f;
			DriftBoost->SetHold(3, 5.0);
			TestTrue(TEXT("shown again"), IsWaveShown());
			DriftBoost->ClearHold();
			TestFalse(TEXT("the end of the hold hides it"), IsWaveShown());
		});

		It("hides the ripple on the warp and on a relocation", [this]()
		{
			if (!DriftBoost || !DriftBoost->WaveMaterial)
			{
				return;
			}
			PlayBurstFrames(3, 4);
			TestTrue(TEXT("shown while it plays"), IsWaveShown());
			Redraw(1.f);
			DriftBoost->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
			TestFalse(TEXT("hidden on the warp"), IsWaveShown());
			Redraw();
			PlayBurstFrames(3, 4);
			TestTrue(TEXT("shown again"), IsWaveShown());
			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
			TestFalse(TEXT("hidden on a relocation"), IsWaveShown());
		});
	});

#if WITH_EDITOR
	Describe("The burst material", [this]()
	{
		It("is a translucent, unlit, two-sided material that calls the burst function and reads every parameter", [this]()
		{
			UMaterial* Material = LoadObject<UMaterial>(nullptr, TEXT("/Game/FX/Exhaust/M_SKKBDriftBurst.M_SKKBDriftBurst"));
			if (!TestNotNull(TEXT("M_SKKBDriftBurst loads"), Material))
			{
				return;
			}
			TestTrue(TEXT("unlit"), Material->GetShadingModels().HasShadingModel(MSM_Unlit));
			TestEqual(TEXT("translucent"), static_cast<int32>(Material->GetBlendMode()), static_cast<int32>(BLEND_Translucent));
			TestTrue(TEXT("two-sided"), Material->IsTwoSided());
			TestFalse(TEXT("depth test stays on"), Material->bDisableDepthTest);

			UMaterial* Flame = LoadObject<UMaterial>(nullptr, TEXT("/Game/FX/Exhaust/M_SKKBExhaustFlame.M_SKKBExhaustFlame"));
			if (TestNotNull(TEXT("M_SKKBExhaustFlame loads"), Flame))
			{
				TestEqual(TEXT("the flame's translucency pass"), static_cast<int32>(Material->TranslucencyPass.GetValue()),
					static_cast<int32>(Flame->TranslucencyPass.GetValue()));
				TestEqual(TEXT("the flame's responsive AA"), Material->bEnableResponsiveAA != 0, Flame->bEnableResponsiveAA != 0);
				TestEqual(TEXT("the flame's fogging"), Material->bUseTranslucencyVertexFog != 0, Flame->bUseTranslucencyVertexFog != 0);
			}

			TArray<UMaterialExpressionCustom*> Customs;
			for (UMaterialExpression* Expression : Material->GetExpressions())
			{
				if (UMaterialExpressionCustom* Custom = Cast<UMaterialExpressionCustom>(Expression))
				{
					Customs.Add(Custom);
				}
			}
			if (!TestEqual(TEXT("one Custom node"), Customs.Num(), 1))
			{
				return;
			}
			const UMaterialExpressionCustom* Custom = Customs[0];
			TestTrue(TEXT("includes the burst file"), Custom->IncludeFilePaths.Contains(TEXT("/Project/SKKBDriftBurst.ush")));
			TestTrue(TEXT("calls the burst function"), Custom->Code.Contains(TEXT("SKKBDriftBurst(")));
			TestTrue(TEXT("applies the display match"), Custom->Code.Contains(TEXT("SKKBExhaustDisplayMatch(")));

			const auto InputOf = [Custom](const TCHAR* Name) -> const FCustomInput*
			{
				return Custom->Inputs.FindByPredicate([Name](const FCustomInput& Input) { return Input.InputName == FName(Name); });
			};
			const FName Scalars[] = { SKKBDriftBurstParams::AgeFrames, SKKBDriftBurstParams::Tier, SKKBDriftBurstParams::Level,
				SKKBDriftBurstParams::Impact, SKKBDriftBurstParams::Accent, SKKBDriftBurstParams::Flash, SKKBDriftBurstParams::Alpha,
				SKKBDriftBurstParams::RingAlpha, SKKBDriftBurstParams::Tear, SKKBDriftBurstParams::Fragments,
				SKKBDriftBurstParams::Erosion, SKKBDriftBurstParams::RimNoise, SKKBDriftBurstParams::RimDepth,
				SKKBDriftBurstParams::RedRoot, SKKBDriftBurstParams::RainbowStart, SKKBDriftBurstParams::WarpSaturation };
			for (const FName& Name : Scalars)
			{
				const FCustomInput* Input = InputOf(*Name.ToString());
				const UMaterialExpressionScalarParameter* Parameter =
					Input ? Cast<UMaterialExpressionScalarParameter>(Input->Input.Expression) : nullptr;
				TestTrue(*FString::Printf(TEXT("%s reads the scalar parameter of that name"), *Name.ToString()),
					Parameter && Parameter->ParameterName == Name);
			}
			for (const FName& Name : { SKKBDriftBurstParams::Body, SKKBDriftBurstParams::Edge, SKKBDriftBurstParams::Red })
			{
				const FCustomInput* Input = InputOf(*Name.ToString());
				const UMaterialExpressionVectorParameter* Parameter =
					Input ? Cast<UMaterialExpressionVectorParameter>(Input->Input.Expression) : nullptr;
				TestTrue(*FString::Printf(TEXT("%s reads the vector parameter of that name"), *Name.ToString()),
					Parameter && Parameter->ParameterName == Name);
			}

			struct FUvInput { const TCHAR* Name; int32 UvIndex; int32 Channel; };
			const FUvInput UvInputs[] = { { TEXT("U"), 0, 0 }, { TEXT("SignedV"), 0, 1 }, { TEXT("Kind"), 1, 0 },
				{ TEXT("Phase"), 1, 1 }, { TEXT("PositionHue"), 2, 0 } };
			for (const FUvInput& Row : UvInputs)
			{
				const FCustomInput* Input = InputOf(Row.Name);
				const UMaterialExpressionComponentMask* Mask =
					Input ? Cast<UMaterialExpressionComponentMask>(Input->Input.Expression) : nullptr;
				const UMaterialExpressionTextureCoordinate* Coordinates =
					Mask ? Cast<UMaterialExpressionTextureCoordinate>(Mask->Input.Expression) : nullptr;
				const bool bChannelKept = Mask && (Row.Channel == 0 ? Mask->R != 0 && Mask->G == 0 : Mask->G != 0 && Mask->R == 0);
				TestTrue(*FString::Printf(TEXT("%s reads UV%d channel %d"), Row.Name, Row.UvIndex, Row.Channel),
					bChannelKept && Coordinates && Coordinates->CoordinateIndex == Row.UvIndex);
			}

			const FExpressionInput* Emissive = Material->GetExpressionInputForProperty(MP_EmissiveColor);
			const UMaterialExpressionEyeAdaptationInverse* Eye = Emissive
				? Cast<UMaterialExpressionEyeAdaptationInverse>(Emissive->Expression) : nullptr;
			const UMaterialExpressionComponentMask* Rgb = Eye ? Cast<UMaterialExpressionComponentMask>(Eye->LightValueInput.Expression) : nullptr;
			TestTrue(TEXT("the emissive is the Custom node's RGB through the eye adaptation inverse"),
				Rgb && Rgb->R != 0 && Rgb->G != 0 && Rgb->B != 0 && Rgb->A == 0 && Rgb->Input.Expression == Custom);
			const FExpressionInput* Opacity = Material->GetExpressionInputForProperty(MP_Opacity);
			const UMaterialExpressionComponentMask* Alpha = Opacity ? Cast<UMaterialExpressionComponentMask>(Opacity->Expression) : nullptr;
			TestTrue(TEXT("the opacity is the Custom node's A"),
				Alpha && Alpha->A != 0 && Alpha->R == 0 && Alpha->G == 0 && Alpha->B == 0 && Alpha->Input.Expression == Custom);
		});
	});

	Describe("The ripple material", [this]()
	{
		It("is a translucent, unlit, two-sided 2D Offset refraction with opacity 0, fed by the ripple function and its parameters", [this]()
		{
			UMaterial* Material = LoadObject<UMaterial>(nullptr, TEXT("/Game/FX/Exhaust/M_SKKBDriftWave.M_SKKBDriftWave"));
			if (!TestNotNull(TEXT("M_SKKBDriftWave loads"), Material))
			{
				return;
			}
			TestTrue(TEXT("unlit"), Material->GetShadingModels().HasShadingModel(MSM_Unlit));
			TestEqual(TEXT("translucent"), static_cast<int32>(Material->GetBlendMode()), static_cast<int32>(BLEND_Translucent));
			TestTrue(TEXT("two-sided"), Material->IsTwoSided());
			TestEqual(TEXT("2D Offset"), static_cast<int32>(Material->RefractionMethod.GetValue()), static_cast<int32>(RM_2DOffset));

			const FExpressionInput* Opacity = Material->GetExpressionInputForProperty(MP_Opacity);
			const UMaterialExpressionConstant* Zero = Opacity ? Cast<UMaterialExpressionConstant>(Opacity->Expression) : nullptr;
			TestTrue(TEXT("opacity is the constant 0"), Zero && Zero->R == 0.f);

			const FExpressionInput* Refraction = Material->GetExpressionInputForProperty(MP_Refraction);
			const UMaterialExpressionCustom* Custom = Refraction ? Cast<UMaterialExpressionCustom>(Refraction->Expression) : nullptr;
			if (!TestNotNull(TEXT("the refraction is a Custom node"), Custom))
			{
				return;
			}
			TestTrue(TEXT("includes the ripple file"), Custom->IncludeFilePaths.Contains(TEXT("/Project/SKKBDriftWave.ush")));
			TestTrue(TEXT("calls the ripple function"), Custom->Code.Contains(TEXT("SKKBDriftWaveOffset(")));
			TestEqual(TEXT("it returns a 2D offset"), static_cast<int32>(Custom->OutputType.GetValue()), static_cast<int32>(CMOT_Float2));

			const auto InputOf = [Custom](const TCHAR* Name) -> const FCustomInput*
			{
				return Custom->Inputs.FindByPredicate([Name](const FCustomInput& Input) { return Input.InputName == FName(Name); });
			};
			for (const FName& Name : { SKKBDriftWaveParams::HalfExtentCm, SKKBDriftWaveParams::RadiusCm, SKKBDriftWaveParams::PushPx })
			{
				const FCustomInput* Input = InputOf(*Name.ToString());
				const UMaterialExpressionScalarParameter* Parameter =
					Input ? Cast<UMaterialExpressionScalarParameter>(Input->Input.Expression) : nullptr;
				TestTrue(*FString::Printf(TEXT("%s reads the scalar parameter of that name"), *Name.ToString()),
					Parameter && Parameter->ParameterName == Name);
			}
			const FCustomInput* UvInput = InputOf(TEXT("UV"));
			const UMaterialExpressionTextureCoordinate* Coordinates =
				UvInput ? Cast<UMaterialExpressionTextureCoordinate>(UvInput->Input.Expression) : nullptr;
			TestTrue(TEXT("UV reads texture coordinate 0"), Coordinates && Coordinates->CoordinateIndex == 0);
		});
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS

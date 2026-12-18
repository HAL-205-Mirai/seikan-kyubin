#include "Misc/AutomationTest.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Progression/SKKBRewardFx.h"
#include "Ship/DriftCharge/SKKBDriftCharge.h"
#include "Ship/DriftCharge/SKKBDriftChargeComponent.h"
#include "Ship/DriftCharge/SKKBDriftShards.h"
#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/Exhaust/SKKBExhaustMath.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBDriftChargeSpecDetail
{
	using SKKBDriftCharge::EDriftColour;
	using SKKBDriftCharge::FExplosion;
	using SKKBDriftCharge::FInput;
	using SKKBDriftCharge::FState;

	constexpr double FrameS = 1.0 / SKKBDriftCharge::PrototypeFramesPerSecond;

	/** Drift charge fractions that sit in the middle of each level. */
	constexpr float InLevel1 = 0.40f;
	constexpr float InLevel2 = 0.70f;
	constexpr float InLevel3 = 1.00f;

	FInput Charging(const float DriftCharge)
	{
		FInput Input;
		Input.DriftCharge = DriftCharge;
		Input.bDrifting = true;
		return Input;
	}

	FInput Stopped(const float DriftCharge)
	{
		FInput Input = Charging(DriftCharge);
		Input.bDrifting = false;
		return Input;
	}

	FInput Released(const float DriftChargeAfter, const int32 Level)
	{
		FInput Input = Charging(DriftChargeAfter);
		Input.ReleaseLevel = Level;
		return Input;
	}

	void Run(FState& State, const FInput& Input, const int32 Frames, const double DeltaSeconds = FrameS)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			SKKBDriftCharge::Advance(State, Input, DeltaSeconds);
		}
	}

	/** A layer that has been charging a while at DriftCharge: full alpha, no explosion. */
	FState Primed(const float DriftCharge)
	{
		FState State;
		Run(State, Charging(DriftCharge), 12);
		return State;
	}

	double ExplosionAgeFrames(const FState& State)
	{
		return State.Explosion.IsSet() ? State.Explosion->AgeS * SKKBDriftCharge::PrototypeFramesPerSecond : -1.0;
	}

	bool ColoursNear(const FLinearColor& A, const FLinearColor& B)
	{
		return FMath::IsNearlyEqual(A.R, B.R, 1e-5f) && FMath::IsNearlyEqual(A.G, B.G, 1e-5f)
			&& FMath::IsNearlyEqual(A.B, B.B, 1e-5f);
	}

	struct FFlashRun
	{
		/** The rendered frames, counted from 0, on which the hull flashed, and how strongly. */
		TArray<int32> PulseFrames;
		TArray<float> Strengths;
	};

	/** Charges at level 1 for FrameCount rendered frames of 1 / FramesPerSecond s and notes every frame that flashes. */
	FFlashRun RunHullFlash(const USKKBShipTuning& Tuning, const int32 FramesPerSecond, const int32 FrameCount)
	{
		FState State;
		TOptional<int32> LastPeriod;
		FFlashRun Run;
		for (int32 Frame = 0; Frame < FrameCount; ++Frame)
		{
			SKKBDriftCharge::Advance(State, Charging(InLevel1), 1.0 / FramesPerSecond);
			const SKKBDriftCharge::FHullFlash Flash = SKKBDriftCharge::HullFlashAt(SKKBDriftCharge::ShellAt(State), LastPeriod, Tuning);
			LastPeriod = Flash.Period;
			if (Flash.Strength > 0.f)
			{
				Run.PulseFrames.Add(Frame);
				Run.Strengths.Add(Flash.Strength);
			}
		}
		return Run;
	}

	/** The pose of a level up explosion of Level at Frame (60 fps frames), with the tuning's strength unless one is given. */
	SKKBDriftCharge::FExplosionPose PoseAt(const int32 Level, const double Frame, const float Strength = 0.85f)
	{
		USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
		Numbers->DriftChargeExplosionStrength = Strength;
		FExplosion Explosion;
		Explosion.Level = Level;
		Explosion.AgeS = Frame / SKKBDriftCharge::PrototypeFramesPerSecond;
		return SKKBDriftCharge::ExplosionAt(Explosion, *Numbers);
	}

	/** The windward side of a ship that points along +X (its right is +Y), seen by a camera with this yaw and pitch. */
	float SideSeenBy(const float DriftSlide, const double CameraYawDeg = 0.0, const double CameraPitchDeg = 0.0)
	{
		const FVector CameraRight = FRotationMatrix(FRotator(CameraPitchDeg, CameraYawDeg, 0.0)).GetUnitAxis(EAxis::Y);
		return SKKBDriftCharge::WindwardSideOf(DriftSlide, FVector::RightVector, CameraRight);
	}
}

BEGIN_DEFINE_SPEC(FSKKBDriftChargeSpec, "SKKB.Ship.DriftCharge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBShipTuning* Tuning = nullptr;
	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBDriftChargeComponent* DriftCharge = nullptr;

	UMaterialInstanceDynamic* ShellMid() const
	{
		const UProceduralMeshComponent* Mesh = DriftCharge ? DriftCharge->GetShellMesh() : nullptr;
		return Mesh ? Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)) : nullptr;
	}

	float Scalar(const FName Name) const
	{
		UMaterialInstanceDynamic* Mid = ShellMid();
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	FLinearColor Vector(const FName Name) const
	{
		UMaterialInstanceDynamic* Mid = ShellMid();
		return Mid ? Mid->K2_GetVectorParameterValue(Name) : FLinearColor(-1.f, -1.f, -1.f, -1.f);
	}

	bool IsShellVisible() const
	{
		const UProceduralMeshComponent* Mesh = DriftCharge ? DriftCharge->GetShellMesh() : nullptr;
		return Mesh && Mesh->IsVisible();
	}

	UMaterialInstanceDynamic* ExplosionMid() const
	{
		const UProceduralMeshComponent* Mesh = DriftCharge ? DriftCharge->GetExplosionMesh() : nullptr;
		return Mesh ? Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0)) : nullptr;
	}

	float ExplosionScalar(const FName Name) const
	{
		UMaterialInstanceDynamic* Mid = ExplosionMid();
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	FLinearColor ExplosionVector(const FName Name) const
	{
		UMaterialInstanceDynamic* Mid = ExplosionMid();
		return Mid ? Mid->K2_GetVectorParameterValue(Name) : FLinearColor(-1.f, -1.f, -1.f, -1.f);
	}

	bool IsExplosionVisible() const
	{
		const UProceduralMeshComponent* Mesh = DriftCharge ? DriftCharge->GetExplosionMesh() : nullptr;
		return Mesh && Mesh->IsVisible();
	}

	bool IsStrokeVisible() const
	{
		const UProceduralMeshComponent* Mesh = DriftCharge ? DriftCharge->GetStrokeMesh() : nullptr;
		return Mesh && Mesh->IsVisible();
	}

	const FProcMeshSection* StrokeSection() const
	{
		UProceduralMeshComponent* Mesh = DriftCharge ? DriftCharge->GetStrokeMesh() : nullptr;
		return Mesh ? Mesh->GetProcMeshSection(0) : nullptr;
	}

	/** The strokes with light in them: the vertex buffer is padded to the most a frame draws, with vertices that have no alpha. */
	int32 LitStrokeVertices() const
	{
		const FProcMeshSection* Section = StrokeSection();
		int32 Lit = 0;
		for (int32 Index = 0; Section && Index < Section->ProcVertexBuffer.Num(); ++Index)
		{
			Lit += Section->ProcVertexBuffer[Index].Position.IsNearlyZero(1e-9) ? 0 : 1;
		}
		return Lit;
	}

	/** One value of a hull part's custom primitive data; 0 where the primitive has none, as the shader reads it. */
	float PartData(const ESKKBShipPart Part, const int32 Index) const
	{
		const UStaticMeshComponent* Component = Ship ? Ship->GetPartComponent(Part) : nullptr;
		if (!Component)
		{
			return -1.f;
		}
		const TArray<float>& Data = Component->GetCustomPrimitiveData().Data;
		return Data.IsValidIndex(Index) ? Data[Index] : 0.f;
	}

	FLinearColor PartColour(const ESKKBShipPart Part) const
	{
		const int32 First = SKKBRewardFx::HullFlashColourDataIndex;
		return FLinearColor(PartData(Part, First), PartData(Part, First + 1), PartData(Part, First + 2));
	}

	/** Checks the flash of all five parts, and their colour when Flash is above 0. */
	void CheckEveryPart(const TCHAR* Label, const float Flash, const FLinearColor& Colour)
	{
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
		{
			const ESKKBShipPart Part = static_cast<ESKKBShipPart>(Index);
			TestEqual(*FString::Printf(TEXT("%s: part %d flash"), Label, Index), PartData(Part, SKKBRewardFx::HullFlashDataIndex), Flash, 1e-5f);
			if (Flash > 0.f)
			{
				TestTrue(*FString::Printf(TEXT("%s: part %d colour"), Label, Index), PartColour(Part).Equals(Colour, 1e-5f));
			}
		}
	}

	/** The explosion's colour as the rules name it, for the tables. */
	void CheckExplosionColour(const int32 Level, const bool bRelease, const SKKBDriftChargeSpecDetail::EDriftColour Expected,
		const TCHAR* Label)
	{
		SKKBDriftChargeSpecDetail::FExplosion Explosion;
		Explosion.Level = Level;
		Explosion.bRelease = bRelease;
		TestEqual(Label, static_cast<int32>(SKKBDriftCharge::ExplosionColourOf(Explosion)), static_cast<int32>(Expected));
	}

END_DEFINE_SPEC(FSKKBDriftChargeSpec)

void FSKKBDriftChargeSpec::Define()
{
	using namespace SKKBDriftChargeSpecDetail;

	Describe("The level and the colours", [this]()
	{
		It("follows the HUD's rule: floor(charge * 3 + 1e-4), 0 to 3", [this]()
		{
			const TPair<float, int32> Rows[] = {
				{ -0.2f, 0 }, { 0.f, 0 }, { 0.32f, 0 }, { 1.f / 3.f, 1 }, { 0.5f, 1 }, { 2.f / 3.f, 2 }, { 0.99f, 2 },
				{ 1.f, 3 }, { 1.5f, 3 } };
			for (const TPair<float, int32>& Row : Rows)
			{
				TestEqual(*FString::Printf(TEXT("charge %.4f"), Row.Key), SKKBDriftCharge::LevelOf(Row.Key), Row.Value);
			}
		});

		It("colours the level being charged: blue, yellow, red, rainbow", [this]()
		{
			TestEqual(TEXT("level 0"), static_cast<int32>(SKKBDriftCharge::ChargeColourOf(0)), static_cast<int32>(EDriftColour::Blue));
			TestEqual(TEXT("level 1"), static_cast<int32>(SKKBDriftCharge::ChargeColourOf(1)), static_cast<int32>(EDriftColour::Yellow));
			TestEqual(TEXT("level 2"), static_cast<int32>(SKKBDriftCharge::ChargeColourOf(2)), static_cast<int32>(EDriftColour::Red));
			TestEqual(TEXT("level 3"), static_cast<int32>(SKKBDriftCharge::ChargeColourOf(3)), static_cast<int32>(EDriftColour::Rainbow));
		});

		It("colours an explosion by the one rule: a level 3 release is the rainbow, the rest are blue, yellow, red", [this]()
		{
			CheckExplosionColour(1, false, EDriftColour::Blue, TEXT("level up 0 to 1"));
			CheckExplosionColour(2, false, EDriftColour::Yellow, TEXT("level up 1 to 2"));
			CheckExplosionColour(3, false, EDriftColour::Red, TEXT("level up 2 to 3"));
			CheckExplosionColour(1, true, EDriftColour::Blue, TEXT("release 1"));
			CheckExplosionColour(2, true, EDriftColour::Yellow, TEXT("release 2"));
			CheckExplosionColour(3, true, EDriftColour::Rainbow, TEXT("release 3"));
		});

		It("takes the colours from the tuning, and white for the rainbow", [this]()
		{
			const USKKBShipTuning* Tuning = NewObject<USKKBShipTuning>();
			TestTrue(TEXT("blue"), ColoursNear(SKKBDriftCharge::TintOf(EDriftColour::Blue, *Tuning), Tuning->DriftChargeBlueColour));
			TestTrue(TEXT("yellow"), ColoursNear(SKKBDriftCharge::TintOf(EDriftColour::Yellow, *Tuning), Tuning->DriftChargeYellowColour));
			TestTrue(TEXT("red"), ColoursNear(SKKBDriftCharge::TintOf(EDriftColour::Red, *Tuning), Tuning->DriftChargeRedColour));
			TestTrue(TEXT("rainbow"), ColoursNear(SKKBDriftCharge::TintOf(EDriftColour::Rainbow, *Tuning), FLinearColor::White));
		});
	});

	Describe("The charge layer", [this]()
	{
		It("rises to 1 over 0.1 s while the ship drifts, and shows the colour of the current level", [this]()
		{
			FState State;
			Run(State, Charging(InLevel2), 1);
			TestEqual(TEXT("one frame in"), State.Alpha, 1.f / 6.f, 1e-4f);
			Run(State, Charging(InLevel2), 5);
			TestEqual(TEXT("0.1 s in"), State.Alpha, 1.f, 1e-4f);
			TestEqual(TEXT("colour level"), State.ColourLevel, 2);
		});

		It("falls to 0 over 0.1 s when the slip pauses it, also at full charge", [this]()
		{
			for (const float DriftCharge : { InLevel1, InLevel3 })
			{
				FState State = Primed(DriftCharge);
				FInput Slipping = Charging(DriftCharge);
				Slipping.bDrifting = false;
				Run(State, Slipping, 3);
				TestEqual(*FString::Printf(TEXT("charge %.2f: halfway"), DriftCharge), State.Alpha, 0.5f, 1e-3f);
				Run(State, Slipping, 3);
				TestEqual(*FString::Printf(TEXT("charge %.2f: gone"), DriftCharge), State.Alpha, 0.f, 1e-5f);
				TestFalse(*FString::Printf(TEXT("charge %.2f: no explosion"), DriftCharge), State.Explosion.IsSet());
			}
		});

		It("is active exactly while bDrifting: it shows with no other input and falls when bDrifting ends", [this]()
		{
			FInput DriftingOnly;
			DriftingOnly.bDrifting = true;
			FState State;
			Run(State, DriftingOnly, 6);
			TestEqual(TEXT("the layer is fully on"), State.Alpha, 1.f, 1e-4f);
			TestEqual(TEXT("the sphere shows"), SKKBDriftCharge::ShellAt(State).Gain, 1.f, 1e-4f);
			Run(State, FInput(), 6);
			TestEqual(TEXT("the layer is gone without bDrifting"), State.Alpha, 0.f, 1e-5f);
		});

		It("resumes in the colour of the current level and plays no explosion", [this]()
		{
			FState State = Primed(InLevel1);
			// The level rose while the layer was paused: that is not a level up on the way back.
			Run(State, Stopped(InLevel2), 6);
			Run(State, Charging(InLevel2), 1);
			TestFalse(TEXT("no explosion on the first frame back"), State.Explosion.IsSet());
			Run(State, Charging(InLevel2), 5);
			TestFalse(TEXT("no explosion while it rises"), State.Explosion.IsSet());
			TestEqual(TEXT("alpha is back"), State.Alpha, 1.f, 1e-4f);
			TestEqual(TEXT("colour level is the current level"), State.ColourLevel, 2);
			TestEqual(TEXT("colour is red"), static_cast<int32>(SKKBDriftCharge::ShellAt(State).Colour), static_cast<int32>(EDriftColour::Red));
		});

		It("keeps the colour it had while it fades out", [this]()
		{
			FState State = Primed(InLevel2);
			FInput Cancelled;
			Run(State, Cancelled, 3);
			TestEqual(TEXT("the drift was cancelled and the level fell to 0: the colour level stays"), State.ColourLevel, 2);
			TestFalse(TEXT("a level that drops is no event"), State.Explosion.IsSet());
		});

		It("only fades, without an explosion, when there is no event: level 0 and a stopped drift, a cancelled drift", [this]()
		{
			FState State = Primed(0.f);
			TestEqual(TEXT("blue at level 0"), static_cast<int32>(SKKBDriftCharge::ShellAt(State).Colour), static_cast<int32>(EDriftColour::Blue));
			Run(State, Stopped(0.f), 6);
			TestEqual(TEXT("level 0: faded"), State.Alpha, 0.f, 1e-5f);
			TestFalse(TEXT("level 0: no explosion"), State.Explosion.IsSet());

			State = Primed(InLevel3);
			Run(State, FInput(), 6);
			TestEqual(TEXT("cancelled: faded"), State.Alpha, 0.f, 1e-5f);
			TestFalse(TEXT("cancelled: no explosion"), State.Explosion.IsSet());
		});

		It("runs its clock while alpha is above 0 and starts again at 0 once alpha has reached 0", [this]()
		{
			FState State;
			Run(State, Charging(InLevel1), 1);
			TestEqual(TEXT("the first active frame is clock 0"), State.ClockS, 0.0, 1e-9);
			Run(State, Charging(InLevel1), 10);
			TestEqual(TEXT("ten more frames"), State.ClockS, 10 * FrameS, 1e-6);
			FInput Paused = Charging(InLevel1);
			Paused.bDrifting = false;
			Run(State, Paused, 3);
			TestTrue(TEXT("the clock runs while it fades"), State.ClockS > 10 * FrameS);
			Run(State, Paused, 3);
			TestEqual(TEXT("alpha reached 0: the clock is 0"), State.ClockS, 0.0, 0.0);
			Run(State, Charging(InLevel1), 1);
			TestEqual(TEXT("back again: it starts at 0"), State.ClockS, 0.0, 1e-9);
		});

		It("keeps its alpha and clock through a side switch: bDrifting stays true while the slide sweeps from 1 to -1", [this]()
		{
			constexpr int32 SweepFrames = 30;
			FState State = Primed(InLevel2);
			double LastClockS = State.ClockS;
			int32 FramesWithLoweredAlpha = 0;
			int32 FramesWithRestartedClock = 0;
			bool bSideCrossedTheMiddle = false;
			for (int32 Frame = 1; Frame <= SweepFrames; ++Frame)
			{
				bSideCrossedTheMiddle |= SideSeenBy(1.f - 2.f * Frame / SweepFrames) == 0.f;
				Run(State, Charging(InLevel2), 1);
				FramesWithLoweredAlpha += State.Alpha < 1.f ? 1 : 0;
				FramesWithRestartedClock += State.ClockS > LastClockS ? 0 : 1;
				LastClockS = State.ClockS;
			}
			TestTrue(TEXT("the sweep passes the middle"), bSideCrossedTheMiddle);
			TestEqual(TEXT("frames with a lowered alpha"), FramesWithLoweredAlpha, 0);
			TestEqual(TEXT("frames where the clock did not advance"), FramesWithRestartedClock, 0);
		});
	});

	Describe("A level up", [this]()
	{
		It("bursts in the colour of the level it completes, then charges the next colour", [this]()
		{
			struct FRow
			{
				float Before;
				float After;
				int32 ExplosionLevel;
				EDriftColour ExplosionColour;
				EDriftColour ChargeColourAfter;
			};
			const FRow Rows[] = {
				{ 0.f, InLevel1, 1, EDriftColour::Blue, EDriftColour::Yellow },
				{ InLevel1, InLevel2, 2, EDriftColour::Yellow, EDriftColour::Red },
				{ InLevel2, InLevel3, 3, EDriftColour::Red, EDriftColour::Rainbow },
			};
			for (const FRow& Row : Rows)
			{
				FState State = Primed(Row.Before);
				Run(State, Charging(Row.After), 1);
				const FString Label = FString::Printf(TEXT("level %d"), Row.ExplosionLevel);
				if (!TestTrue(*(Label + TEXT(" explosion")), State.Explosion.IsSet()))
				{
					continue;
				}
				TestEqual(*(Label + TEXT(" explosion level")), State.Explosion->Level, Row.ExplosionLevel);
				TestFalse(*(Label + TEXT(" is no release")), State.Explosion->bRelease);
				TestEqual(*(Label + TEXT(" explosion colour")),
					static_cast<int32>(SKKBDriftCharge::ExplosionColourOf(*State.Explosion)), static_cast<int32>(Row.ExplosionColour));
				TestEqual(*(Label + TEXT(" charge colour after")),
					static_cast<int32>(SKKBDriftCharge::ShellAt(State).Colour), static_cast<int32>(Row.ChargeColourAfter));
				TestEqual(*(Label + TEXT(" age 0 on its first frame")), State.Explosion->AgeS, 0.0, 0.0);
			}
		});

		It("plays only the highest step when two levels come in one frame", [this]()
		{
			FState State = Primed(0.f);
			Run(State, Charging(InLevel2), 1);
			if (TestTrue(TEXT("an explosion"), State.Explosion.IsSet()))
			{
				TestEqual(TEXT("level 2 only"), State.Explosion->Level, 2);
			}
		});

		It("is not played while the layer is paused, and not on the first frame after a reset", [this]()
		{
			FState State = Primed(0.f);
			Run(State, Stopped(InLevel1), 1);
			TestFalse(TEXT("a rise while paused"), State.Explosion.IsSet());

			FState Fresh;
			Run(Fresh, Charging(InLevel3), 1);
			TestFalse(TEXT("the first frame has no level to compare"), Fresh.Explosion.IsSet());
		});

		It("treats the level drop after a release as no level event", [this]()
		{
			FState State = Primed(InLevel3);
			Run(State, Released(InLevel3, 3), 1);
			TestTrue(TEXT("the release"), State.Explosion.IsSet() && State.Explosion->bRelease);
			Run(State, Charging(0.f), 1);
			TestTrue(TEXT("still the release"), State.Explosion.IsSet() && State.Explosion->bRelease);
		});
	});

	Describe("A release", [this]()
	{
		It("bursts by the level the event gives and hides the charge layer at once", [this]()
		{
			struct FRow
			{
				int32 Level;
				EDriftColour Colour;
			};
			const FRow Rows[] = { { 1, EDriftColour::Blue }, { 2, EDriftColour::Yellow }, { 3, EDriftColour::Rainbow } };
			for (const FRow& Row : Rows)
			{
				FState State = Primed(InLevel3);
				TestEqual(TEXT("alpha before"), State.Alpha, 1.f, 1e-4f);
				Run(State, Released(0.f, Row.Level), 1);
				const FString Label = FString::Printf(TEXT("release %d"), Row.Level);
				if (!TestTrue(*(Label + TEXT(" explosion")), State.Explosion.IsSet()))
				{
					continue;
				}
				TestTrue(*(Label + TEXT(" is a release")), State.Explosion->bRelease);
				TestEqual(*(Label + TEXT(" level")), State.Explosion->Level, Row.Level);
				TestEqual(*(Label + TEXT(" colour")),
					static_cast<int32>(SKKBDriftCharge::ExplosionColourOf(*State.Explosion)), static_cast<int32>(Row.Colour));
				TestEqual(*(Label + TEXT(" charge layer")), State.Alpha, 0.f, 0.f);
			}
		});

		It("plays after a pause, once the drift is back", [this]()
		{
			FState State = Primed(InLevel2);
			Run(State, Stopped(InLevel2), 6);
			Run(State, Released(0.f, 2), 1);
			TestTrue(TEXT("the event plays"), State.Explosion.IsSet() && State.Explosion->bRelease && State.Explosion->Level == 2);
		});

		It("plays on although the layer is already off", [this]()
		{
			FState State = Primed(InLevel2);
			FInput Cancelled;
			Run(State, Cancelled, 6);
			TestEqual(TEXT("the layer is off"), State.Alpha, 0.f, 1e-5f);
			FInput ReleaseOnly = Released(0.f, 2);
			ReleaseOnly.bDrifting = false;
			Run(State, ReleaseOnly, 1);
			TestTrue(TEXT("the explosion plays"), State.Explosion.IsSet() && State.Explosion->bRelease);
			TestEqual(TEXT("the layer stays off"), State.Alpha, 0.f, 0.f);
		});

		It("wins over a level up in the same frame", [this]()
		{
			FState State = Primed(InLevel1);
			Run(State, Released(InLevel2, 1), 1);
			if (TestTrue(TEXT("an explosion"), State.Explosion.IsSet()))
			{
				TestTrue(TEXT("the release plays"), State.Explosion->bRelease);
				TestEqual(TEXT("with the event's level"), State.Explosion->Level, 1);
			}
		});

		It("lets a new event replace the old one and show its frame 0 again", [this]()
		{
			FState State = Primed(InLevel1);
			Run(State, Released(0.f, 1), 1);
			Run(State, Charging(0.f), 3);
			TestTrue(TEXT("the first explosion has aged"), ExplosionAgeFrames(State) > 2.9);
			Run(State, Released(0.f, 3), 1);
			if (TestTrue(TEXT("the new explosion"), State.Explosion.IsSet()))
			{
				TestEqual(TEXT("new level"), State.Explosion->Level, 3);
				TestEqual(TEXT("age 0 again"), State.Explosion->AgeS, 0.0, 0.0);
			}
		});
	});

	Describe("The explosion's clock", [this]()
	{
		It("shows frame 0 first at 30 fps, then frames 2, 4, 6 and is gone at frame 8", [this]()
		{
			constexpr double Frame30S = 1.0 / 30.0;
			FState State = Primed(InLevel1);
			Run(State, Released(0.f, 2), 1, Frame30S);
			TestEqual(TEXT("the frame the event came in"), ExplosionAgeFrames(State), 0.0, 1e-9);
			for (const double ExpectedFrame : { 2.0, 4.0, 6.0 })
			{
				Run(State, Charging(0.f), 1, Frame30S);
				TestEqual(*FString::Printf(TEXT("frame %.0f"), ExpectedFrame), ExplosionAgeFrames(State), ExpectedFrame, 1e-6);
			}
			Run(State, Charging(0.f), 1, Frame30S);
			TestFalse(TEXT("gone at frame 8"), State.Explosion.IsSet());
		});

		It("is gone at frame 8 at 60 fps too", [this]()
		{
			FState State = Primed(InLevel1);
			Run(State, Released(0.f, 1), 1);
			Run(State, Charging(0.f), 7);
			TestTrue(TEXT("frame 7 still plays"), State.Explosion.IsSet());
			Run(State, Charging(0.f), 1);
			TestFalse(TEXT("gone at frame 8"), State.Explosion.IsSet());
		});

		It("does not age while the game is paused", [this]()
		{
			FState State = Primed(InLevel1);
			Run(State, Released(0.f, 1), 1);
			Run(State, Charging(0.f), 3, 0.0);
			TestEqual(TEXT("still frame 0"), ExplosionAgeFrames(State), 0.0, 0.0);
		});

		It("hides the charge layer in frames 0 to 3 of a level up, then brings it back by frame 8", [this]()
		{
			const auto Reveal = [](const double AgeFrames)
			{
				FExplosion Explosion;
				Explosion.Level = 2;
				Explosion.AgeS = AgeFrames / SKKBDriftCharge::PrototypeFramesPerSecond;
				return SKKBDriftCharge::RevealOf(Explosion);
			};
			for (const double Frame : { 0.0, 1.0, 2.0, 3.0, 3.9 })
			{
				TestEqual(*FString::Printf(TEXT("frame %.1f"), Frame), Reveal(Frame), 0.f, 0.f);
			}
			TestEqual(TEXT("frame 6 is halfway"), Reveal(6.0), 0.5f, 1e-5f);
			TestEqual(TEXT("frame 8"), Reveal(8.0), 1.f, 1e-6f);
			TestEqual(TEXT("no explosion"), SKKBDriftCharge::RevealOf(TOptional<FExplosion>()), 1.f, 0.f);

			FExplosion Release;
			Release.Level = 3;
			Release.bRelease = true;
			TestEqual(TEXT("a release does not hide anything"), SKKBDriftCharge::RevealOf(Release), 1.f, 0.f);
		});
	});

	Describe("The explosion's pose", [this]()
	{
		It("starts at scale 0.92 with the full kick, no fracture and the hard cut on frame 0 only", [this]()
		{
			const SKKBDriftCharge::FExplosionPose First = PoseAt(2, 0.0);
			TestEqual(TEXT("scale"), First.Scale, 0.92f, 1e-6f);
			TestEqual(TEXT("kick = strength * (0.52 + 0.16 * level)"), First.Kick, 0.85f * (0.52f + 0.16f * 2.f), 1e-6f);
			TestEqual(TEXT("expansion"), First.Expansion, 0.f, 1e-6f);
			TestEqual(TEXT("fracture"), First.Fracture, 0.f, 1e-6f);
			TestEqual(TEXT("chips"), First.Chips, 0);
			TestTrue(TEXT("hard cut on frame 0"), First.bCut);
			TestFalse(TEXT("no cut on frame 1"), PoseAt(2, 1.0).bCut);
			TestFalse(TEXT("no cut on frame 2"), PoseAt(2, 2.0).bCut);
		});

		It("swells to a peak that grows with the level: 1.45, 1.65, 1.85", [this]()
		{
			const float Peak1 = PoseAt(1, 3.0).Scale;
			const float Peak2 = PoseAt(2, 3.0).Scale;
			const float Peak3 = PoseAt(3, 3.0).Scale;
			TestEqual(TEXT("level 1"), Peak1, 1.45f, 1e-5f);
			TestEqual(TEXT("level 2"), Peak2, 1.65f, 1e-5f);
			TestEqual(TEXT("level 3"), Peak3, 1.85f, 1e-5f);
			TestTrue(TEXT("the order"), Peak1 < Peak2 && Peak2 < Peak3);
		});

		It("expands as 1 - (1 - F / 3)^2 and holds at 1 after frame 3", [this]()
		{
			TestEqual(TEXT("frame 1.5"), PoseAt(1, 1.5).Expansion, 0.75f, 1e-5f);
			TestEqual(TEXT("frame 3"), PoseAt(1, 3.0).Expansion, 1.f, 1e-6f);
			TestEqual(TEXT("frame 6"), PoseAt(1, 6.0).Expansion, 1.f, 1e-6f);
		});

		It("fractures from frame 3 to 8: kick = power * sqrt(decay), and settles a little wider than the peak", [this]()
		{
			TestEqual(TEXT("no fracture at frame 3"), PoseAt(2, 3.0).Fracture, 0.f, 1e-6f);
			const SKKBDriftCharge::FExplosionPose Six = PoseAt(2, 6.0);
			TestEqual(TEXT("fracture at frame 6"), Six.Fracture, 0.6f, 1e-5f);
			TestEqual(TEXT("kick at frame 6"), Six.Kick, 0.85f * 0.84f * FMath::Sqrt(0.4f), 1e-5f);
			TestEqual(TEXT("scale at frame 5"), PoseAt(2, 5.0).Scale, 1.65f + 0.19f * (1.f - 0.36f), 1e-5f);

			const SKKBDriftCharge::FExplosionPose End = PoseAt(2, 8.0);
			TestEqual(TEXT("fracture at frame 8"), End.Fracture, 1.f, 1e-6f);
			TestEqual(TEXT("kick is gone at frame 8"), End.Kick, 0.f, 1e-6f);
			TestEqual(TEXT("scale at frame 8"), End.Scale, 1.65f + 0.19f, 1e-5f);
		});

		It("throws 3, 5 and 7 chips for level 1, 2 and 3 once the sphere fractures", [this]()
		{
			for (const double Frame : { 0.0, 1.0, 2.0, 3.0 })
			{
				TestEqual(*FString::Printf(TEXT("no chips at frame %.0f"), Frame), PoseAt(3, Frame).Chips, 0);
			}
			for (const double Frame : { 4.0, 6.0, 7.0 })
			{
				TestEqual(*FString::Printf(TEXT("level 1 at frame %.0f"), Frame), PoseAt(1, Frame).Chips, 3);
				TestEqual(*FString::Printf(TEXT("level 2 at frame %.0f"), Frame), PoseAt(2, Frame).Chips, 5);
				TestEqual(*FString::Printf(TEXT("level 3 at frame %.0f"), Frame), PoseAt(3, Frame).Chips, 7);
			}
		});

		It("takes its strength from the tuning, and 0 turns the kick off", [this]()
		{
			TestEqual(TEXT("half the strength"), PoseAt(3, 0.0, 0.5f).Kick, 0.5f * (0.52f + 0.48f), 1e-6f);
			TestEqual(TEXT("no strength"), PoseAt(3, 0.0, 0.f).Kick, 0.f, 0.f);
		});

		It("carries the rainbow phase on from the charge clock", [this]()
		{
			USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			FExplosion Explosion;
			Explosion.Level = 3;
			Explosion.bRelease = true;
			Explosion.ClockAtStartS = 44.0 / SKKBDriftCharge::PrototypeFramesPerSecond;
			TestEqual(TEXT("at the event"), SKKBDriftCharge::ExplosionAt(Explosion, *Numbers).RainbowPhase, 0.5f, 1e-5f);
			Explosion.AgeS = 2.0 / SKKBDriftCharge::PrototypeFramesPerSecond;
			TestEqual(TEXT("two frames on"), SKKBDriftCharge::ExplosionAt(Explosion, *Numbers).RainbowPhase, 46.f / 88.f, 1e-5f);
			Explosion.ClockAtStartS = 90.0 / SKKBDriftCharge::PrototypeFramesPerSecond;
			TestEqual(TEXT("it wraps"), SKKBDriftCharge::ExplosionAt(Explosion, *Numbers).RainbowPhase, 4.f / 88.f, 1e-5f);
		});
	});

	Describe("The sphere", [this]()
	{
		It("multiplies the charge alpha by the reveal and takes the clock's rainbow phase", [this]()
		{
			FState State = Primed(InLevel3);
			SKKBDriftCharge::FShell Shell = SKKBDriftCharge::ShellAt(State);
			TestEqual(TEXT("full gain"), Shell.Gain, 1.f, 1e-4f);

			State.Explosion = FExplosion();
			State.Explosion->Level = 3;
			State.Explosion->AgeS = 2 * FrameS;
			Shell = SKKBDriftCharge::ShellAt(State);
			TestEqual(TEXT("hidden by a level up"), Shell.Gain, 0.f, 0.f);

			State.Explosion.Reset();
			State.ClockS = 44.0 / SKKBDriftCharge::PrototypeFramesPerSecond;
			Shell = SKKBDriftCharge::ShellAt(State);
			TestEqual(TEXT("clock frames"), Shell.ClockFrames, 44.0, 1e-6);
			TestEqual(TEXT("phase at half the period"), Shell.RainbowPhase, 0.5f, 1e-5f);
			TestEqual(TEXT("phase wraps"), SKKBDriftCharge::ShellAt([&State]()
			{
				FState Later = State;
				Later.ClockS = 90.0 / SKKBDriftCharge::PrototypeFramesPerSecond;
				return Later;
			}()).RainbowPhase, 2.f / 88.f, 1e-5f);
		});

		It("is a unit sphere whose triangles are wound for the outside and whose UVs carry the normal in view space", [this]()
		{
			const SKKBDriftCharge::FSphereMeshData& Mesh = SKKBDriftCharge::GetSphereMesh();
			const int32 ExpectedVertices = (SKKBDriftCharge::SphereSegments + 1) * (SKKBDriftCharge::SphereRings + 1);
			if (!TestEqual(TEXT("vertex count"), Mesh.Positions.Num(), ExpectedVertices)
				|| !TestEqual(TEXT("normals"), Mesh.Normals.Num(), ExpectedVertices)
				|| !TestEqual(TEXT("UV0"), Mesh.UV0.Num(), ExpectedVertices)
				|| !TestEqual(TEXT("UV1"), Mesh.UV1.Num(), ExpectedVertices))
			{
				return;
			}
			TestEqual(TEXT("triangle indices"), Mesh.Triangles.Num(),
				SKKBDriftCharge::SphereSegments * SKKBDriftCharge::SphereRings * 6);

			int32 BadUnit = 0;
			int32 BadView = 0;
			for (int32 Index = 0; Index < Mesh.Positions.Num(); ++Index)
			{
				const FVector& P = Mesh.Positions[Index];
				BadUnit += FMath::IsNearlyEqual(P.Size(), 1.0, 1e-6) && Mesh.Normals[Index].Equals(P, 1e-6) ? 0 : 1;
				// Camera frame X forward, Y right, Z up to the prototype's x right, y up, z to the viewer.
				const bool bViewOk = FMath::IsNearlyEqual(Mesh.UV0[Index].X, P.Y, 1e-6) && FMath::IsNearlyEqual(Mesh.UV0[Index].Y, P.Z, 1e-6)
					&& FMath::IsNearlyEqual(Mesh.UV1[Index].X, -P.X, 1e-6);
				BadView += bViewOk ? 0 : 1;
			}
			TestEqual(TEXT("vertices off the unit sphere"), BadUnit, 0);
			TestEqual(TEXT("UVs that are not the view-space normal"), BadView, 0);

			// Measured in PIE: a one-sided material draws the outside of a procedural mesh whose triangles have a cross
			// product that points inward, so a normal pointing outward faces the camera.
			int32 Inward = 0;
			int32 Outward = 0;
			for (int32 Index = 0; Index + 2 < Mesh.Triangles.Num(); Index += 3)
			{
				const FVector& A = Mesh.Positions[Mesh.Triangles[Index]];
				const FVector& B = Mesh.Positions[Mesh.Triangles[Index + 1]];
				const FVector& C = Mesh.Positions[Mesh.Triangles[Index + 2]];
				const FVector Cross = FVector::CrossProduct(B - A, C - A);
				if (Cross.SizeSquared() < 1e-12)
				{
					continue;
				}
				(FVector::DotProduct(Cross, A + B + C) > 0.0 ? Outward : Inward) += 1;
			}
			TestEqual(TEXT("triangles with an outward cross product"), Outward, 0);
			TestTrue(TEXT("triangles with an inward cross product"), Inward > 0);
		});
	});

	Describe("The windward side", [this]()
	{
		It("puts the airflow on the side the ship slides toward: a right drift is -1, a left drift is +1", [this]()
		{
			TestEqual(TEXT("right drift"), SideSeenBy(1.f), -1.f, 0.f);
			TestEqual(TEXT("left drift"), SideSeenBy(-1.f), 1.f, 0.f);
			TestEqual(TEXT("fully on its side at the named share of the slide"),
				SideSeenBy(SKKBDriftCharge::FullWindwardSlide), -1.f, 1e-5f);
		});

		It("is proportional to a small slide and continuous through 0", [this]()
		{
			TestEqual(TEXT("no slide"), SideSeenBy(0.f), 0.f, 0.f);
			TestEqual(TEXT("half of the share, right"), SideSeenBy(0.165f), -0.5f, 1e-5f);
			TestEqual(TEXT("quarter of the share, left"), SideSeenBy(-0.0825f), 0.25f, 1e-5f);
			float Last = SideSeenBy(1.f);
			for (int32 Step = 1; Step <= 200; ++Step)
			{
				const float Slide = 1.f - Step * 0.01f;
				const float Next = SideSeenBy(Slide);
				TestTrue(*FString::Printf(TEXT("slide %.2f does not step back or jump"), Slide),
					Next >= Last && Next - Last <= 0.01f / SKKBDriftCharge::FullWindwardSlide + 1e-5f);
				Last = Next;
			}
			TestEqual(TEXT("the sweep ends on the left drift's side"), Last, 1.f, 0.f);
		});

		It("mirrors when the camera faces back, and not before the camera turns past the ship's side", [this]()
		{
			TestEqual(TEXT("facing back, right drift"), SideSeenBy(1.f, 180.0), 1.f, 0.f);
			TestEqual(TEXT("facing back, left drift"), SideSeenBy(-1.f, 180.0), -1.f, 0.f);
			TestEqual(TEXT("facing back, small slide"), SideSeenBy(0.165f, 180.0), 0.5f, 1e-5f);
			TestEqual(TEXT("30 degrees off, not mirrored"), SideSeenBy(1.f, 30.0), -1.f, 0.f);
			TestEqual(TEXT("150 degrees off, mirrored"), SideSeenBy(1.f, 150.0), 1.f, 0.f);
		});

		It("is unaffected by the camera's pitch", [this]()
		{
			for (const double PitchDeg : { -80.0, -45.0, 30.0, 80.0 })
			{
				TestEqual(*FString::Printf(TEXT("pitch %.0f ahead"), PitchDeg), SideSeenBy(0.165f, 0.0, PitchDeg), SideSeenBy(0.165f), 1e-5f);
				TestEqual(*FString::Printf(TEXT("pitch %.0f facing back"), PitchDeg), SideSeenBy(0.165f, 180.0, PitchDeg), SideSeenBy(0.165f, 180.0), 1e-5f);
			}
		});
	});

	Describe("The airflow", [this]()
	{
		It("has at most 3 bands at any clock, charging or released", [this]()
		{
			int32 MostBands = 0;
			for (int32 Clock = 0; Clock < 3000; ++Clock)
			{
				for (const double Released : { -1.0, 0.0, 2.0, 5.5 })
				{
					const SKKBDriftCharge::FAir Air = SKKBDriftCharge::AirAt(Clock * 0.37, Released, 1.f);
					MostBands = FMath::Max(MostBands, Air.BandCount);
				}
			}
			TestTrue(TEXT("no more than the shader has room for"), MostBands <= SKKBDriftCharge::MaxAirBands);
			TestTrue(TEXT("and bands exist"), MostBands >= 1);
		});

		It("has no airflow without gain", [this]()
		{
			const SKKBDriftCharge::FAir Air = SKKBDriftCharge::AirAt(30.0, -1.0, 0.f);
			TestEqual(TEXT("bands"), Air.BandCount, 0);
			TestEqual(TEXT("front"), Air.Front, 0.f, 0.f);
			TestEqual(TEXT("gain"), Air.Gain, 0.f, 0.f);
		});

		It("starts a band every 12 frames, lives 18 frames and sweeps from 0.24 rad to 0.4 pi", [this]()
		{
			const SKKBDriftCharge::FAir First = SKKBDriftCharge::AirAt(0.0, -1.0, 1.f);
			if (TestEqual(TEXT("one band at the start"), First.BandCount, 1))
			{
				TestEqual(TEXT("angle at age 0"), First.Bands[0].Angle, 0.24f, 1e-5f);
				TestEqual(TEXT("light at age 0"), First.Bands[0].Light, 1.f / 3.f, 1e-5f);
				TestEqual(TEXT("seed"), First.Bands[0].Seed, static_cast<float>((281 % 997) * 0.137), 1e-3f);
			}
			TestEqual(TEXT("front at clock 0"), First.Front, 0.52f, 1e-5f);
			TestEqual(TEXT("front half a period on"), SKKBDriftCharge::AirAt(6.0, -1.0, 1.f).Front, 0.52f * 0.82f, 1e-5f);

			const SKKBDriftCharge::FAir Late = SKKBDriftCharge::AirAt(17.0, -1.0, 1.f);
			if (TestEqual(TEXT("the first band is still there at age 17"), Late.BandCount, 2))
			{
				TestEqual(TEXT("sweep ends at 0.4 pi"), Late.Bands[1].Angle, static_cast<float>(UE_DOUBLE_PI * 0.4), 1e-5f);
				TestEqual(TEXT("and has faded out"), Late.Bands[1].Light, 0.f, 1e-6f);
			}
			TestEqual(TEXT("the first band is gone at age 18"), SKKBDriftCharge::AirAt(18.0, -1.0, 1.f).BandCount, 1);
			TestEqual(TEXT("the second band is gone at clock 30"), SKKBDriftCharge::AirAt(30.0, -1.0, 1.f).BandCount, 1);
		});

		It("starts no new band after the layer stopped", [this]()
		{
			const SKKBDriftCharge::FAir WhileCharging = SKKBDriftCharge::AirAt(36.0, -1.0, 1.f);
			const SKKBDriftCharge::FAir Stopped = SKKBDriftCharge::AirAt(36.0, 6.0, 1.f);
			if (TestTrue(TEXT("both have bands"), WhileCharging.BandCount > 0 && Stopped.BandCount > 0))
			{
				TestEqual(TEXT("charging: a band starts at clock 36"), WhileCharging.Bands[0].Angle, 0.24f, 1e-5f);
				TestTrue(TEXT("stopped at clock 30: the newest band is the one from clock 24"), Stopped.Bands[0].Angle > 0.24f + 1e-3f);
			}
		});
	});

	Describe("The hull flash", [this]()
	{
		It("counts the flash periods of the charge clock, and snaps round-off at a boundary", [this]()
		{
			TestEqual(TEXT("clock 0"), SKKBDriftCharge::FlashPeriodOf(0.0, 0.1f), 0);
			TestEqual(TEXT("5.9 frames"), SKKBDriftCharge::FlashPeriodOf(5.9, 0.1f), 0);
			TestEqual(TEXT("6 frames is 0.1 s"), SKKBDriftCharge::FlashPeriodOf(6.0, 0.1f), 1);
			TestEqual(TEXT("round-off under the boundary"), SKKBDriftCharge::FlashPeriodOf(5.9999999, 0.1f), 1);
			TestEqual(TEXT("12 frames"), SKKBDriftCharge::FlashPeriodOf(12.0, 0.1f), 2);
			TestEqual(TEXT("a period of 0.05 s: 3 frames"), SKKBDriftCharge::FlashPeriodOf(3.0, 0.05f), 1);
			TestEqual(TEXT("a shorter period is raised to 0.05 s"), SKKBDriftCharge::FlashPeriodOf(3.0, 0.001f), 1);
		});

		It("pulses once per period for one frame at 30, 60 and 120 fps, and the pulse is full once the layer is on", [this]()
		{
			const USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			for (const int32 FramesPerSecond : { 30, 60, 120 })
			{
				const int32 FramesPerPeriod = FramesPerSecond / 10;
				const FFlashRun Run = RunHullFlash(*Numbers, FramesPerSecond, FramesPerSecond + 1);
				const FString Label = FString::Printf(TEXT("%d fps"), FramesPerSecond);
				if (!TestEqual(*(Label + TEXT(" pulses in 1 s: the start and each 0.1 s")), Run.PulseFrames.Num(), 11))
				{
					continue;
				}
				for (int32 Pulse = 0; Pulse < Run.PulseFrames.Num(); ++Pulse)
				{
					TestEqual(*FString::Printf(TEXT("%s pulse %d is on frame %d"), *Label, Pulse, Pulse * FramesPerPeriod),
						Run.PulseFrames[Pulse], Pulse * FramesPerPeriod);
				}
				TestEqual(*(Label + TEXT(" full strength")), Run.Strengths.Last(), Numbers->DriftChargeHullFlashStrength, 1e-5f);
			}
		});

		It("weights the pulse by the charge alpha: the first frame of a layer is dim", [this]()
		{
			const USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			const FFlashRun Run = RunHullFlash(*Numbers, 60, 1);
			if (TestEqual(TEXT("a pulse on the first frame"), Run.Strengths.Num(), 1))
			{
				TestEqual(TEXT("strength x alpha"), Run.Strengths[0], Numbers->DriftChargeHullFlashStrength / 6.f, 1e-5f);
			}
		});

		It("takes the period and the strength from the tuning, and a strength of 0 turns it off", [this]()
		{
			USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			Numbers->DriftChargeHullFlashPeriodS = 0.2f;
			Numbers->DriftChargeHullFlashStrength = 0.3f;
			const FFlashRun Slow = RunHullFlash(*Numbers, 60, 61);
			if (TestEqual(TEXT("a pulse every 0.2 s"), Slow.PulseFrames.Num(), 6))
			{
				TestEqual(TEXT("the second pulse is 12 frames after the first"), Slow.PulseFrames[1], 12);
				TestEqual(TEXT("the strength"), Slow.Strengths.Last(), 0.3f, 1e-5f);
			}

			Numbers->DriftChargeHullFlashPeriodS = 0.01f;
			const FFlashRun Floor = RunHullFlash(*Numbers, 120, 25);
			if (TestEqual(TEXT("a period under 0.05 s is raised to it: five pulses in 25 frames at 120 fps"), Floor.PulseFrames.Num(), 5))
			{
				TestEqual(TEXT("6 frames apart"), Floor.PulseFrames[1] - Floor.PulseFrames[0], 6);
			}

			Numbers->DriftChargeHullFlashStrength = 0.f;
			TestEqual(TEXT("strength 0 never flashes"), RunHullFlash(*Numbers, 60, 61).PulseFrames.Num(), 0);
		});

		It("does not flash while the layer is paused, fading or released, also when a period ends in the fade", [this]()
		{
			const USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			FState State = Primed(InLevel1);
			TOptional<int32> LastPeriod = SKKBDriftCharge::HullFlashAt(SKKBDriftCharge::ShellAt(State), {}, *Numbers).Period;
			const FInput Paused = Stopped(InLevel1);
			for (int32 Frame = 0; Frame < 12; ++Frame)
			{
				SKKBDriftCharge::Advance(State, Paused, FrameS);
				const SKKBDriftCharge::FHullFlash Flash = SKKBDriftCharge::HullFlashAt(SKKBDriftCharge::ShellAt(State), LastPeriod, *Numbers);
				LastPeriod = Flash.Period;
				TestEqual(*FString::Printf(TEXT("paused frame %d"), Frame), Flash.Strength, 0.f);
			}
			TestFalse(TEXT("no period is kept once the layer is off"), LastPeriod.IsSet());

			FState AfterRelease = Primed(InLevel1);
			SKKBDriftCharge::Advance(AfterRelease, SKKBDriftChargeSpecDetail::Released(InLevel1, 1), FrameS);
			TestEqual(TEXT("a release"), SKKBDriftCharge::HullFlashAt(SKKBDriftCharge::ShellAt(AfterRelease), {}, *Numbers).Strength, 0.f);
		});

		It("does not flash in frames 0 to 3 of a level up, and shows the reveal's share from frame 4 on", [this]()
		{
			const USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			for (const double Frame : { 0.0, 2.0, 3.0 })
			{
				const SKKBDriftCharge::FHullFlash Flash = SKKBDriftCharge::HullFlashAt(
					SKKBDriftCharge::ShellAt(SKKBDriftCharge::HeldState(1, 60.0, 1, Frame, false)), {}, *Numbers);
				TestEqual(*FString::Printf(TEXT("frame %.0f"), Frame), Flash.Strength, 0.f);
				TestTrue(*FString::Printf(TEXT("frame %.0f keeps the period"), Frame), Flash.Period.IsSet());
			}
			const SKKBDriftCharge::FHullFlash Halfway = SKKBDriftCharge::HullFlashAt(
				SKKBDriftCharge::ShellAt(SKKBDriftCharge::HeldState(1, 60.0, 1, 6.0, false)), {}, *Numbers);
			TestEqual(TEXT("frame 6: smoothstep 0.5"), Halfway.Strength, Numbers->DriftChargeHullFlashStrength * 0.5f, 1e-5f);
			const SKKBDriftCharge::FHullFlash Back = SKKBDriftCharge::HullFlashAt(
				SKKBDriftCharge::ShellAt(SKKBDriftCharge::HeldState(1, 60.0, 1, 7.99, false)), {}, *Numbers);
			TestTrue(TEXT("frame 8 is nearly full"), Back.Strength > Numbers->DriftChargeHullFlashStrength * 0.99f);
		});

		It("does not flash on a release, and a release stops the period at once", [this]()
		{
			const USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			const SKKBDriftCharge::FHullFlash Flash = SKKBDriftCharge::HullFlashAt(
				SKKBDriftCharge::ShellAt(SKKBDriftCharge::HeldState(3, 60.0, 3, 0.0, true)), {}, *Numbers);
			TestEqual(TEXT("strength"), Flash.Strength, 0.f);
			TestFalse(TEXT("period"), Flash.Period.IsSet());
			TestEqual(TEXT("a state that never charged"), SKKBDriftCharge::HullFlashAt(SKKBDriftCharge::ShellAt(FState()), {}, *Numbers).Strength, 0.f);
		});

		It("flashes in the colour of the level being charged, and the rainbow follows the charge clock", [this]()
		{
			const USKKBShipTuning* Numbers = NewObject<USKKBShipTuning>();
			for (int32 Level = 0; Level <= 3; ++Level)
			{
				const SKKBDriftCharge::FHullFlash Flash = SKKBDriftCharge::HullFlashAt(
					SKKBDriftCharge::ShellAt(SKKBDriftCharge::HeldState(Level, 44.0, 0, 0.0, false)), {}, *Numbers);
				TestEqual(*FString::Printf(TEXT("level %d colour"), Level), static_cast<int32>(Flash.Colour), Level);
				TestTrue(*FString::Printf(TEXT("level %d strength"), Level), Flash.Strength > 0.f);
				TestEqual(*FString::Printf(TEXT("level %d phase"), Level), Flash.RainbowPhase, 0.5f, 1e-5f);
			}
		});
	});

	Describe("A held state for captures", [this]()
	{
		It("shows the layer at the level and the clock, and an explosion at its frame", [this]()
		{
			const FState Plain = SKKBDriftCharge::HeldState(2, 60.0, 0, 0.0, false);
			TestEqual(TEXT("alpha"), Plain.Alpha, 1.f, 0.f);
			TestEqual(TEXT("colour level"), Plain.ColourLevel, 2);
			TestEqual(TEXT("clock"), Plain.ClockS, 1.0, 1e-9);
			TestFalse(TEXT("no explosion"), Plain.Explosion.IsSet());

			const FState LevelUp = SKKBDriftCharge::HeldState(1, 60.0, 1, 6.0, false);
			if (TestTrue(TEXT("a level up explosion"), LevelUp.Explosion.IsSet()))
			{
				TestEqual(TEXT("level"), LevelUp.Explosion->Level, 1);
				TestEqual(TEXT("frame"), ExplosionAgeFrames(LevelUp), 6.0, 1e-9);
				TestEqual(TEXT("the layer stays on"), LevelUp.Alpha, 1.f, 0.f);
			}

			const FState Release = SKKBDriftCharge::HeldState(3, 60.0, 3, 2.0, true);
			TestTrue(TEXT("a release explosion"), Release.Explosion.IsSet() && Release.Explosion->bRelease);
			TestEqual(TEXT("a release hides the layer"), Release.Alpha, 0.f, 0.f);
			TestEqual(TEXT("the explosion's clock start"), Release.Explosion->ClockAtStartS, 1.0, 1e-9);
		});
	});

	Describe("On the ship", [this]()
	{
		BeforeEach([this]()
		{
			Tuning = NewObject<USKKBShipTuning>();
			Tuning->ModelRadiusM = 2.6f;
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
			if (TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
			{
				DriftCharge = Ship->DriftCharge;
				if (TestNotNull(TEXT("the drift charge component"), DriftCharge))
				{
					SetShipTuning(Ship, Tuning);
					Ship->DispatchBeginPlay();
				}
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
			DriftCharge = nullptr;
		});

		It("ticks in the post update work group after the ship, and finds its material", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			TestEqual(TEXT("tick group"), static_cast<int32>(DriftCharge->PrimaryComponentTick.TickGroup), static_cast<int32>(TG_PostUpdateWork));
			TestNotNull(TEXT("the sphere's material"), DriftCharge->ShellMaterial.Get());
			TestNull(TEXT("no sphere before a charge"), DriftCharge->GetShellMesh());
			TestNull(TEXT("no shards before a charge"), DriftCharge->GetStrokeMesh());
			TestNotNull(TEXT("the stroke material"), DriftCharge->StrokeMaterial.Get());
		});

		It("shows nothing without gameplay input", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			TestFalse(TEXT("no sphere"), IsShellVisible());
		});

		It("keeps the windward side while the ship does not drift, after a hold ends and through ticks", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			TestEqual(TEXT("starts on the left"), DriftCharge->GetWindwardSide(), -1.f, 0.f);
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 0.0, 0, 0.0, false), 1);
			TestEqual(TEXT("a hold sets the side"), DriftCharge->GetWindwardSide(), 1.f, 0.f);
			DriftCharge->ClearHold();
			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			TestEqual(TEXT("kept without bDrifting"), DriftCharge->GetWindwardSide(), 1.f, 0.f);
		});

		It("sizes the sphere from the hull's box and hangs its bounds at the box's centre", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 0.0, 0, 0.0, false), 1);
			const FBox Box = Ship->GetModelBox();
			TestTrue(TEXT("the hull has a box"), Box.IsValid != 0);
			TestEqual(TEXT("radius = diameter * 0.5 * the longest side"),
				DriftCharge->GetShellRadiusCm(), static_cast<float>(Tuning->DriftChargeShellDiameter * 0.5 * Box.GetSize().GetMax()), 1e-2f);
			TestTrue(TEXT("the centre"), DriftCharge->GetShellCentreCm().Equals(Box.GetCenter(), 1e-3));
			const USphereComponent* Bounds = DriftCharge->GetShellBounds();
			const UProceduralMeshComponent* Mesh = DriftCharge->GetShellMesh();
			if (TestNotNull(TEXT("bounds"), Bounds) && TestNotNull(TEXT("mesh"), Mesh))
			{
				TestTrue(TEXT("the bounds are at the hull's centre"), Bounds->GetRelativeLocation().Equals(Box.GetCenter(), 1e-3));
				TestEqual(TEXT("the mesh sorts nearer than the flame"), Mesh->TranslucencySortDistanceOffset, -300.f, 0.f);
				TestTrue(TEXT("the mesh takes the shared bounds"), Mesh->bUseAttachParentBound);
				TestEqual(TEXT("the mesh is one section"), Mesh->GetNumSections(), 1);
				TestEqual(TEXT("the sphere's world scale is the radius"), static_cast<float>(Mesh->GetComponentScale().X),
					DriftCharge->GetShellRadiusCm(), 1e-2f);
				TestTrue(TEXT("the sphere is at the bounds"), Mesh->GetComponentLocation().Equals(Bounds->GetComponentLocation(), 1e-2));
			}

			Tuning->DriftChargeShellDiameter = 1.3f;
			Ship->ApplyShipTuning();
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 0.0, 0, 0.0, false), 1);
			TestEqual(TEXT("a new diameter measures again"),
				DriftCharge->GetShellRadiusCm(), static_cast<float>(1.3 * 0.5 * Box.GetSize().GetMax()), 1e-2f);

			Tuning->ModelRadiusM = 5.2f;
			Ship->ApplyShipTuning();
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 0.0, 0, 0.0, false), 1);
			TestEqual(TEXT("a new model size measures again"),
				DriftCharge->GetShellRadiusCm(), static_cast<float>(1.3 * 0.5 * Ship->GetModelBox().GetSize().GetMax()), 1e-2f);
			TestTrue(TEXT("and it grew"), DriftCharge->GetShellRadiusCm() > 1.3f * 0.5f * static_cast<float>(Box.GetSize().GetMax()) * 1.5f);
		});

		It("writes the charge colour of each level to the material", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			const FLinearColor Expected[] = { Tuning->DriftChargeBlueColour, Tuning->DriftChargeYellowColour, Tuning->DriftChargeRedColour };
			for (int32 Level = 0; Level < 3; ++Level)
			{
				DriftCharge->SetHold(SKKBDriftCharge::HeldState(Level, 0.0, 0, 0.0, false), 1);
				const FString Label = FString::Printf(TEXT("level %d"), Level);
				TestTrue(*(Label + TEXT(" visible")), IsShellVisible());
				TestTrue(*(Label + TEXT(" tint")), ColoursNear(Vector(SKKBDriftShellParams::Tint), Expected[Level]));
				TestEqual(*(Label + TEXT(" not the rainbow")), Scalar(SKKBDriftShellParams::Rainbow), 0.f, 0.f);
				TestEqual(*(Label + TEXT(" gain")), Scalar(SKKBDriftShellParams::Gain), 1.f, 1e-5f);
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 44.0, 0, 0.0, false), -1);
			TestEqual(TEXT("level 3 is the rainbow"), Scalar(SKKBDriftShellParams::Rainbow), 1.f, 0.f);
			TestEqual(TEXT("its phase"), Scalar(SKKBDriftShellParams::RainbowPhase), 0.5f, 1e-5f);
			TestEqual(TEXT("its saturation"), Scalar(SKKBDriftShellParams::WarpSaturation), Tuning->ExhaustWarpSaturation, 1e-5f);
			TestEqual(TEXT("the side"), Scalar(SKKBDriftShellParams::Side), -1.f, 0.f);
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 44.0, 0, 0.0, false), 1);
			TestEqual(TEXT("the other side"), Scalar(SKKBDriftShellParams::Side), 1.f, 0.f);
		});

		It("writes the airflow: gain, front, strengths, the cap from the tuning and the bands", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			Tuning->DriftChargeAirflowOpacity = 0.4f;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 0.0, 0, 0.0, false), 1);
			const FLinearColor Air = Vector(SKKBDriftShellParams::Air);
			TestEqual(TEXT("air gain"), Air.R, 1.f, 1e-5f);
			TestEqual(TEXT("air front"), Air.G, 0.52f, 1e-5f);
			TestEqual(TEXT("air wave"), Air.B, 0.44f, 1e-5f);
			TestEqual(TEXT("air streaks"), Air.A, 0.15f, 1e-5f);
			TestEqual(TEXT("air tint"), Scalar(SKKBDriftShellParams::AirTint), 0.5f, 1e-5f);
			TestEqual(TEXT("airflow opacity from the tuning"), Scalar(SKKBDriftShellParams::AirCap), 0.4f, 1e-5f);
			const FLinearColor Band0 = Vector(SKKBDriftShellParams::Band0);
			TestEqual(TEXT("band 0 angle"), Band0.R, 0.24f, 1e-5f);
			TestEqual(TEXT("band 0 light"), Band0.G, 1.f / 3.f, 1e-5f);
			TestEqual(TEXT("band 1 unused"), Vector(SKKBDriftShellParams::Band1).G, 0.f, 0.f);
			TestEqual(TEXT("band 2 unused"), Vector(SKKBDriftShellParams::Band2).G, 0.f, 0.f);
		});

		It("hides the sphere at frames 0 to 3 of a level up and brings it back by frame 8", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 0.0, 0, 0.0, false), 1);
			TestTrue(TEXT("shown without an explosion"), IsShellVisible());
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 2.0, false), 1);
			TestFalse(TEXT("hidden at frame 2"), IsShellVisible());
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 6.0, false), 1);
			TestTrue(TEXT("coming back at frame 6"), IsShellVisible());
			TestEqual(TEXT("gain halfway"), Scalar(SKKBDriftShellParams::Gain), 0.5f, 1e-5f);
		});

		It("hides the charge sphere on a release while the explosion event plays", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 60.0, 3, 0.0, true), 1);
			TestFalse(TEXT("the charge sphere is off"), IsShellVisible());
			TestTrue(TEXT("the explosion is there"), DriftCharge->GetState().Explosion.IsSet());
			TestTrue(TEXT("and it is drawn"), IsExplosionVisible());
		});

		It("draws an explosion as a second sphere with the same mesh and material, sorted nearer than the charge sphere", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 2, 0.0, false), 1);
			UProceduralMeshComponent* Explosion = DriftCharge->GetExplosionMesh();
			UProceduralMeshComponent* Charge = DriftCharge->GetShellMesh();
			const USphereComponent* Bounds = DriftCharge->GetShellBounds();
			if (!TestNotNull(TEXT("the explosion sphere"), Explosion) || !TestNotNull(TEXT("the charge sphere"), Charge)
				|| !TestNotNull(TEXT("the shared bounds"), Bounds))
			{
				return;
			}
			TestTrue(TEXT("visible on frame 0"), Explosion->IsVisible());
			TestFalse(TEXT("the charge sphere is hidden on frame 0 of a level up"), Charge->IsVisible());
			TestEqual(TEXT("sort offset"), Explosion->TranslucencySortDistanceOffset, -301.f, 0.f);
			TestTrue(TEXT("it takes the shared bounds"), Explosion->bUseAttachParentBound);
			TestTrue(TEXT("it hangs under the shared bounds"), Explosion->GetAttachParent() == Bounds);
			TestEqual(TEXT("one section"), Explosion->GetNumSections(), 1);
			TestEqual(TEXT("same vertex count as the charge sphere"),
				Explosion->GetProcMeshSection(0)->ProcVertexBuffer.Num(), Charge->GetProcMeshSection(0)->ProcVertexBuffer.Num());
			TestTrue(TEXT("same material asset"), ExplosionMid() && ShellMid()
				&& ExplosionMid()->GetBaseMaterial() == ShellMid()->GetBaseMaterial());
			TestTrue(TEXT("at the bounds"), Explosion->GetComponentLocation().Equals(Bounds->GetComponentLocation(), 1e-2));
			TestEqual(TEXT("scale 0.92 of the charge sphere on frame 0"), static_cast<float>(Explosion->GetComponentScale().X),
				DriftCharge->GetShellRadiusCm() * 0.92f, 1e-2f);
		});

		It("writes the burst look: burst on, kick, fracture, tier, pattern and the hard cut on frame 0", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 2, 0.0, false), 1);
			if (!TestNotNull(TEXT("the explosion sphere"), DriftCharge->GetExplosionMesh()))
			{
				return;
			}
			const float Pattern = DriftCharge->GetState().Explosion->PatternSeed;
			TestEqual(TEXT("burst"), ExplosionScalar(SKKBDriftShellParams::Burst), 1.f, 0.f);
			TestEqual(TEXT("the charge sphere is not a burst"), Scalar(SKKBDriftShellParams::Burst), 0.f, 0.f);
			FLinearColor Shape = ExplosionVector(SKKBDriftShellParams::BurstShape);
			TestEqual(TEXT("kick"), Shape.R, Tuning->DriftChargeExplosionStrength * (0.52f + 0.16f * 2.f), 1e-5f);
			TestEqual(TEXT("fracture"), Shape.G, 0.f, 1e-5f);
			TestEqual(TEXT("tier is the level"), Shape.B, 2.f, 0.f);
			TestEqual(TEXT("pattern is the event's seed"), Shape.A, Pattern, 1e-3f);
			TestEqual(TEXT("cut on frame 0"), ExplosionScalar(SKKBDriftShellParams::Cut), 1.f, 0.f);

			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 2, 6.0, false), 1);
			Shape = ExplosionVector(SKKBDriftShellParams::BurstShape);
			TestEqual(TEXT("fracture at frame 6"), Shape.G, 0.6f, 1e-5f);
			TestEqual(TEXT("kick at frame 6"), Shape.R, Tuning->DriftChargeExplosionStrength * 0.84f * FMath::Sqrt(0.4f), 1e-5f);
			TestEqual(TEXT("no cut after frame 0"), ExplosionScalar(SKKBDriftShellParams::Cut), 0.f, 0.f);
			TestEqual(TEXT("scale at frame 6"), static_cast<float>(DriftCharge->GetExplosionMesh()->GetComponentScale().X),
				DriftCharge->GetShellRadiusCm() * (1.65f + 0.19f * (1.f - 0.16f)), 1e-2f);
		});

		It("colours the explosion of every row of the rules: three level ups, three releases, and none without an event", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			struct FRow
			{
				int32 Level;
				bool bRelease;
				EDriftColour Colour;
				const TCHAR* Label;
			};
			const FRow Rows[] = {
				{ 1, false, EDriftColour::Blue, TEXT("level up 0 to 1") },
				{ 2, false, EDriftColour::Yellow, TEXT("level up 1 to 2") },
				{ 3, false, EDriftColour::Red, TEXT("level up 2 to 3") },
				{ 1, true, EDriftColour::Blue, TEXT("release 1") },
				{ 2, true, EDriftColour::Yellow, TEXT("release 2") },
				{ 3, true, EDriftColour::Rainbow, TEXT("release 3") },
			};
			for (const FRow& Row : Rows)
			{
				DriftCharge->SetHold(SKKBDriftCharge::HeldState(Row.Level, 44.0, Row.Level, 0.0, Row.bRelease), 1);
				if (!TestTrue(*FString::Printf(TEXT("%s: the explosion is drawn"), Row.Label), IsExplosionVisible()))
				{
					continue;
				}
				TestTrue(*FString::Printf(TEXT("%s: tint"), Row.Label),
					ColoursNear(ExplosionVector(SKKBDriftShellParams::Tint), SKKBDriftCharge::TintOf(Row.Colour, *Tuning)));
				const bool bRainbow = Row.Colour == EDriftColour::Rainbow;
				TestEqual(*FString::Printf(TEXT("%s: rainbow"), Row.Label),
					ExplosionScalar(SKKBDriftShellParams::Rainbow), bRainbow ? 1.f : 0.f, 0.f);
				TestEqual(*FString::Printf(TEXT("%s: rainbow phase"), Row.Label),
					ExplosionScalar(SKKBDriftShellParams::RainbowPhase), 0.5f, 1e-5f);
				TestEqual(*FString::Printf(TEXT("%s: saturation"), Row.Label),
					ExplosionScalar(SKKBDriftShellParams::WarpSaturation), Tuning->ExhaustWarpSaturation, 1e-5f);
			}

			DriftCharge->SetHold(SKKBDriftCharge::HeldState(2, 44.0, 0, 0.0, false), 1);
			TestFalse(TEXT("no event: no explosion"), IsExplosionVisible());
			TestTrue(TEXT("no event: the charge sphere is there"), IsShellVisible());
		});

		It("keeps the rainbow phase of a rainbow release running with the age", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 44.0, 3, 2.0, true), 1);
			TestEqual(TEXT("phase two frames after the event"),
				ExplosionScalar(SKKBDriftShellParams::RainbowPhase), 46.f / 88.f, 1e-5f);
		});

		It("draws no explosion with a strength of 0", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			Tuning->DriftChargeExplosionStrength = 0.f;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 60.0, 3, 0.0, true), 1);
			TestFalse(TEXT("no explosion"), IsExplosionVisible());
		});

		It("takes OnDriftBoost as the only release trigger and shows frame 0 first", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(3);
			DriftCharge->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			if (TestTrue(TEXT("the explosion"), DriftCharge->GetState().Explosion.IsSet()))
			{
				TestTrue(TEXT("a release"), DriftCharge->GetState().Explosion->bRelease);
				TestEqual(TEXT("level"), DriftCharge->GetState().Explosion->Level, 3);
				TestEqual(TEXT("frame 0 on the frame of the event"), ExplosionAgeFrames(DriftCharge->GetState()), 0.0, 1e-9);
			}
			TestTrue(TEXT("frame 0 is drawn at 30 fps"), IsExplosionVisible());
			TestEqual(TEXT("with the hard cut"), ExplosionScalar(SKKBDriftShellParams::Cut), 1.f, 0.f);
			if (const UProceduralMeshComponent* Explosion = DriftCharge->GetExplosionMesh())
			{
				TestEqual(TEXT("at scale 0.92"), static_cast<float>(Explosion->GetComponentScale().X),
					DriftCharge->GetShellRadiusCm() * 0.92f, 1e-2f);
			}
			DriftCharge->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			TestEqual(TEXT("frame 2 at 30 fps"), ExplosionAgeFrames(DriftCharge->GetState()), 2.0, 1e-6);
			TestEqual(TEXT("no cut on frame 2"), ExplosionScalar(SKKBDriftShellParams::Cut), 0.f, 0.f);
			Ship->OnDriftBoost.Broadcast(0);
			DriftCharge->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			TestEqual(TEXT("an event of level 0 changes nothing"), ExplosionAgeFrames(DriftCharge->GetState()), 4.0, 1e-6);
			DriftCharge->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			DriftCharge->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			TestFalse(TEXT("gone at frame 8"), IsExplosionVisible());
		});

		It("draws the shards as one mesh of a fixed vertex count under the shared bounds, sorted over the explosion", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(2, 60.0, 0, 0.0, false), 1);
			UProceduralMeshComponent* Strokes = DriftCharge->GetStrokeMesh();
			const USphereComponent* Bounds = DriftCharge->GetShellBounds();
			if (!TestNotNull(TEXT("the stroke mesh"), Strokes) || !TestNotNull(TEXT("the shared bounds"), Bounds))
			{
				return;
			}
			TestTrue(TEXT("visible while charging"), Strokes->IsVisible());
			TestEqual(TEXT("sort offset"), Strokes->TranslucencySortDistanceOffset, -302.f, 0.f);
			TestTrue(TEXT("it takes the shared bounds"), Strokes->bUseAttachParentBound);
			TestTrue(TEXT("it hangs under the shared bounds"), Strokes->GetAttachParent() == Bounds);
			TestEqual(TEXT("one section"), Strokes->GetNumSections(), 1);
			TestEqual(TEXT("the vertex count never changes"), Strokes->GetProcMeshSection(0)->ProcVertexBuffer.Num(), SKKBDriftShards::MaxStrokeVertices);
			TestTrue(TEXT("the stroke material"), Strokes->GetMaterial(0) == DriftCharge->StrokeMaterial.Get());
			TestTrue(TEXT("at the bounds"), Strokes->GetComponentLocation().Equals(Bounds->GetComponentLocation(), 1e-2));
			TestEqual(TEXT("the shell radius is its scale"), static_cast<float>(Strokes->GetComponentScale().X),
				DriftCharge->GetShellRadiusCm(), 1e-2f);
			TestTrue(TEXT("there are shards"), LitStrokeVertices() > 0);
		});

		It("draws the shards in the charge colour with the tuning's opacity, and none at an opacity of 0", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			Tuning->DriftChargeIntakeOpacity = 0.3f;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(2, 60.0, 0, 0.0, false), 1);
			const FProcMeshSection* Section = StrokeSection();
			if (!TestNotNull(TEXT("the section"), Section))
			{
				return;
			}
			float HighestAlpha = 0.f;
			int32 NotRed = 0;
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				HighestAlpha = FMath::Max(HighestAlpha, static_cast<float>(Vertex.UV1.Y));
				// Red tint: red above blue above green, whatever the light and the white.
				NotRed += Vertex.UV0.X >= Vertex.UV1.X && Vertex.UV1.X >= Vertex.UV0.Y ? 0 : 1;
			}
			TestEqual(TEXT("the highest alpha is the tuning's opacity"), HighestAlpha, 0.3f, 1e-5f);
			TestEqual(TEXT("vertices that are not the red tint"), NotRed, 0);

			Tuning->DriftChargeIntakeOpacity = 0.f;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(2, 60.0, 0, 0.0, false), 1);
			TestFalse(TEXT("no shards at an opacity of 0"), IsStrokeVisible());
		});

		It("hides the shards with the sphere at frames 0 to 3 of a level up and brings them back with the chips", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 2.0, false), 1);
			TestFalse(TEXT("nothing at frame 2"), IsStrokeVisible());
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 6.0, false), 1);
			TestTrue(TEXT("shards and chips at frame 6"), IsStrokeVisible());
			const int32 WithChips = LitStrokeVertices();
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			TestEqual(TEXT("three chips of the explosion on top of the shards"),
				WithChips - LitStrokeVertices(), 3 * SKKBDriftShards::VerticesPerStroke);
		});

		It("plays the chips of a release in the explosion colour although the charge layer is off", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 2.0, true), 1);
			TestFalse(TEXT("no chips before the sphere fractures"), IsStrokeVisible());

			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 5.0, true), 1);
			TestFalse(TEXT("the charge sphere is off"), IsShellVisible());
			if (!TestTrue(TEXT("the chips are drawn"), IsStrokeVisible()))
			{
				return;
			}
			TestEqual(TEXT("three chips and nothing else"), LitStrokeVertices(), 3 * SKKBDriftShards::VerticesPerStroke);
			int32 NotBlue = 0;
			const FProcMeshSection* Section = StrokeSection();
			for (int32 Index = 0; Section && Index < Section->ProcVertexBuffer.Num(); ++Index)
			{
				const FProcMeshVertex& Vertex = Section->ProcVertexBuffer[Index];
				// Release 1 is blue: blue above green above red, whatever the light and the white.
				NotBlue += Vertex.UV1.X >= Vertex.UV0.Y && Vertex.UV0.Y >= Vertex.UV0.X ? 0 : 1;
			}
			TestEqual(TEXT("vertices that are not the blue tint"), NotBlue, 0);

			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 60.0, 3, 5.0, true), 1);
			TestEqual(TEXT("seven chips of a level 3 release"), LitStrokeVertices(), 7 * SKKBDriftShards::VerticesPerStroke);
		});

		It("keeps every shard and chip inside the shared bounds", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			double Farthest = 0.0;
			for (const double Clock : { 0.0, 20.0, 60.0, 133.0 })
			{
				for (const double Frame : { 4.0, 5.0, 6.0, 7.0 })
				{
					DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, Clock, 3, Frame, false), 1);
					const FProcMeshSection* Section = StrokeSection();
					if (!TestNotNull(TEXT("the section"), Section))
					{
						return;
					}
					for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
					{
						Farthest = FMath::Max(Farthest, Vertex.Position.Size());
					}
				}
			}
			TestTrue(*FString::Printf(TEXT("the farthest vertex is %.3f shell radii"), Farthest), Farthest <= SKKBDriftCharge::BoundsRadiusPerShellRadius);
		});

		It("ignores events while held and clears everything, the hold included, on a relocation", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(2, 10.0, 0, 0.0, false), 1);
			Ship->OnDriftBoost.Broadcast(1);
			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			TestFalse(TEXT("no explosion from an event while held"), DriftCharge->GetState().Explosion.IsSet());
			TestTrue(TEXT("held"), DriftCharge->IsHeld());

			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
			TestFalse(TEXT("the hold is gone"), DriftCharge->IsHeld());
			TestFalse(TEXT("the sphere is hidden"), IsShellVisible());
			TestEqual(TEXT("the alpha is 0"), DriftCharge->GetState().Alpha, 0.f, 0.f);

			Ship->OnDriftBoost.Broadcast(2);
			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(-100000.0, 20000.0, -50000.0)));
			TestFalse(TEXT("a relocation drops a running explosion"), DriftCharge->GetState().Explosion.IsSet());
			TestFalse(TEXT("and stops drawing it"), IsExplosionVisible());
		});

		It("flashes all five hull parts in the colour of the level being charged", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			const FLinearColor Expected[] = { Tuning->DriftChargeBlueColour, Tuning->DriftChargeYellowColour, Tuning->DriftChargeRedColour };
			for (int32 Level = 0; Level < 3; ++Level)
			{
				DriftCharge->SetHold(SKKBDriftCharge::HeldState(Level, 60.0, 0, 0.0, false), 1);
				CheckEveryPart(*FString::Printf(TEXT("level %d"), Level), Tuning->DriftChargeHullFlashStrength, Expected[Level]);
				TestEqual(TEXT("the flash adds no rim"), PartData(ESKKBShipPart::Hull, SKKBRewardFx::HullRimDataIndex), 0.f);
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 44.0, 0, 0.0, false), -1);
			const FLinearColor Rainbow = SKKBExhaustColour::WarpSlot(0.5f, 1.f, 1.f, Tuning->ExhaustWarpSaturation);
			CheckEveryPart(TEXT("level 3"), Tuning->DriftChargeHullFlashStrength, Rainbow);

			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			CheckEveryPart(TEXT("a held frame shows the pulse again"), Tuning->DriftChargeHullFlashStrength, Rainbow);
		});

		It("lights nothing without gameplay input", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			for (int32 Frame = 0; Frame < 4; ++Frame)
			{
				DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			}
			CheckEveryPart(TEXT("idle"), 0.f, FLinearColor::Black);
		});

		It("does not flash in frames 0 to 3 of a level up, brings it back with the reveal, and not on a release or at strength 0", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 2.0, false), 1);
			CheckEveryPart(TEXT("frame 2 of a level up"), 0.f, FLinearColor::Black);
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 1, 6.0, false), 1);
			CheckEveryPart(TEXT("frame 6 of a level up"), Tuning->DriftChargeHullFlashStrength * 0.5f, Tuning->DriftChargeYellowColour);
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(3, 60.0, 3, 0.0, true), 1);
			CheckEveryPart(TEXT("a release"), 0.f, FLinearColor::Black);
			Tuning->DriftChargeHullFlashStrength = 0.f;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			CheckEveryPart(TEXT("strength 0"), 0.f, FLinearColor::Black);
		});

		It("flashes beside another source's rim, and the hull goes back to its colour when the flash ends", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			Ship->SetHullGlow(TEXT("OtherSource"), { 0.3f, 0.f });
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			TestEqual(TEXT("the other source's rim stays"), PartData(ESKKBShipPart::Hull, SKKBRewardFx::HullRimDataIndex), 0.3f);
			CheckEveryPart(TEXT("flash over a rim"), Tuning->DriftChargeHullFlashStrength, Tuning->DriftChargeYellowColour);

			DriftCharge->ClearHold();
			TestEqual(TEXT("the rim is still there"), PartData(ESKKBShipPart::Hull, SKKBRewardFx::HullRimDataIndex), 0.3f);
			TestTrue(TEXT("the flash colour is gold again"), PartColour(ESKKBShipPart::Hull).Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			CheckEveryPart(TEXT("flash ended"), 0.f, FLinearColor::Black);
			Ship->SetHullGlow(TEXT("OtherSource"), {});
		});

		It("takes the pulse off while the game is paused and shows it again on resume", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			TestTrue(TEXT("it ticks while paused to clear the flash"), DriftCharge->PrimaryComponentTick.bTickEvenWhenPaused);
			AWorldSettings* Settings = World->GetWorldSettings();
			APlayerState* Pauser = World->SpawnActor<APlayerState>();
			if (!TestNotNull(TEXT("world settings"), Settings) || !TestNotNull(TEXT("a player state to pause"), Pauser))
			{
				return;
			}
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			CheckEveryPart(TEXT("lit"), Tuning->DriftChargeHullFlashStrength, Tuning->DriftChargeYellowColour);

			Settings->SetPauserPlayerState(Pauser);
			TestTrue(TEXT("the world is paused"), World->IsPaused());
			DriftCharge->TickComponent(FrameS, LEVELTICK_PauseTick, nullptr);
			CheckEveryPart(TEXT("paused"), 0.f, FLinearColor::Black);

			Settings->SetPauserPlayerState(nullptr);
			DriftCharge->TickComponent(FrameS, LEVELTICK_All, nullptr);
			CheckEveryPart(TEXT("resumed"), Tuning->DriftChargeHullFlashStrength, Tuning->DriftChargeYellowColour);
		});

		It("is gone after the hold ends, after a relocation and after EndPlay", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			const FLinearColor Yellow = Tuning->DriftChargeYellowColour;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			CheckEveryPart(TEXT("lit"), Tuning->DriftChargeHullFlashStrength, Yellow);
			DriftCharge->ClearHold();
			CheckEveryPart(TEXT("after the hold ends"), 0.f, FLinearColor::Black);

			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
			CheckEveryPart(TEXT("after a relocation"), 0.f, FLinearColor::Black);

			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);
			TArray<const UStaticMeshComponent*> Parts;
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
			{
				Parts.Add(Ship->GetPartComponent(static_cast<ESKKBShipPart>(Index)));
			}
			World->DestroyActor(Ship);
			for (int32 Index = 0; Index < Parts.Num(); ++Index)
			{
				const TArray<float>& Data = Parts[Index]->GetCustomPrimitiveData().Data;
				TestEqual(*FString::Printf(TEXT("after EndPlay: part %d flash"), Index),
					Data.IsValidIndex(SKKBRewardFx::HullFlashDataIndex) ? Data[SKKBRewardFx::HullFlashDataIndex] : 0.f, 0.f);
			}
		});

		It("leaves no flash on a part that is swapped, emptied or detached while it shows", [this]()
		{
			if (!DriftCharge)
			{
				return;
			}
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			if (!TestNotNull(TEXT("a cube mesh"), Cube))
			{
				return;
			}
			const FLinearColor Yellow = Tuning->DriftChargeYellowColour;
			DriftCharge->SetHold(SKKBDriftCharge::HeldState(1, 60.0, 0, 0.0, false), 1);

			Ship->ShipDishMesh = Cube;
			Ship->ShipWingLeftMesh = nullptr;
			Ship->ApplyShipTuning();
			CheckEveryPart(TEXT("parts swapped and emptied"), Tuning->DriftChargeHullFlashStrength, Yellow);

			Ship->GetPartComponent(ESKKBShipPart::WingRight)->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			Ship->ShipModelMesh = Cube;
			Ship->ApplyShipTuning();
			DriftCharge->ClearHold();
			CheckEveryPart(TEXT("the flash ended with a part detached and the hull swapped"), 0.f, FLinearColor::Black);

			Ship->ShipModelMesh = nullptr;
			Ship->ShipWingLeftMesh = Cube;
			Ship->ApplyShipTuning();
			CheckEveryPart(TEXT("a later swap brings nothing back"), 0.f, FLinearColor::Black);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/MaterialBillboardComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Ship/Exhaust/SKKBDriftBoost.h"
#include "Ship/Exhaust/SKKBDriftBoostComponent.h"
#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/Exhaust/SKKBExhaustFlameComponent.h"
#include "Ship/Exhaust/SKKBExhaustMaterialParams.h"
#include "Ship/Exhaust/SKKBExhaustMath.h"
#include "Ship/Exhaust/SKKBExhaustShape.h"
#include "Ship/Exhaust/Tests/SKKBExhaustTestTuning.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBDriftBoostSpecDetail
{
	constexpr float BoostLeftS = 0.8f;
	constexpr float AlignedSlipDeg = 10.f;
	constexpr float SidewaysSlipDeg = 120.f;
	constexpr double FrameS = 1.0 / SKKBDriftBoost::PrototypeFramesPerSecond;

	/** A release past its first frame at AgeFrames, fully active. */
	SKKBDriftBoost::FRelease ReleaseAt(const int32 Level, const double AgeFrames)
	{
		SKKBDriftBoost::FRelease Release = SKKBDriftBoost::Begin(Level);
		Release.AgeS = AgeFrames * FrameS;
		Release.bFirstFrameShown = true;
		return Release;
	}

	bool ColoursNear(const FLinearColor& A, const FLinearColor& B, const float Tolerance = 1e-4f)
	{
		return FMath::IsNearlyEqual(A.R, B.R, Tolerance) && FMath::IsNearlyEqual(A.G, B.G, Tolerance)
			&& FMath::IsNearlyEqual(A.B, B.B, Tolerance);
	}

	/** The prototype's tint(): c toward Target by Weight, then toward white by Highlight. */
	FLinearColor Tinted(const FLinearColor& Colour, const FLinearColor& Target, const float Weight, const float Highlight)
	{
		return FMath::Lerp(FMath::Lerp(Colour, Target, Weight), FLinearColor::White, Highlight);
	}
}

BEGIN_DEFINE_SPEC(FSKKBDriftBoostSpec, "SKKB.Ship.Exhaust.DriftBoost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	USKKBShipTuning* Tuning = nullptr;

	/** The component tests' bare game world and BP_SKKBShip, as the exhaust component spec makes them. */
	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBExhaustFlameComponent* Exhaust = nullptr;
	USKKBDriftBoostComponent* DriftBoost = nullptr;

	/** Starts the ship with Tuning and holds the exhaust at full throttle, which also redraws it. */
	void BeginShip()
	{
		SetShipTuning(Ship, Tuning);
		Ship->DispatchBeginPlay();
		Redraw();
	}

	void Redraw(const float WarpMix = 0.f, const float AfterburnerMix = 0.f)
	{
		FSKKBExhaustLevels Held;
		Held.Throttle = 1.f;
		Held.Burner = AfterburnerMix;
		Held.AfterburnerMix = AfterburnerMix;
		Held.WarpMix = WarpMix;
		Held.MotionTimeS = 1.0;
		Exhaust->SetHold(Held);
	}

	UMaterialInstanceDynamic* PieceMid(const int32 Index) const
	{
		const UProceduralMeshComponent* Piece = Exhaust->GetPiece(Index);
		return Piece ? Cast<UMaterialInstanceDynamic>(Piece->GetMaterial(0)) : nullptr;
	}

	float Scalar(UMaterialInstanceDynamic* Mid, const FName Name) const
	{
		return Mid ? Mid->K2_GetScalarParameterValue(Name) : -1.f;
	}

	FLinearColor Vector(UMaterialInstanceDynamic* Mid, const FName Name) const
	{
		return Mid ? Mid->K2_GetVectorParameterValue(Name) : FLinearColor::Black;
	}

	UMaterialInstanceDynamic* NozzleMid() const
	{
		const UMaterialBillboardComponent* Nozzle = Exhaust->GetNozzleGlow();
		return Nozzle ? Cast<UMaterialInstanceDynamic>(Nozzle->GetMaterial(0)) : nullptr;
	}

END_DEFINE_SPEC(FSKKBDriftBoostSpec)

void FSKKBDriftBoostSpec::Define()
{
	BeforeEach([this]()
	{
		Tuning = MakeSKKBExhaustProtoTuning();
	});

	Describe("The flame tint", [this]()
	{
		It("gives each level its colours and the red root of the rainbow", [this]()
		{
			const SKKBDriftBoost::FFlameTint Blue = SKKBDriftBoost::FlameTintAt(
				SKKBDriftBoostSpecDetail::ReleaseAt(1, 10.0), *Tuning);
			const SKKBDriftBoost::FFlameTint Yellow = SKKBDriftBoost::FlameTintAt(
				SKKBDriftBoostSpecDetail::ReleaseAt(2, 10.0), *Tuning);
			const SKKBDriftBoost::FFlameTint Red = SKKBDriftBoost::FlameTintAt(
				SKKBDriftBoostSpecDetail::ReleaseAt(3, 10.0), *Tuning);

			TestEqual(TEXT("level 1 is blue"), Blue.Level, 1);
			TestTrue(TEXT("level 1 body"), SKKBDriftBoostSpecDetail::ColoursNear(Blue.Body, Tuning->DriftBoostBlueBodyColour));
			TestTrue(TEXT("level 1 edge"), SKKBDriftBoostSpecDetail::ColoursNear(Blue.Edge, Tuning->DriftBoostBlueEdgeColour));
			TestTrue(TEXT("level 2 body"), SKKBDriftBoostSpecDetail::ColoursNear(Yellow.Body, Tuning->DriftBoostYellowBodyColour));
			TestTrue(TEXT("level 2 edge"), SKKBDriftBoostSpecDetail::ColoursNear(Yellow.Edge, Tuning->DriftBoostYellowEdgeColour));
			TestTrue(TEXT("level 3 body"), SKKBDriftBoostSpecDetail::ColoursNear(Red.Body, Tuning->DriftBoostRedBodyColour));
			TestTrue(TEXT("level 3 edge"), SKKBDriftBoostSpecDetail::ColoursNear(Red.Edge, Tuning->DriftBoostRedEdgeColour));
			for (const SKKBDriftBoost::FFlameTint& Tint : { Blue, Yellow, Red })
			{
				TestTrue(TEXT("the red colour is the level 3 body"),
					SKKBDriftBoostSpecDetail::ColoursNear(Tint.Red, Tuning->DriftBoostRedBodyColour));
				TestEqual(TEXT("the red root"), Tint.RedRoot, 0.1f, 1e-6f);
				TestEqual(TEXT("the rainbow start"), Tint.RainbowStart, 0.2f, 1e-6f);
			}
		});

		It("fades level 1 in over three frames with a highlight peak", [this]()
		{
			const auto TintAtFrames = [this](const double AgeFrames)
			{
				return SKKBDriftBoost::FlameTintAt(SKKBDriftBoostSpecDetail::ReleaseAt(1, AgeFrames), *Tuning);
			};
			TestEqual(TEXT("age 0: no weight"), TintAtFrames(0.0).Weight, 0.f, 1e-6f);
			TestEqual(TEXT("age 0: no highlight"), TintAtFrames(0.0).Highlight, 0.f, 1e-6f);
			TestEqual(TEXT("age 1.5: half the entry"), TintAtFrames(1.5).Weight, 0.5f, 1e-5f);
			TestEqual(TEXT("age 1.5: the highlight peak"), TintAtFrames(1.5).Highlight, 0.5f, 1e-5f);
			TestEqual(TEXT("age 3: full weight"), TintAtFrames(3.0).Weight, 1.f, 1e-5f);
			TestEqual(TEXT("age 3: no highlight"), TintAtFrames(3.0).Highlight, 0.f, 1e-5f);
			TestEqual(TEXT("age 10: full weight"), TintAtFrames(10.0).Weight, 1.f, 1e-5f);
			TestEqual(TEXT("the age in frames"), TintAtFrames(10.0).AgeFrames, 10.f, 1e-4f);

			Tuning->DriftBoostFlashStrength = 0.5f;
			TestEqual(TEXT("the flash strength scales the highlight"), TintAtFrames(1.5).Highlight, 0.25f, 1e-5f);
			Tuning->DriftBoostFlashStrength = 0.f;
			TestEqual(TEXT("flash strength 0 turns the highlight off"), TintAtFrames(1.5).Highlight, 0.f, 1e-6f);
		});

		It("starts levels 2 and 3 at full weight with no highlight", [this]()
		{
			for (const int32 Level : { 2, 3 })
			{
				const SKKBDriftBoost::FFlameTint Tint = SKKBDriftBoost::FlameTintAt(
					SKKBDriftBoostSpecDetail::ReleaseAt(Level, 0.0), *Tuning);
				TestEqual(*FString::Printf(TEXT("level %d weight at age 0"), Level), Tint.Weight, 1.f, 1e-6f);
				TestEqual(*FString::Printf(TEXT("level %d highlight at age 0"), Level), Tint.Highlight, 0.f, 1e-6f);
			}
		});

		It("weights the tint by the eased activity", [this]()
		{
			SKKBDriftBoost::FRelease Release = SKKBDriftBoostSpecDetail::ReleaseAt(2, 10.0);
			Release.Activity = 0.5f;
			TestEqual(TEXT("activity 0.5 eases to 0.5"), SKKBDriftBoost::FlameTintAt(Release, *Tuning).Weight, 0.5f, 1e-5f);
			Release.Activity = 0.25f;
			TestEqual(TEXT("activity 0.25 eases to 0.15625"),
				SKKBDriftBoost::FlameTintAt(Release, *Tuning).Weight, 0.15625f, 1e-5f);
		});

		It("is no tint without a release", [this]()
		{
			const SKKBDriftBoost::FFlameTint Tint = SKKBDriftBoost::FlameTintAt(SKKBDriftBoost::FRelease(), *Tuning);
			TestEqual(TEXT("level"), Tint.Level, 0);
			TestEqual(TEXT("weight"), Tint.Weight, 0.f, 0.f);

			const FSKKBExhaustColours Afterburner = SKKBExhaustColour::Evaluate(1.f, 1.f, 1.f, 0.f, 0.f, *Tuning);
			FSKKBExhaustColours Tinted = Afterburner;
			SKKBDriftBoost::ApplyTint(Tinted, Tint, Tuning->ExhaustWarpSaturation);
			TestTrue(TEXT("the afterburner alone leaves the nozzle tint"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.NozzleTint, Afterburner.NozzleTint, 0.f));
			TestTrue(TEXT("and the sparkles"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Sparkle[2], Afterburner.Sparkle[2], 0.f));
		});
	});

	Describe("Applying the tint", [this]()
	{
		It("moves the glows toward the body, the root core toward white and the sparkles toward the edge", [this]()
		{
			const FSKKBExhaustColours Base = SKKBExhaustColour::Evaluate(1.f, 0.f, 0.f, 0.f, 0.f, *Tuning);
			FSKKBExhaustColours Tinted = Base;
			const SKKBDriftBoost::FFlameTint Tint = SKKBDriftBoost::FlameTintAt(
				SKKBDriftBoostSpecDetail::ReleaseAt(2, 10.0), *Tuning);
			SKKBDriftBoost::ApplyTint(Tinted, Tint, Tuning->ExhaustWarpSaturation);

			const FLinearColor& Body = Tuning->DriftBoostYellowBodyColour;
			TestTrue(TEXT("nozzle tint"), SKKBDriftBoostSpecDetail::ColoursNear(Tinted.NozzleTint, Body));
			TestTrue(TEXT("root rim"), SKKBDriftBoostSpecDetail::ColoursNear(Tinted.RootRim, Body));
			TestTrue(TEXT("light"), SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Light, Body));
			TestTrue(TEXT("thruster"), SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Thruster, Body));
			TestTrue(TEXT("root core goes to white"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.RootCore, FLinearColor::White));
			for (int32 Index = 0; Index < 5; ++Index)
			{
				TestTrue(*FString::Printf(TEXT("sparkle %d"), Index),
					SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Sparkle[Index], Tuning->DriftBoostYellowEdgeColour));
			}
			TestTrue(TEXT("the flame families stay: the shader tints them"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Core, Base.Core, 0.f)
				&& SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Teeth, Base.Teeth, 0.f)
				&& SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Deep, Base.Deep, 0.f));
		});

		It("sends the level 3 sparkles to their rainbow slots", [this]()
		{
			const FSKKBExhaustColours Base = SKKBExhaustColour::Evaluate(1.f, 0.f, 0.f, 0.f, 0.f, *Tuning);
			FSKKBExhaustColours Tinted = Base;
			const SKKBDriftBoost::FFlameTint Tint = SKKBDriftBoost::FlameTintAt(
				SKKBDriftBoostSpecDetail::ReleaseAt(3, 12.0), *Tuning);
			SKKBDriftBoost::ApplyTint(Tinted, Tint, Tuning->ExhaustWarpSaturation);

			for (int32 Index = 0; Index < 5; ++Index)
			{
				const FLinearColor Slot = SKKBExhaustColour::WarpSlot(
					0.58f - 12.f * 0.028f - Index * 0.17f, 1.f, 0.92f, Tuning->ExhaustWarpSaturation);
				TestTrue(*FString::Printf(TEXT("sparkle %d"), Index),
					SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Sparkle[Index], Slot));
			}
			TestFalse(TEXT("the slots differ from one another"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Sparkle[0], Tinted.Sparkle[1], 1e-3f));
		});

		It("mixes by the weight and adds the level 1 highlight toward white", [this]()
		{
			const FSKKBExhaustColours Base = SKKBExhaustColour::Evaluate(1.f, 0.f, 0.f, 0.f, 0.f, *Tuning);
			FSKKBExhaustColours Tinted = Base;
			const SKKBDriftBoost::FFlameTint Tint = SKKBDriftBoost::FlameTintAt(
				SKKBDriftBoostSpecDetail::ReleaseAt(1, 1.5), *Tuning);
			SKKBDriftBoost::ApplyTint(Tinted, Tint, Tuning->ExhaustWarpSaturation);

			const FLinearColor& Body = Tuning->DriftBoostBlueBodyColour;
			TestTrue(TEXT("nozzle tint: half toward the body, then half toward white"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.NozzleTint,
					SKKBDriftBoostSpecDetail::Tinted(Base.NozzleTint, Body, 0.5f, 0.5f)));
			TestTrue(TEXT("root core: half toward white, then half toward white"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.RootCore,
					SKKBDriftBoostSpecDetail::Tinted(Base.RootCore, FLinearColor::White, 0.5f, 0.5f)));
			TestTrue(TEXT("sparkle 3"),
				SKKBDriftBoostSpecDetail::ColoursNear(Tinted.Sparkle[3],
					SKKBDriftBoostSpecDetail::Tinted(Base.Sparkle[3], Tuning->DriftBoostBlueEdgeColour, 0.5f, 0.5f)));
		});
	});

	Describe("Advancing a release", [this]()
	{
		It("keeps the first rendered frame at age 0 at a 30 fps step", [this]()
		{
			SKKBDriftBoost::FRelease Release = SKKBDriftBoost::Begin(1);
			TestEqual(TEXT("the event starts at full activity"), Release.Activity, 1.f, 0.f);
			TestFalse(TEXT("the first frame has not been shown"), Release.bFirstFrameShown);

			TestTrue(TEXT("the first frame keeps the release"), SKKBDriftBoost::Advance(Release, 1.0 / 30.0,
				SKKBDriftBoostSpecDetail::BoostLeftS, SKKBDriftBoostSpecDetail::AlignedSlipDeg, false));
			TestEqual(TEXT("age 0 on the first frame"), Release.AgeS, 0.0, 0.0);
			TestEqual(TEXT("no fade-in on the first frame"), Release.Activity, 1.f, 0.f);
			TestTrue(TEXT("the first frame is marked shown"), Release.bFirstFrameShown);

			SKKBDriftBoost::Advance(Release, 1.0 / 30.0,
				SKKBDriftBoostSpecDetail::BoostLeftS, SKKBDriftBoostSpecDetail::AlignedSlipDeg, false);
			TestEqual(TEXT("the second frame is two prototype frames old"),
				Release.AgeS * SKKBDriftBoost::PrototypeFramesPerSecond, 2.0, 1e-9);
		});

		It("fades out in 0.1 s when the boost ends, then drops the release", [this]()
		{
			SKKBDriftBoost::FRelease Release = SKKBDriftBoost::Begin(2);
			SKKBDriftBoost::Advance(Release, 1.0 / 60.0, SKKBDriftBoostSpecDetail::BoostLeftS, 10.f, false);

			TestTrue(TEXT("half of the fade keeps the release"), SKKBDriftBoost::Advance(Release, 0.05, 0.f, 10.f, false));
			TestEqual(TEXT("activity after 0.05 s"), Release.Activity, 0.5f, 1e-5f);
			TestFalse(TEXT("the end of the fade drops the release"), SKKBDriftBoost::Advance(Release, 0.05, 0.f, 10.f, false));
			TestEqual(TEXT("activity after 0.1 s"), Release.Activity, 0.f, 1e-5f);
		});

		It("fades out past 90 degrees of slip and back in when the slip returns", [this]()
		{
			using namespace SKKBDriftBoostSpecDetail;
			SKKBDriftBoost::FRelease Release = SKKBDriftBoost::Begin(3);
			SKKBDriftBoost::Advance(Release, 1.0 / 60.0, BoostLeftS, AlignedSlipDeg, false);

			TestTrue(TEXT("sideways keeps the release"), SKKBDriftBoost::Advance(Release, 0.05, BoostLeftS, SidewaysSlipDeg, false));
			TestEqual(TEXT("half faded"), Release.Activity, 0.5f, 1e-5f);
			TestTrue(TEXT("the boost still runs, so the faded release stays"),
				SKKBDriftBoost::Advance(Release, 0.05, BoostLeftS, SidewaysSlipDeg, false));
			TestEqual(TEXT("faded out"), Release.Activity, 0.f, 1e-5f);

			SKKBDriftBoost::Advance(Release, 0.05, BoostLeftS, AlignedSlipDeg, false);
			TestEqual(TEXT("half back in"), Release.Activity, 0.5f, 1e-5f);
			SKKBDriftBoost::Advance(Release, 0.05, BoostLeftS, AlignedSlipDeg, false);
			TestEqual(TEXT("fully back in"), Release.Activity, 1.f, 1e-5f);

			SKKBDriftBoost::Advance(Release, 0.05, BoostLeftS, SKKBDriftBoost::MaxLiveSlipDeg, false);
			TestEqual(TEXT("exactly 90 degrees is still live"), Release.Activity, 1.f, 1e-5f);
		});

		It("drops the release while the warp is on", [this]()
		{
			SKKBDriftBoost::FRelease Release = SKKBDriftBoost::Begin(2);
			SKKBDriftBoost::Advance(Release, 1.0 / 60.0, SKKBDriftBoostSpecDetail::BoostLeftS, 10.f, false);
			TestFalse(TEXT("a warp ends it at once"),
				SKKBDriftBoost::Advance(Release, 1.0 / 60.0, SKKBDriftBoostSpecDetail::BoostLeftS, 10.f, true));
		});

		It("reads the warp the way the exhaust drive does", [this]()
		{
			TestTrue(TEXT("a rainbow mix above 0"), SKKBDriftBoost::IsWarpActive(0.01f, false, 0.f, *Tuning));
			TestFalse(TEXT("no mix, not riding"), SKKBDriftBoost::IsWarpActive(0.f, false, 1000.f, *Tuning));
			TestFalse(TEXT("riding below the warp speed"),
				SKKBDriftBoost::IsWarpActive(0.f, true, Tuning->ExhaustWarpMinSpeedMs - 1.f, *Tuning));
			TestTrue(TEXT("riding at the warp speed"),
				SKKBDriftBoost::IsWarpActive(0.f, true, Tuning->ExhaustWarpMinSpeedMs, *Tuning));
		});

		It("lets a new event replace the old release", [this]()
		{
			SKKBDriftBoost::FRelease Release = SKKBDriftBoostSpecDetail::ReleaseAt(1, 20.0);
			Release.Activity = 0.3f;
			Release = SKKBDriftBoost::Begin(3);
			TestEqual(TEXT("the new level"), Release.Level, 3);
			TestEqual(TEXT("the new age"), Release.AgeS, 0.0, 0.0);
			TestEqual(TEXT("the new activity"), Release.Activity, 1.f, 0.f);
			TestFalse(TEXT("the new release shows its first frame again"), Release.bFirstFrameShown);
		});
	});

	Describe("The mesh's position hue", [this]()
	{
		It("fills UV3 with dot(P, (0.10, 0.04, 0.095)) of each vertex relative to the nozzle exit", [this]()
		{
			const FSKKBExhaustFrame Frame = SKKBExhaustShape::Scale(SKKBExhaustShape::LifecycleRoll(0.5), 1.f, 0.f, *Tuning);
			constexpr float UnitsToCm = 40.f;
			FSKKBExhaustMeshData Mesh;
			SKKBExhaustShape::BuildPiece(Frame.Pieces[1], UnitsToCm, Mesh);
			if (!TestEqual(TEXT("one UV3 per vertex"), Mesh.UV3.Num(), Mesh.Positions.Num()))
			{
				return;
			}
			int32 Checked = 0;
			for (int32 Index = 0; Index < Mesh.Positions.Num(); ++Index)
			{
				// ToUe maps P to (z, -x, y) * UnitsToCm, so P = (-Y, Z, X) / UnitsToCm.
				const FVector Ue = Mesh.Positions[Index];
				const double Expected = 0.10 * (-Ue.Y / UnitsToCm) + 0.04 * (Ue.Z / UnitsToCm) + 0.095 * (Ue.X / UnitsToCm);
				if (!FMath::IsNearlyEqual(Mesh.UV3[Index].X, Expected, 1e-5))
				{
					AddError(FString::Printf(TEXT("vertex %d: UV3.x %f, expected %f"), Index, Mesh.UV3[Index].X, Expected));
					break;
				}
				++Checked;
			}
			TestEqual(TEXT("every vertex was checked"), Checked, Mesh.Positions.Num());
			TestTrue(TEXT("the hue term varies along the flame"), FMath::Abs(Mesh.UV3.Last().X - Mesh.UV3[0].X) > 1e-3);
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
			// A delegate-dispatched UFUNCTION is silently dropped without it, as the flight's own specs found.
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
				BeginShip();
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

		It("ticks before the exhaust reads its tint", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			TestEqual(TEXT("the drift boost ticks after the physics"),
				static_cast<int32>(DriftBoost->PrimaryComponentTick.TickGroup), static_cast<int32>(TG_PostPhysics));
			TestTrue(TEXT("the exhaust waits for it"),
				Exhaust->PrimaryComponentTick.GetPrerequisites().ContainsByPredicate([this](const FTickPrerequisite& Entry)
				{
					return Entry.PrerequisiteTickFunction == &DriftBoost->PrimaryComponentTick;
				}));
		});

		It("shows no tint without an event, even with the afterburner on", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			Redraw(0.f, 1.f);
			TestFalse(TEXT("no release"), DriftBoost->HasRelease());
			for (int32 Index = 0; Index < 13; ++Index)
			{
				TestEqual(*FString::Printf(TEXT("piece %d boost weight"), Index),
					Scalar(PieceMid(Index), SKKBExhaustMaterialParams::BoostWeight), 0.f, 0.f);
			}
		});

		It("starts a release at full activity on the event and writes it to the pieces and glows", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(2);
			TestTrue(TEXT("the event starts a release"), DriftBoost->HasRelease());
			DriftBoost->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			TestEqual(TEXT("the first frame has age 0"), DriftBoost->GetRelease()->AgeS, 0.0, 0.0);
			Redraw();

			for (int32 Index = 0; Index < 13; ++Index)
			{
				UMaterialInstanceDynamic* Mid = PieceMid(Index);
				const FString Label = FString::Printf(TEXT("piece %d"), Index);
				TestEqual(Label + TEXT(" weight"), Scalar(Mid, SKKBExhaustMaterialParams::BoostWeight), 1.f, 1e-5f);
				TestEqual(Label + TEXT(" level"), Scalar(Mid, SKKBExhaustMaterialParams::BoostLevel), 2.f, 0.f);
				TestEqual(Label + TEXT(" age"), Scalar(Mid, SKKBExhaustMaterialParams::BoostAge), 0.f, 1e-5f);
				TestEqual(Label + TEXT(" red root"), Scalar(Mid, SKKBExhaustMaterialParams::BoostRedRoot), 0.1f, 1e-6f);
				TestEqual(Label + TEXT(" rainbow start"), Scalar(Mid, SKKBExhaustMaterialParams::BoostRainbowStart), 0.2f, 1e-6f);
				TestTrue(Label + TEXT(" body"), SKKBDriftBoostSpecDetail::ColoursNear(
					Vector(Mid, SKKBExhaustMaterialParams::BoostBody), Tuning->DriftBoostYellowBodyColour));
				TestTrue(Label + TEXT(" edge"), SKKBDriftBoostSpecDetail::ColoursNear(
					Vector(Mid, SKKBExhaustMaterialParams::BoostEdge), Tuning->DriftBoostYellowEdgeColour));
				TestTrue(Label + TEXT(" red"), SKKBDriftBoostSpecDetail::ColoursNear(
					Vector(Mid, SKKBExhaustMaterialParams::BoostRed), Tuning->DriftBoostRedBodyColour));
			}
			TestTrue(TEXT("the nozzle glow carries the body colour"), SKKBDriftBoostSpecDetail::ColoursNear(
				Vector(NozzleMid(), SKKBExhaustMaterialParams::Colour), Tuning->DriftBoostYellowBodyColour));
		});

		It("fades the tint out after the boost ends and drops it", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(2);
			DriftBoost->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			DriftBoost->TickComponent(0.05f, LEVELTICK_All, nullptr);
			Redraw();
			TestEqual(TEXT("half faded"), Scalar(PieceMid(0), SKKBExhaustMaterialParams::BoostWeight), 0.5f, 1e-4f);

			DriftBoost->TickComponent(0.05f, LEVELTICK_All, nullptr);
			Redraw();
			TestFalse(TEXT("the release is gone"), DriftBoost->HasRelease());
			TestEqual(TEXT("no weight"), Scalar(PieceMid(0), SKKBExhaustMaterialParams::BoostWeight), 0.f, 0.f);
		});

		It("replaces the old release with a new event", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(1);
			DriftBoost->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			DriftBoost->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			Ship->OnDriftBoost.Broadcast(3);
			TestEqual(TEXT("the new level"), DriftBoost->GetRelease()->Level, 3);
			TestFalse(TEXT("its first frame is still to come"), DriftBoost->GetRelease()->bFirstFrameShown);
			DriftBoost->TickComponent(1.f / 30.f, LEVELTICK_All, nullptr);
			TestEqual(TEXT("the first frame has age 0"), DriftBoost->GetRelease()->AgeS, 0.0, 0.0);
		});

		It("ignores an event outside levels 1 to 3", [this]()
		{
			if (!DriftBoost)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(0);
			Ship->OnDriftBoost.Broadcast(4);
			TestFalse(TEXT("no release"), DriftBoost->HasRelease());
		});

		It("drops the event while the warp is on", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			Redraw(1.f);
			Ship->OnDriftBoost.Broadcast(2);
			TestFalse(TEXT("no release"), DriftBoost->HasRelease());
		});

		It("clears the release on a relocation", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			Ship->OnDriftBoost.Broadcast(3);
			TestTrue(TEXT("a release before"), DriftBoost->HasRelease());
			Ship->ResetTo(FTransform(FRotator::ZeroRotator, FVector(100000.0, 20000.0, -50000.0)));
			TestFalse(TEXT("no release after"), DriftBoost->HasRelease());
		});

		It("freezes a held release for captures and ignores events meanwhile", [this]()
		{
			if (!Exhaust || !DriftBoost)
			{
				return;
			}
			DriftBoost->SetHold(1, 10.0);
			DriftBoost->TickComponent(0.5f, LEVELTICK_All, nullptr);
			Ship->OnDriftBoost.Broadcast(3);
			Redraw();
			TestEqual(TEXT("the held level"), DriftBoost->GetRelease()->Level, 1);
			TestEqual(TEXT("the held age in frames"), Scalar(PieceMid(0), SKKBExhaustMaterialParams::BoostAge), 10.f, 1e-4f);
			TestEqual(TEXT("the held level reaches the pieces"), Scalar(PieceMid(0), SKKBExhaustMaterialParams::BoostLevel), 1.f, 0.f);
			TestEqual(TEXT("the held weight"), Scalar(PieceMid(0), SKKBExhaustMaterialParams::BoostWeight), 1.f, 1e-5f);

			DriftBoost->ClearHold();
			Redraw();
			TestFalse(TEXT("the hold's release is gone"), DriftBoost->HasRelease());
			TestEqual(TEXT("no weight"), Scalar(PieceMid(0), SKKBExhaustMaterialParams::BoostWeight), 0.f, 0.f);
		});

		It("uploads the position hue to the pieces' UV3", [this]()
		{
			if (!Exhaust)
			{
				return;
			}
			const FProcMeshSection* Section = Exhaust->GetPiece(0) ? Exhaust->GetPiece(0)->GetProcMeshSection(0) : nullptr;
			if (!TestNotNull(TEXT("the central piece's section"), Section))
			{
				return;
			}
			int32 NonZero = 0;
			for (const FProcMeshVertex& Vertex : Section->ProcVertexBuffer)
			{
				NonZero += FMath::Abs(Vertex.UV3.X) > 1e-6 ? 1 : 0;
			}
			TestTrue(TEXT("the uploaded vertices carry the hue term"), NonZero > Section->ProcVertexBuffer.Num() / 2);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

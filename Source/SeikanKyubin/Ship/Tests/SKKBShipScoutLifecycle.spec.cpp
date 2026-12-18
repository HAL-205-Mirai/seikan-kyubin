#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Expressway/SKKBExpresswayRiderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipModelMotionComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipReasons.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/SKKBSpeedFxComponent.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

/**
 * The scout model wired onto the real BP_SKKBShip: the wings reset by the flight's own relocation hooks, the glow
 * lit by ApplyShipTuning, and the tick order that makes the trails sample this frame's wing tips. The world is a bare
 * game world (no game mode, no async physics); the tests drive the visual root by hand and step the motion component
 * directly, and dispatch BeginPlay where the behaviour under test starts there.
 */
BEGIN_DEFINE_SPEC(FSKKBShipScoutLifecycleSpec, "SKKB.Ship.ScoutLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the parts spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** A BP_SKKBShip spawned by BeforeEach; construction has run, BeginPlay has not. */
	ASKKBShipPawn* Ship = nullptr;

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** The game's ship. */
	static UClass* LoadShipClass()
	{
		return LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
	}

	/** A temp tuning with the motion numbers these tests' expectations are worked out from. */
	USKKBShipTuning* MakeMotionTuning()
	{
		USKKBShipTuning* Tuning = TempTunings.Make(TEXT("ScoutLifecycleTuning"));
		if (Tuning)
		{
			Tuning->ModelYawDeg = -90.f;
			Tuning->ModelRadiusM = 2.6f;
			Tuning->WingSwingMaxDeg = 8.f;
			Tuning->WingSwingGainDegPerMs2 = 0.1f;
			Tuning->WingSwingFrequencyHz = 2.f;
			Tuning->WingSwingDampingRatio = 0.4f;
			Tuning->DishYawSpeedDegS = 45.f;
			Tuning->NotifyEdited();
		}
		return Tuning;
	}

	/** The visual root at HeightCm on world Z, upright, as the flight plugin leaves it. */
	void SetRootHeight(const double HeightCm) const
	{
		if (USceneComponent* Root = Ship ? Ship->GetVisualRoot() : nullptr)
		{
			Root->SetWorldLocation(FVector(0.0, 0.0, HeightCm));
		}
	}

	/**
	 * Seeds a swing with a constant 30 m/s^2 up for Steps frames of 1/60 s, measuring and
	 * stepping the motion after each move.
	 */
	void AccelerateUp(const int32 Steps)
	{
		if (!Ship || !Ship->ModelMotion)
		{
			return;
		}
		for (int32 StepIndex = 1; StepIndex <= Steps; ++StepIndex)
		{
			const double TimeS = StepIndex / 60.0;
			SetRootHeight(0.5 * 3000.0 * TimeS * TimeS);
			Ship->ModelMotion->StepMotion(1.f / 60.f);
		}
	}

	/** True when Tick lists Prerequisite among its prerequisites. */
	static bool HasPrerequisite(const FTickFunction& Tick, const FTickFunction& Prerequisite)
	{
		return Tick.GetPrerequisites().ContainsByPredicate([&Prerequisite](const FTickPrerequisite& Entry)
		{
			return Entry.PrerequisiteTickFunction == &Prerequisite;
		});
	}

	/**
	 * Every glow slot's MID on InShip carries Numbers' intensity; says which check failed. In play the exhaust owns
	 * the thruster: after BeginPlay its rest rule overwrites the glow's value, and the slot shows the idle colour.
	 */
	void CheckSlotIntensities(const ASKKBShipPawn& InShip, const USKKBShipTuning& Numbers, const TCHAR* When,
		const bool bAfterBeginPlay = false)
	{
		if (!InShip.Glow)
		{
			return;
		}
		for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
		{
			const FString Name = Slot.SlotName.ToString();
			UMaterialInstanceDynamic* Material = InShip.Glow->GetGlowMaterial(Slot.SlotName);
			if (!TestNotNull(*FString::Printf(TEXT("%s: %s's MID"), When, *Name), Material))
			{
				continue;
			}
			if (bAfterBeginPlay && Slot.SlotName == FName(TEXT("M_Thruster")))
			{
				const float RestIntensity = Material->K2_GetScalarParameterValue(SKKBShipGlow::IntensityParam);
				TestTrue(*FString::Printf(TEXT("%s: %s's exhaust rest intensity is inside the preheat pulse"), When, *Name),
					RestIntensity >= Numbers.ExhaustThrusterPreheatIntensityMin - 1e-4f
					&& RestIntensity <= Numbers.ExhaustThrusterPreheatIntensityMax + 1e-4f);
				const FLinearColor Colour = Material->K2_GetVectorParameterValue(TEXT("Color"));
				TestTrue(*FString::Printf(TEXT("%s: %s's exhaust rest colour"), When, *Name),
					Colour.Equals(Numbers.ExhaustThrusterPreheatColour, 1e-4f));
				continue;
			}
			TestEqual(*FString::Printf(TEXT("%s: %s's intensity"), When, *Name),
				Material->K2_GetScalarParameterValue(SKKBShipGlow::IntensityParam), Numbers.*(Slot.Intensity), 1e-4f);
		}
	}

	/** Seeds a swing, relocates the ship with the flight's own hook, and checks the reset it must leave behind. */
	void CheckRelocationResetsWings(const bool bTeleport)
	{
		if (!Ship || !Ship->ModelMotion)
		{
			return;
		}
		USKKBShipModelMotionComponent* Motion = Ship->ModelMotion;
		USKKBShipTuning* Numbers = MakeMotionTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Numbers))
		{
			return;
		}
		SetShipTuning(Ship, Numbers);
		Ship->ApplyShipTuning();

		AccelerateUp(30);
		TestTrue(*FString::Printf(TEXT("the climb swings the left wing: %.4f"), Motion->GetWingAngleDeg(true)),
			FMath::Abs(Motion->GetWingAngleDeg(true)) > 0.01f);
		TestTrue(*FString::Printf(TEXT("the climb swings the right wing: %.4f"), Motion->GetWingAngleDeg(false)),
			FMath::Abs(Motion->GetWingAngleDeg(false)) > 0.01f);
		const float RadarYawDeg = Motion->GetDishYawDeg();
		TestTrue(*FString::Printf(TEXT("the radar turned before the relocation: %.3f"), RadarYawDeg),
			FMath::Abs(RadarYawDeg) > 0.01f);

		const FTransform Where(FRotator(0.0, 45.0, 0.0), FVector(100000.0, 20000.0, -50000.0));
		if (bTeleport)
		{
			Ship->TeleportTo(Where);
		}
		else
		{
			Ship->ResetTo(Where);
		}

		TestEqual(TEXT("the left wing is level at once"), Motion->GetWingAngleDeg(true), 0.f, 0.f);
		TestEqual(TEXT("the right wing is level at once"), Motion->GetWingAngleDeg(false), 0.f, 0.f);
		const USceneComponent* LeftWing = Ship->GetPartComponent(ESKKBShipPart::WingLeft);
		const USceneComponent* RightWing = Ship->GetPartComponent(ESKKBShipPart::WingRight);
		TestTrue(TEXT("the written left rotation is level at once"),
			LeftWing && LeftWing->GetRelativeRotation().IsNearlyZero(1e-4f));
		TestTrue(TEXT("the written right rotation is level at once"),
			RightWing && RightWing->GetRelativeRotation().IsNearlyZero(1e-4f));
		TestEqual(TEXT("the radar keeps its yaw"), Motion->GetDishYawDeg(), RadarYawDeg, 1e-6f);

		// The jump is in the history the reset dropped: without it the next steps would read it as a huge acceleration.
		for (int32 StepIndex = 0; StepIndex < 2; ++StepIndex)
		{
			Motion->StepMotion(1.f / 60.f);
			TestEqual(*FString::Printf(TEXT("step %d: the left wing stays level"), StepIndex),
				Motion->GetWingAngleDeg(true), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: the right wing stays level"), StepIndex),
				Motion->GetWingAngleDeg(false), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the left"), StepIndex),
				Motion->GetWingAccelUpMs2(true), 0.f, 0.f);
			TestEqual(*FString::Printf(TEXT("step %d: nothing is measured on the right"), StepIndex),
				Motion->GetWingAccelUpMs2(false), 0.f, 0.f);
		}
	}

	/**
	 * Seeds the expressway ride: a hit latched onto a held strafe carry starts the recovery and writes the hit's speed
	 * override, then a held pull carry leaves the ride's carry reason set on the ship. The rider has no expressway in
	 * this bare world, so StepRide is driven with hand-made samples; its own observables and the ship's speed override
	 * and carry orders are what a relocation must clear.
	 */
	void SeedRide(USKKBExpresswayRiderComponent& Rider)
	{
		Rider.NotifyHit();
		FSKKBExpresswaySample HitSample;
		HitSample.VelocityCmS = FVector(9000.0, 0.0, 0.0); // 90 m/s own speed, past the 40 m/s limit
		HitSample.Nose = FVector::ForwardVector;
		HitSample.StrafeCarryMs = FVector(1200.0, 0.0, 0.0);
		HitSample.TotalCarryMs = HitSample.StrafeCarryMs;
		HitSample.LimitMs = 40.0;
		HitSample.TimeS = 1.0;
		Rider.StepRide(HitSample);

		FSKKBExpresswaySample CarrySample;
		CarrySample.VelocityCmS = FVector(9000.0, 0.0, 0.0);
		CarrySample.Nose = FVector::ForwardVector;
		CarrySample.PullCarryMs = FVector(600.0, 0.0, 0.0);
		CarrySample.TotalCarryMs = CarrySample.PullCarryMs;
		CarrySample.LimitMs = 40.0;
		CarrySample.TimeS = 1.0;
		Rider.StepRide(CarrySample);
	}

	/**
	 * Seeds the ride and a swing, relocates the ship with the flight's own hook (TeleportTo or ResetTo), and checks the
	 * relocation reset both before any further step: the ride is free with no lever left on the ship, and the wings are
	 * level at once.
	 */
	void CheckRelocationResetsRideAndWings(const bool bTeleport)
	{
		if (!Ship || !Ship->ModelMotion || !Ship->ExpresswayRider)
		{
			return;
		}
		USKKBShipModelMotionComponent* Motion = Ship->ModelMotion;
		USKKBExpresswayRiderComponent* Rider = Ship->ExpresswayRider;
		USKKBShipTuning* Numbers = MakeMotionTuning();
		if (!TestNotNull(TEXT("the temp tuning"), Numbers))
		{
			return;
		}
		SetShipTuning(Ship, Numbers);
		Ship->ApplyShipTuning();

		SeedRide(*Rider);
		TestTrue(TEXT("the seeded hit is recovering"), Rider->IsRecoveringFromHit());
		float OverrideSpeedMs = 0.f;
		float OverrideRateMs2 = 0.f;
		TestTrue(TEXT("the seeded ride set the hit's speed override"),
			Ship->GetSpeedOverride(OverrideSpeedMs, OverrideRateMs2));
		TestEqual(TEXT("the override runs down to the limit"), OverrideSpeedMs, 40.f, 1e-4f);
		FVector CarryTargetMs = FVector::ZeroVector;
		float CarryRateMs2 = 0.f;
		TestTrue(TEXT("the seeded ride set the pull carry"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, CarryTargetMs, CarryRateMs2));

		AccelerateUp(30);
		TestTrue(*FString::Printf(TEXT("the climb swings the left wing: %.4f"), Motion->GetWingAngleDeg(true)),
			FMath::Abs(Motion->GetWingAngleDeg(true)) > 0.01f);
		TestTrue(*FString::Printf(TEXT("the climb swings the right wing: %.4f"), Motion->GetWingAngleDeg(false)),
			FMath::Abs(Motion->GetWingAngleDeg(false)) > 0.01f);
		const float RadarYawDeg = Motion->GetDishYawDeg();
		TestTrue(*FString::Printf(TEXT("the radar turned before the relocation: %.3f"), RadarYawDeg),
			FMath::Abs(RadarYawDeg) > 0.01f);

		const FTransform Where(FRotator(0.0, 45.0, 0.0), FVector(100000.0, 20000.0, -50000.0));
		if (bTeleport)
		{
			Ship->TeleportTo(Where);
		}
		else
		{
			Ship->ResetTo(Where);
		}

		// The relocation hook ran; nothing below steps the ship or the motion first. Free and None hold even without
		// the reset in a bare world; the recovery, the speed override and the carries are this check's real teeth.
		TestFalse(TEXT("the ride no longer recovers from the hit"), Rider->IsRecoveringFromHit());
		TestEqual(TEXT("the ride is free"), Rider->GetRide(), ESKKBExpresswayRide::Free);
		TestEqual(TEXT("the flow is none"), Rider->GetFlow(), ESKKBExpresswayFlow::None);
		TestFalse(TEXT("the hit's speed override is cleared"), Ship->GetSpeedOverride(OverrideSpeedMs, OverrideRateMs2));
		TestFalse(TEXT("the pull carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayPull, CarryTargetMs, CarryRateMs2));
		TestFalse(TEXT("the flow carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayFlow, CarryTargetMs, CarryRateMs2));
		TestFalse(TEXT("the strafe carry is cleared"),
			Ship->GetCarryTarget(SKKBShipReasons::ExpresswayStrafe, CarryTargetMs, CarryRateMs2));
		TestEqual(TEXT("the left wing is level at once"), Motion->GetWingAngleDeg(true), 0.f, 0.f);
		TestEqual(TEXT("the right wing is level at once"), Motion->GetWingAngleDeg(false), 0.f, 0.f);
		TestEqual(TEXT("the radar keeps its yaw"), Motion->GetDishYawDeg(), RadarYawDeg, 1e-6f);
	}

END_DEFINE_SPEC(FSKKBShipScoutLifecycleSpec)

void FSKKBShipScoutLifecycleSpec::Define()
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
		UClass* ShipClass = LoadShipClass();
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull, then see Source/SeikanKyubin/Ship/README.md)"), ShipClass))
		{
			return;
		}
		Ship = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("a BP_SKKBShip instance"), Ship))
		{
			return;
		}
		TestNotNull(TEXT("the ship's model motion"), Ship->ModelMotion.Get());
		TestNotNull(TEXT("the ship's glow"), Ship->Glow.Get());
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
	});

	It("zeroes the wings on a flight teleport", [this]()
	{
		CheckRelocationResetsWings(/*bTeleport*/ true);
	});

	It("zeroes the wings on ResetTo", [this]()
	{
		CheckRelocationResetsWings(/*bTeleport*/ false);
	});

	It("resets the ride and the wings together on a teleport and a reset", [this]()
	{
		CheckRelocationResetsRideAndWings(/*bTeleport*/ true);
		CheckRelocationResetsRideAndWings(/*bTeleport*/ false);
	});

	It("starts a fresh ship level with the radar at phase 0", [this]()
	{
		UClass* ShipClass = LoadShipClass();
		ASKKBShipPawn* Fresh = World && ShipClass
			? World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform(FRotator(0.0, 90.0, 0.0), FVector(5000.0, 0.0, 0.0)))
			: nullptr;
		if (!TestNotNull(TEXT("a second BP_SKKBShip"), Fresh))
		{
			return;
		}
		USKKBShipModelMotionComponent* Motion = Fresh->ModelMotion;
		if (!TestNotNull(TEXT("the second ship's model motion"), Motion))
		{
			return;
		}

		Fresh->DispatchBeginPlay();

		TestEqual(TEXT("the left wing starts level"), Motion->GetWingAngleDeg(true), 0.f, 0.f);
		TestEqual(TEXT("the right wing starts level"), Motion->GetWingAngleDeg(false), 0.f, 0.f);
		TestEqual(TEXT("the radar starts at phase 0"), Motion->GetDishYawDeg(), 0.f, 0.f);
	});

	It("ticks motion after the ship and before the speed effects", [this]()
	{
		if (!Ship || !Ship->ModelMotion || !Ship->SpeedFx)
		{
			return;
		}
		Ship->DispatchBeginPlay();
		USKKBShipModelMotionComponent* Motion = Ship->ModelMotion;
		USKKBSpeedFxComponent* SpeedFx = Ship->SpeedFx;

		TestTrue(TEXT("the motion ticks after the ship"),
			HasPrerequisite(Motion->PrimaryComponentTick, Ship->PrimaryActorTick));
		TestTrue(TEXT("the speed effects tick after the motion"),
			HasPrerequisite(SpeedFx->PrimaryComponentTick, Motion->PrimaryComponentTick));
		TestFalse(TEXT("the ship does not wait for the motion"),
			HasPrerequisite(Ship->PrimaryActorTick, Motion->PrimaryComponentTick));
		TestFalse(TEXT("the ship does not wait for the speed effects"),
			HasPrerequisite(Ship->PrimaryActorTick, SpeedFx->PrimaryComponentTick));
		TestEqual(TEXT("the motion ticks in the post-physics group"),
			static_cast<int32>(Motion->PrimaryComponentTick.TickGroup), static_cast<int32>(TG_PostPhysics));
	});

	It("lights the glow from construction and edits", [this]()
	{
		if (!Ship || !Ship->Glow)
		{
			return;
		}
		// Construction ran in this game world and ApplyShipTuning lit the slots; BeginPlay has not been dispatched.
		TestFalse(TEXT("play has not begun yet"), Ship->HasActorBegunPlay());
		const USKKBShipTuning* FlownNumbers = Ship->GetShipNumbers();
		if (!TestNotNull(TEXT("the numbers the ship flies"), FlownNumbers))
		{
			return;
		}
		CheckSlotIntensities(*Ship, *FlownNumbers, TEXT("construction"));

		// The designers' asset is read-only here: a temp asset takes over and is edited.
		USKKBShipTuning* Edited = TempTunings.Make(TEXT("ScoutLifecycleGlow"));
		if (!TestNotNull(TEXT("the temp tuning"), Edited))
		{
			return;
		}
		Edited->GlowThrusterIntensity = 1.5f;
		Edited->GlowNoseLensIntensity = 2.5f;
		Edited->GlowCanopyIntensity = 3.5f;
		Edited->GlowFeedBallIntensity = 4.5f;
		Edited->NotifyEdited();
		SetShipTuning(Ship, Edited);
		TestTrue(TEXT("the tuning swap applies"), Ship->RefreshTuningIfChanged());
		CheckSlotIntensities(*Ship, *Edited, TEXT("the swapped tuning"));

		Edited->GlowCanopyIntensity = 6.f;
		Edited->NotifyEdited();
		TestTrue(TEXT("the edit applies"), Ship->RefreshTuningIfChanged());
		CheckSlotIntensities(*Ship, *Edited, TEXT("the edited intensity"));
	});

	It("leaves the class default without glow", [this]()
	{
		UClass* ShipClass = LoadShipClass();
		const ASKKBShipPawn* NativeDefaults = GetDefault<ASKKBShipPawn>();
		const ASKKBShipPawn* BlueprintDefaults = ShipClass ? GetDefault<ASKKBShipPawn>(ShipClass) : nullptr;

		const TPair<const TCHAR*, const ASKKBShipPawn*> Defaults[] =
		{
			{ TEXT("ASKKBShipPawn's class default"), NativeDefaults },
			{ TEXT("BP_SKKBShip's class default"), BlueprintDefaults },
		};
		for (const TPair<const TCHAR*, const ASKKBShipPawn*>& Entry : Defaults)
		{
			if (!TestNotNull(Entry.Key, Entry.Value))
			{
				continue;
			}
			USKKBShipGlowComponent* DefaultGlow = Entry.Value->Glow;
			if (!TestNotNull(*FString::Printf(TEXT("%s: its glow subobject"), Entry.Key), DefaultGlow))
			{
				continue;
			}
			UPackage* Package = DefaultGlow->GetPackage();
			const bool bDirtyBefore = Package && Package->IsDirty();
			DefaultGlow->ApplyGlow();
			TestTrue(*FString::Printf(TEXT("%s: its package is no dirtier"), Entry.Key),
				Package && Package->IsDirty() == bDirtyBefore);
			for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
			{
				TestNull(*FString::Printf(TEXT("%s: no %s MID"), Entry.Key, *Slot.SlotName.ToString()),
					DefaultGlow->GetGlowMaterial(Slot.SlotName));
			}
			for (const ESKKBShipPart Part : { ESKKBShipPart::Hull, ESKKBShipPart::Dish })
			{
				const UStaticMeshComponent* Component = Entry.Value->GetPartComponent(Part);
				if (TestNotNull(*FString::Printf(TEXT("%s: part %d's component"), Entry.Key, static_cast<int32>(Part)),
					Component))
				{
					TestEqual(*FString::Printf(TEXT("%s: part %d keeps no override"), Entry.Key, static_cast<int32>(Part)),
						Component->GetNumOverrideMaterials(), 0);
				}
			}
		}
	});

	It("lights the glow of a placed ship at BeginPlay", [this]()
	{
		// A ship placed in a map runs construction in the map's editor world, where ApplyShipTuning's glow does
		// nothing; when the map plays, BeginPlay must light the slots. The bare world stands in for the map: the ship
		// is spawned while it is an Editor world, then the world becomes a Game world (PIE) and the ship begins play.
		// It keeps its own tuning asset, so this is BeginPlay's own path, not a tuning swap's.
		UClass* ShipClass = LoadShipClass();
		UWorld* MapWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("the map's editor world"), MapWorld)
			|| !TestNotNull(TEXT("BP_SKKBShip"), ShipClass))
		{
			if (MapWorld)
			{
				MapWorld->DestroyWorld(false);
			}
			return;
		}
		ASKKBShipPawn* Placed = MapWorld->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("the placed ship"), Placed)
			|| !TestNotNull(TEXT("the placed ship's glow"), Placed->Glow.Get()))
		{
			MapWorld->DestroyWorld(false);
			return;
		}

		for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
		{
			TestNull(*FString::Printf(TEXT("placement lights no %s MID"), *Slot.SlotName.ToString()),
				Placed->Glow->GetGlowMaterial(Slot.SlotName));
		}
		for (const ESKKBShipPart Part : { ESKKBShipPart::Hull, ESKKBShipPart::Dish })
		{
			const UStaticMeshComponent* Component = Placed->GetPartComponent(Part);
			if (TestNotNull(*FString::Printf(TEXT("part %d's component"), static_cast<int32>(Part)), Component))
			{
				TestEqual(*FString::Printf(TEXT("part %d is placed without an override"), static_cast<int32>(Part)),
					Component->GetNumOverrideMaterials(), 0);
			}
		}

		// The ship's own asset, not a swap: swapping the tuning here would force RefreshTuningIfChanged's "changed"
		// branch, which is the live-edit path, not BeginPlay's. This test fails if BeginPlay does not light the glow
		// (or does not apply the numbers) on a ship that was constructed outside a game world.
		const USKKBShipTuning* Numbers = Placed->GetShipNumbers();
		if (!TestNotNull(TEXT("the placed ship's tuning"), Numbers))
		{
			MapWorld->DestroyWorld(false);
			return;
		}
		MapWorld->WorldType = EWorldType::Game;
		Placed->DispatchBeginPlay();
		CheckSlotIntensities(*Placed, *Numbers, TEXT("BeginPlay"), /*bAfterBeginPlay*/ true);

		MapWorld->DestroyWorld(false);
	});

	It("applies a live glow edit on a game-world ship", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->DispatchBeginPlay();

		// The 2.5 / 3.5 / 1.5 / 4.5 values the placed-ship test used to force BeginPlay's changed branch: an edit of
		// a game-world ship's tuning must reach its glow through NotifyEdited + RefreshTuningIfChanged.
		USKKBShipTuning* Edited = TempTunings.Make(TEXT("ScoutLifecycleLiveEdit"));
		if (!TestNotNull(TEXT("the temp tuning"), Edited))
		{
			return;
		}
		Edited->GlowThrusterIntensity = 2.5f;
		Edited->GlowNoseLensIntensity = 3.5f;
		Edited->GlowCanopyIntensity = 1.5f;
		Edited->GlowFeedBallIntensity = 4.5f;
		Edited->NotifyEdited();
		SetShipTuning(Ship, Edited);
		TestTrue(TEXT("the live edit applies"), Ship->RefreshTuningIfChanged());
		CheckSlotIntensities(*Ship, *Edited, TEXT("the live edit"), /*bAfterBeginPlay*/ true);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

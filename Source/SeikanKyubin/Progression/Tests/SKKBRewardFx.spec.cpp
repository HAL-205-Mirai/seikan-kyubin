#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Cargo/CargoReceiverComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderDirectorComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Progression/SKKBRewardFx.h"
#include "Progression/SKKBRewardFxComponent.h"
#include "Progression/SKKBRewardFxSettings.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/Package.h"

namespace RewardFxSpec
{
	constexpr float Frame = 1.f / 60.f;
	constexpr float WideAspect = 16.f / 9.f;

	constexpr auto AnyReward = [](const FPlanetReward&) { return true; };

	auto RewardIs(const FPlanetReward& Wanted)
	{
		return [Wanted](const FPlanetReward& Reward) { return Reward == Wanted; };
	}
}

BEGIN_DEFINE_SPEC(FSKKBRewardFxSpec, "SKKB.Progression.RewardFx",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	UWorld* World = nullptr;
	AStellarSystemActor* System = nullptr;
	USKKBRewardFxComponent* Fx = nullptr;
	USKKBProgressionComponent* Progression = nullptr;
	FSKKBRewardBurstSettings Burst;
	FSKKBRewardOrbSettings Orb;
	FSKKBRewardShipSettings Ship;

	/** Planet 0 holds an upgrade; planet 1 is an Unlock planet with no locked cargo to give, so it holds an upgrade too. */
	void SpawnRewardRound()
	{
		UStellarSystemDefinition* Definition = NewObject<UStellarSystemDefinition>(GetTransientPackage());
		Definition->Stars.AddDefaulted_GetRef().StarClass = AStar::StaticClass();
		Definition->Orbits.AddDefaulted();
		UPlanetAttributeDefinition* Attributes = NewObject<UPlanetAttributeDefinition>(GetTransientPackage());
		Attributes->System = Definition;
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Definition->Planets.AddDefaulted_GetRef().PlanetClass = APlanet::StaticClass();
		}
		Definition->AssignMissingIds();
		for (int32 Index = 0; Index < 2; ++Index)
		{
			FPlanetAttributes& Row = Attributes->Planets.AddDefaulted_GetRef();
			Row.PlanetId = Definition->Planets[Index].PlanetId;
			Row.Colour = EPlanetColour::Red;
			Row.SatisfactionTarget = 1;
			Row.RewardType = Index == 0 ? EPlanetRewardType::Upgrade : EPlanetRewardType::Unlock;
		}
		System = World->SpawnActorDeferred<AStellarSystemActor>(AStellarSystemActor::StaticClass(), FTransform::Identity);
		System->Definition = Definition;
		System->PlanetAttributes = Attributes;
		System->FinishSpawning(FTransform::Identity);
		System->RebuildBodies();

		AActor* Holder = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
		UOrderDirectorConfig* Config = NewObject<UOrderDirectorConfig>(GetTransientPackage());
		UCargoTypeDefinition* OpenCargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		OpenCargo->bUnlockedAtStart = true;
		URandomPlanetPairStrategy* Strategy = NewObject<URandomPlanetPairStrategy>(GetTransientPackage());
		Strategy->CargoType = OpenCargo;
		Config->Systems.AddDefaulted_GetRef().Strategies.AddDefaulted_GetRef().Strategy = Strategy;
		DeliveryTest::AddComponent<UOrderDirectorComponent>(*Holder)->SetConfig(Config);
		Progression = DeliveryTest::AddComponent<USKKBProgressionComponent>(*Holder);
		Progression->SetUpgrades(NewObject<UShipUpgradeDefinition>(GetTransientPackage()));
		static_cast<UActorComponent*>(Progression)->BeginPlay();
		Fx = DeliveryTest::AddComponent<USKKBRewardFxComponent>(*Holder);
		Fx->SetSettings(NewObject<USKKBRewardFxSettings>(GetTransientPackage()));
		static_cast<UActorComponent*>(Fx)->BeginPlay();
	}

	APlanet* Planet(int32 Index) const
	{
		return System->FindPlanet(System->PlanetAttributes->Planets[Index].PlanetId);
	}

	void HitAndSatisfy(int32 Index) const
	{
		Planet(Index)->PlayImpulse(FVector::ForwardVector);
		Planet(Index)->GetCargoReceiver()->Receive(FVector::ForwardVector);
	}

	void ClaimEveryUpgrade() const
	{
		for (int32 Index = 0; Index < ShipUpgrade::Count; ++Index)
		{
			while (Progression->RaiseLevel(static_cast<EShipUpgrade>(Index))) {}
		}
	}

	ASKKBShipPawn* SpawnPlayerShipBesidePlanet()
	{
		const FVector BesidePlanet = Planet(0)->GetActorLocation() + FVector(Planet(0)->GetBodyRadiusCm() + 2000.f, 0.f, 0.f);
		ASKKBShipPawn* PlayerShip = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform(BesidePlanet));
		APlayerController* Controller = World->SpawnActor<APlayerController>(APlayerController::StaticClass(), FTransform::Identity);
		// Without initialised actors the controller never joins the world's player list on its own.
		World->AddController(Controller);
		Controller->Possess(PlayerShip);
		TestTrue(TEXT("the player's ship"), ASKKBShipPawn::GetPlayerShip(World) == PlayerShip);
		return PlayerShip;
	}

	bool PlayUntilTheOrbArrives()
	{
		HitAndSatisfy(0);
		for (int32 Step = 0; Step < 600 && Fx->GetRunCount() > 0 && !Fx->GetRuns()[0].ArrivalS; ++Step)
		{
			Fx->Advance(RewardFxSpec::Frame);
		}
		return TestTrue(TEXT("the orb arrived"), Fx->GetRunCount() == 1 && Fx->GetRuns()[0].ArrivalS.IsSet());
	}
END_DEFINE_SPEC(FSKKBRewardFxSpec)

void FSKKBRewardFxSpec::Define()
{
	using namespace RewardFxSpec;

	Describe("the burst sphere", [this]()
	{
		It("is the whole planet when the camera is far", [this]()
		{
			const SKKBRewardFx::FBurstSphere Sphere = SKKBRewardFx::MakeBurstSphere(FVector::ZeroVector, 1000.f,
				FVector(0.0, 2000.0, 0.0), FVector(-100000.0, 0.0, 0.0), SKKBRewardFx::VerticalFovRad(90.f, WideAspect), Burst);
			TestEqual(TEXT("radius"), Sphere.RadiusCm, 1000.f);
			TestEqual(TEXT("centre"), Sphere.Centre, FVector::ZeroVector);
			TestEqual(TEXT("light"), Sphere.LightScale, 1.f);
		});

		It("shrinks to its screen share and touches the planet on the ship side when the camera is close", [this]()
		{
			const SKKBRewardFx::FBurstSphere Sphere = SKKBRewardFx::MakeBurstSphere(FVector::ZeroVector, 1000.f,
				FVector(0.0, 2000.0, 0.0), FVector(-2500.0, 0.0, 0.0), SKKBRewardFx::VerticalFovRad(90.f, WideAspect), Burst);
			// k = 2 * 0.15 * 0.5625 over a surface distance of 1500 cm.
			const float Expected = 0.16875f * 1500.f / (1.f - 0.16875f);
			TestEqual(TEXT("radius"), Sphere.RadiusCm, Expected, 0.5f);
			TestEqual(TEXT("touches the surface"), static_cast<float>(Sphere.Centre.Size()) + Sphere.RadiusCm, 1000.f, 0.5f);
			TestTrue(TEXT("on the ship side"), Sphere.Centre.Y > 0.0);
			TestEqual(TEXT("light follows the radius"), Sphere.LightScale, Expected / 1000.f, 0.001f);
		});

		It("keeps its light at the floor", [this]()
		{
			const SKKBRewardFx::FBurstSphere Sphere = SKKBRewardFx::MakeBurstSphere(FVector::ZeroVector, 1000.f,
				FVector(0.0, 2000.0, 0.0), FVector(-1050.0, 0.0, 0.0), SKKBRewardFx::VerticalFovRad(90.f, WideAspect), Burst);
			TestEqual(TEXT("light"), Sphere.LightScale, Burst.MinLightScale);
		});
	});

	Describe("the view test", [this]()
	{
		It("derives the vertical field of view from the horizontal one", [this]()
		{
			TestEqual(TEXT("vertical"), SKKBRewardFx::VerticalFovRad(90.f, WideAspect), 2.f * FMath::Atan(0.5625f), 0.0001f);
		});

		It("sees a sphere in front and not one behind", [this]()
		{
			TestTrue(TEXT("in front"), SKKBRewardFx::IsSphereInView(FVector(5000.0, 0.0, 0.0), 100.f, FVector::ZeroVector, FRotator::ZeroRotator, 90.f, WideAspect));
			TestFalse(TEXT("behind"), SKKBRewardFx::IsSphereInView(FVector(-5000.0, 0.0, 0.0), 100.f, FVector::ZeroVector, FRotator::ZeroRotator, 90.f, WideAspect));
			TestTrue(TEXT("behind, view turned round"), SKKBRewardFx::IsSphereInView(FVector(-5000.0, 0.0, 0.0), 100.f, FVector::ZeroVector, FRotator(0.f, 180.f, 0.f), 90.f, WideAspect));
		});

		It("sees a sphere that only overlaps the frame's edge", [this]()
		{
			TestTrue(TEXT("over the side edge"), SKKBRewardFx::IsSphereInView(FVector(1000.0, 1100.0, 0.0), 100.f, FVector::ZeroVector, FRotator::ZeroRotator, 90.f, WideAspect));
			TestFalse(TEXT("past the side edge"), SKKBRewardFx::IsSphereInView(FVector(1000.0, 3000.0, 0.0), 100.f, FVector::ZeroVector, FRotator::ZeroRotator, 90.f, WideAspect));
			TestFalse(TEXT("past the top edge"), SKKBRewardFx::IsSphereInView(FVector(1000.0, 0.0, 700.0), 50.f, FVector::ZeroVector, FRotator::ZeroRotator, 90.f, WideAspect));
		});

		It("misses a planet beside the ship once the camera has flown on until the launch", [this]()
		{
			// 60 m/s for the launch delay: the camera passes a planet that is still at the frame's edge now.
			const FVector Planet(2000.0, 2500.0, 0.0);
			const FVector CameraTravel = FVector(6000.0, 0.0, 0.0) * Orb.LaunchDelayS;
			TestTrue(TEXT("now"), SKKBRewardFx::IsSphereInView(Planet, 600.f, FVector::ZeroVector, FRotator::ZeroRotator, 90.f, WideAspect));
			TestFalse(TEXT("at the launch"), SKKBRewardFx::IsSphereInView(Planet, 600.f, CameraTravel, FRotator::ZeroRotator, 90.f, WideAspect));
		});
	});

	Describe("the orb", [this]()
	{
		It("leaves the planet's ship side and keeps its flight time within the limits", [this]()
		{
			const SKKBRewardFx::FOrbPath Near = SKKBRewardFx::MakeOrbPath(FVector::ZeroVector, 1000.f, FVector(3000.0, 0.0, 0.0), Orb);
			TestEqual(TEXT("start"), Near.Start, FVector(1050.0, 0.0, 0.0));
			TestEqual(TEXT("short flight"), Near.FlightS, Orb.MinFlightS);
			const SKKBRewardFx::FOrbPath Far = SKKBRewardFx::MakeOrbPath(FVector::ZeroVector, 1000.f, FVector(100000.0, 0.0, 0.0), Orb);
			TestEqual(TEXT("long flight"), Far.FlightS, Orb.MaxFlightS);
			const SKKBRewardFx::FOrbPath Middle = SKKBRewardFx::MakeOrbPath(FVector::ZeroVector, 1000.f, FVector(10000.0, 0.0, 0.0), Orb);
			TestEqual(TEXT("by distance"), Middle.FlightS, 8950.f / Orb.SpeedCmS, 0.001f);
		});

		It("starts at the planet, rises, and ends on the ship where the ship now is", [this]()
		{
			const SKKBRewardFx::FOrbPath Path = SKKBRewardFx::MakeOrbPath(FVector::ZeroVector, 1000.f, FVector(10000.0, 0.0, 0.0), Orb);
			const FVector MovedShip(12000.0, 500.0, 0.0);
			TestEqual(TEXT("start"), SKKBRewardFx::OrbLocation(Path, 0.f, MovedShip, FVector::ForwardVector, Orb), Path.Start);
			TestEqual(TEXT("end"), SKKBRewardFx::OrbLocation(Path, 1.f, MovedShip, FVector::ForwardVector, Orb), MovedShip, 0.01);
			TestTrue(TEXT("rises on the way"), SKKBRewardFx::OrbLocation(Path, 0.5f, MovedShip, FVector::ForwardVector, Orb).Z > 100.0);
		});

		It("keeps a far planet's arc within MaxArcCm and a near planet's arc as it was", [this]()
		{
			const FVector Planet(20000.0, 0.0, 0.0);
			const SKKBRewardFx::FOrbPath Far = SKKBRewardFx::MakeOrbPath(Planet, 1000.f, FVector::ZeroVector, Orb);
			const FVector Launch = Far.LaunchControl - Far.Start;
			TestTrue(TEXT("launch lift capped"), Launch.Z <= Orb.MaxArcCm + 0.01);
			TestTrue(TEXT("launch length capped"), FMath::Abs(Launch.X) <= Orb.MaxArcCm + 0.01);
			double HighestCm = 0.0;
			for (int32 Step = 0; Step <= 20; ++Step)
			{
				HighestCm = FMath::Max(HighestCm, SKKBRewardFx::OrbLocation(Far, Step / 20.f, FVector::ZeroVector, FVector::ForwardVector, Orb).Z);
			}
			TestTrue(TEXT("never above the cap"), HighestCm <= Orb.MaxArcCm);

			const SKKBRewardFx::FOrbPath Near = SKKBRewardFx::MakeOrbPath(FVector(4000.0, 0.0, 0.0), 1000.f, FVector::ZeroVector, Orb);
			const FVector Expected = Near.Start - FVector::ForwardVector * Near.DistanceCm * Orb.LaunchLength
				+ FVector::UpVector * Near.DistanceCm * Orb.LaunchLift;
			TestEqual(TEXT("near launch control"), Near.LaunchControl, Expected, 0.01);
		});

		It("keeps its width between the pixel limits", [this]()
		{
			// 90 degrees on a 720 px high view: one pixel is DistanceCm / 360 cm.
			const float Fov = HALF_PI;
			TestEqual(TEXT("close: max"), SKKBRewardFx::WidthWithinPixels(160.f, 10.f, 30.f, 360.f, Fov, 720.f), 30.f, 0.01f);
			TestEqual(TEXT("middle: as is"), SKKBRewardFx::WidthWithinPixels(160.f, 10.f, 30.f, 3600.f, Fov, 720.f), 160.f, 0.01f);
			TestEqual(TEXT("far: min"), SKKBRewardFx::WidthWithinPixels(160.f, 10.f, 30.f, 36000.f, Fov, 720.f), 1000.f, 0.01f);
		});

		It("shrinks only over the end of the flight", [this]()
		{
			TestEqual(TEXT("middle"), SKKBRewardFx::OrbShrink(0.5f, Orb), 1.f);
			TestEqual(TEXT("shrink start"), SKKBRewardFx::OrbShrink(Orb.ShrinkFrom, Orb), 1.f);
			TestEqual(TEXT("halfway"), SKKBRewardFx::OrbShrink((Orb.ShrinkFrom + 1.f) * 0.5f, Orb), (1.f + Orb.ShrinkTo) * 0.5f, 0.001f);
			TestEqual(TEXT("arrival"), SKKBRewardFx::OrbShrink(1.f, Orb), Orb.ShrinkTo);
		});
	});

	Describe("the hull glow", [this]()
	{
		It("stays dark before the orb arrives unless the planet is off screen", [this]()
		{
			const SKKBRewardFx::FHullGlow Dark = SKKBRewardFx::HullGlowAt(3.f * Frame, {}, false, Ship);
			TestEqual(TEXT("rim"), Dark.Rim, 0.f);
			TestEqual(TEXT("flash"), Dark.Flash, 0.f);
			const SKKBRewardFx::FHullGlow Cue = SKKBRewardFx::HullGlowAt(Frame, {}, true, Ship);
			TestEqual(TEXT("cue rim"), Cue.Rim, Ship.CueRim, 0.001f);
			TestEqual(TEXT("cue flash"), Cue.Flash, Ship.CueFlash, 0.001f);
			TestEqual(TEXT("cue over"), SKKBRewardFx::HullGlowAt(11.f * Frame, {}, true, Ship).Rim, 0.f);
		});

		It("flashes on the hit, charges while the motes land and flashes again on the pop", [this]()
		{
			constexpr float ArrivalS = 0.3f;
			const SKKBRewardFx::FHullGlow Hit = SKKBRewardFx::HullGlowAt(ArrivalS + Frame, ArrivalS, false, Ship);
			TestEqual(TEXT("hit flash"), Hit.Flash, Ship.HitFlash, 0.001f);
			const SKKBRewardFx::FHullGlow Charge = SKKBRewardFx::HullGlowAt(ArrivalS + 20.f * Frame, ArrivalS, false, Ship);
			TestTrue(TEXT("charging"), Charge.Rim > 0.f);
			TestTrue(TEXT("charge capped"), Charge.Rim <= Ship.MaxCharge);
			const SKKBRewardFx::FHullGlow Pop = SKKBRewardFx::HullGlowAt(ArrivalS + Ship.PopDelayS + Frame, ArrivalS, false, Ship);
			TestEqual(TEXT("pop flash"), Pop.Flash, Ship.PopFlash, 0.001f);
			TestTrue(TEXT("pop rim"), Pop.Rim >= Ship.PopRim);
			const SKKBRewardFx::FHullGlow After = SKKBRewardFx::HullGlowAt(SKKBRewardFx::ShipEndS(ArrivalS, Ship), ArrivalS, false, Ship);
			TestEqual(TEXT("dark at the end"), After.Rim + After.Flash, 0.f, 0.001f);
		});

		It("keeps the rim at the floor from the arrival to the end of the pop flash", [this]()
		{
			constexpr float ArrivalS = 0.3f;
			const float EndS = ArrivalS + Ship.PopDelayS + Ship.PopFlashDurationS;
			for (float TimeS = ArrivalS; TimeS < EndS - 0.001f; TimeS += Frame)
			{
				TestTrue(FString::Printf(TEXT("rim at %.3f s"), TimeS),
					SKKBRewardFx::HullGlowAt(TimeS, ArrivalS, false, Ship).Rim >= Ship.CollectionRimFloor);
			}
			TestEqual(TEXT("dark before the arrival"), SKKBRewardFx::HullGlowAt(ArrivalS - Frame, ArrivalS, false, Ship).Rim, 0.f);
		});

		It("flashes in the original flash gold unless a source names a colour", [this]()
		{
			const SKKBRewardFx::FHullGlow Plain;
			TestTrue(TEXT("the default is the flash gold"), Plain.FlashColour.Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			TestTrue(TEXT("the flash gold is the colour the material's flash had"), SKKBRewardFx::HullFlashGold.Equals(FLinearColor(1.f, 0.539f, 0.041f), 1e-5f));
			TestTrue(TEXT("the reward's flash is the flash gold"), SKKBRewardFx::HullGlowAt(Frame, 0.3f, false, Ship).FlashColour.Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			const SKKBRewardFx::FHullGlow Merged = SKKBRewardFx::MergeHullGlows({});
			TestEqual(TEXT("nothing lit: rim"), Merged.Rim, 0.f);
			TestEqual(TEXT("nothing lit: flash"), Merged.Flash, 0.f);
			TestTrue(TEXT("nothing lit: flash gold"), Merged.FlashColour.Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
		});

		It("merges the sources: the largest rim and flash, and the colour of the source that flashes most", [this]()
		{
			const FLinearColor Blue(0.f, 0.f, 1.f);
			const FLinearColor Red(1.f, 0.f, 0.f);
			const SKKBRewardFx::FHullGlow Sources[] = {
				{ 0.9f, 0.2f, FLinearColor::Green },
				{ 0.1f, 0.7f, Blue },
				{ 0.4f, 0.3f, Red },
			};
			const SKKBRewardFx::FHullGlow Merged = SKKBRewardFx::MergeHullGlows(Sources);
			TestEqual(TEXT("the largest rim"), Merged.Rim, 0.9f);
			TestEqual(TEXT("the largest flash"), Merged.Flash, 0.7f);
			TestTrue(TEXT("the strongest flash is blue, not the strongest rim"), Merged.FlashColour.Equals(Blue, 1e-5f));
		});

		It("keeps the flash gold when no source flashes, and the first source wins a tie", [this]()
		{
			const FLinearColor Blue(0.f, 0.f, 1.f);
			const SKKBRewardFx::FHullGlow RimOnly[] = {
				{ 0.2f, 0.f, FLinearColor::Green },
				{ 0.6f, 0.f, Blue },
			};
			TestTrue(TEXT("a rim names no colour"), SKKBRewardFx::MergeHullGlows(RimOnly).FlashColour.Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			const SKKBRewardFx::FHullGlow Tie[] = {
				{ 0.f, 0.5f, Blue },
				{ 0.f, 0.5f, FLinearColor::Green },
			};
			TestTrue(TEXT("a tie keeps the first"), SKKBRewardFx::MergeHullGlows(Tie).FlashColour.Equals(Blue, 1e-5f));
			const SKKBRewardFx::FHullGlow FlashBeatsRim[] = {
				{ 5.f, 0.f, FLinearColor::Green },
				{ 0.f, 0.01f, Blue },
			};
			TestTrue(TEXT("a flash beats a larger rim"), SKKBRewardFx::MergeHullGlows(FlashBeatsRim).FlashColour.Equals(Blue, 1e-5f));
		});

		It("reads the flash colour from three indices after the rim and the flash", [this]()
		{
			TestEqual(TEXT("rim"), SKKBRewardFx::HullRimDataIndex, 0);
			TestEqual(TEXT("flash"), SKKBRewardFx::HullFlashDataIndex, 1);
			TestEqual(TEXT("red at 2, green at 3, blue at 4"), SKKBRewardFx::HullFlashColourDataIndex, 2);
		});
	});

	Describe("the pop", [this]()
	{
		It("rises to the pop scale, overshoots on the way back and rests at 1", [this]()
		{
			TestEqual(TEXT("before"), SKKBRewardFx::PopStretchAt(-Frame, Ship), 1.f);
			TestEqual(TEXT("peak"), SKKBRewardFx::PopStretchAt(Ship.PopPeakS, Ship), Ship.PopScale, 0.001f);
			const float Back = Ship.PopPeakS + 0.6f * (Ship.PopDurationS - Ship.PopPeakS);
			TestTrue(TEXT("overshoot"), SKKBRewardFx::PopStretchAt(Back, Ship) < 1.f);
			TestEqual(TEXT("rest"), SKKBRewardFx::PopStretchAt(Ship.PopDurationS, Ship), 1.f, 0.001f);
			TestTrue(TEXT("ends after the pop"), SKKBRewardFx::ShipEndS(0.5f, Ship) >= 0.5f + Ship.PopDelayS + Ship.PopDurationS);
		});

		It("ends the helix HelixEndAfterPopS after the pop", [this]()
		{
			TestEqual(TEXT("helix end"), SKKBRewardFx::HelixEndS(0.5f, Ship), 0.5f + Ship.PopDelayS + Ship.HelixEndAfterPopS, 1e-5f);
		});
	});

	Describe("the screen layer", [this]()
	{
		It("stays off outside its window, darkens most at the pop and widens the wave as it fades", [this]()
		{
			const FSKKBRewardScreenSettings Screen;
			TestFalse(TEXT("off before"), SKKBRewardFx::ScreenFxAt(Screen.Dim.StartS - Frame, Screen).IsActive());
			TestEqual(TEXT("dim peak at the pop"), SKKBRewardFx::ScreenFxAt(Screen.Dim.PeakS, Screen).Dim, Screen.Dim.Amount, 0.001f);
			const float Early = FMath::Lerp(Screen.Wave.StartS, Screen.Wave.EndS, 0.25f);
			const float Late = FMath::Lerp(Screen.Wave.StartS, Screen.Wave.EndS, 0.75f);
			const SKKBRewardFx::FScreenFx EarlyFx = SKKBRewardFx::ScreenFxAt(Early, Screen);
			const SKKBRewardFx::FScreenFx LateFx = SKKBRewardFx::ScreenFxAt(Late, Screen);
			TestTrue(TEXT("wave inside its radii"), EarlyFx.WaveRadius > Screen.Wave.FromRadius && LateFx.WaveRadius < Screen.Wave.ToRadius);
			TestTrue(TEXT("wave widens"), LateFx.WaveRadius > EarlyFx.WaveRadius);
			TestTrue(TEXT("wave fades"), LateFx.WaveAmount < EarlyFx.WaveAmount && LateFx.WaveAmount > 0.f);
			const float End = SKKBRewardFx::ScreenEndAfterPopS(Screen);
			TestTrue(TEXT("ends after both"), End >= Screen.Dim.EndS && End >= Screen.Wave.EndS);
			TestFalse(TEXT("off after"), SKKBRewardFx::ScreenFxAt(End + Frame, Screen).IsActive());
		});
	});

	Describe("the component", [this]()
	{
		BeforeEach([this]()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
			SpawnRewardRound();
		});

		AfterEach([this]()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			World = nullptr;
			System = nullptr;
			Fx = nullptr;
			Progression = nullptr;
		});

		It("plays for a planet with a reward and stops its impulse", [this]()
		{
			HitAndSatisfy(0);
			TestEqual(TEXT("one run"), Fx->GetRunCount(), 1);
			TestFalse(TEXT("impulse stopped"), Planet(0)->ImpulseShell->IsVisible());
		});

		It("leaves a planet without a reward to its impulse", [this]()
		{
			ClaimEveryUpgrade();
			HitAndSatisfy(1);
			TestEqual(TEXT("no run"), Fx->GetRunCount(), 0);
			TestTrue(TEXT("impulse plays"), Planet(1)->ImpulseShell->IsVisible());
		});

		It("ends a run without a ship once the burst has played", [this]()
		{
			HitAndSatisfy(0);
			Fx->Advance(1.f);
			TestEqual(TEXT("over"), Fx->GetRunCount(), 0);
		});

		It("tells the HUD how long until the helix ends and plays until then", [this]()
		{
			TestEqual(TEXT("no run"), Fx->GetHudFlashDelayS(AnyReward), 0.f);
			SpawnPlayerShipBesidePlanet();
			HitAndSatisfy(0);
			TestEqual(TEXT("before the arrival"), Fx->GetHudFlashDelayS(AnyReward), UE_BIG_NUMBER);
			if (!PlayUntilTheOrbArrives())
			{
				return;
			}
			const float HelixEndS = SKKBRewardFx::HelixEndS(*Fx->GetRuns()[0].ArrivalS, Fx->GetSettings()->Ship);
			TestEqual(TEXT("after the arrival"), Fx->GetHudFlashDelayS(AnyReward), HelixEndS - Fx->GetRuns()[0].ElapsedS, 1e-4f);
			float LastElapsedS = 0.f;
			for (int32 Step = 0; Step < 600 && Fx->GetRunCount() > 0; ++Step)
			{
				LastElapsedS = Fx->GetRuns()[0].ElapsedS;
				Fx->Advance(Frame);
			}
			TestTrue(TEXT("plays until the helix ends"), LastElapsedS + Frame >= HelixEndS);
		});

		It("tells each reward's HUD slot the time left on its own run", [this]()
		{
			SpawnPlayerShipBesidePlanet();
			if (!PlayUntilTheOrbArrives())
			{
				return;
			}
			HitAndSatisfy(1);
			if (!TestEqual(TEXT("two runs"), Fx->GetRunCount(), 2))
			{
				return;
			}
			const FSKKBRewardFxRun& First = Fx->GetRuns()[0];
			const FPlanetReward SecondReward = Fx->GetRuns()[1].Reward;
			if (!TestFalse(TEXT("different rewards"), First.Reward == SecondReward))
			{
				return;
			}
			const float HelixEndS = SKKBRewardFx::HelixEndS(*First.ArrivalS, Fx->GetSettings()->Ship);
			TestEqual(TEXT("the first follows its own run"), Fx->GetHudFlashDelayS(RewardIs(First.Reward)), HelixEndS - First.ElapsedS, 1e-4f);
			TestEqual(TEXT("the second waits for its orb"), Fx->GetHudFlashDelayS(RewardIs(SecondReward)), UE_BIG_NUMBER);
			TestEqual(TEXT("no run for another reward"), Fx->GetHudFlashDelayS([](const FPlanetReward&) { return false; }), 0.f);
		});

		It("stops every run at once", [this]()
		{
			HitAndSatisfy(0);
			Fx->StopAll();
			TestEqual(TEXT("stopped"), Fx->GetRunCount(), 0);
		});

		It("lights every ship part through its primitive data after the arrival and clears it on stop", [this]()
		{
			ASKKBShipPawn* PlayerShip = SpawnPlayerShipBesidePlanet();
			if (!PlayUntilTheOrbArrives())
			{
				return;
			}
			Fx->Advance(Frame);
			const auto DataAt = [](const UStaticMeshComponent& Part, const int32 Index)
			{
				const TArray<float>& Data = Part.GetCustomPrimitiveData().Data;
				return Data.IsValidIndex(Index) ? Data[Index] : 0.f;
			};
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
			{
				const UStaticMeshComponent* Part = PlayerShip->GetPartComponent(static_cast<ESKKBShipPart>(Index));
				if (TestNotNull(FString::Printf(TEXT("part %d"), Index), Part))
				{
					TestTrue(FString::Printf(TEXT("part %d rim lit"), Index), DataAt(*Part, SKKBRewardFx::HullRimDataIndex) > 0.f);
					for (int32 Channel = 0; Channel < 3; ++Channel)
					{
						TestEqual(FString::Printf(TEXT("part %d flash gold channel %d"), Index, Channel),
							DataAt(*Part, SKKBRewardFx::HullFlashColourDataIndex + Channel), SKKBRewardFx::HullFlashGold.Component(Channel), 1e-5f);
					}
				}
			}
			Fx->StopAll();
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
			{
				const UStaticMeshComponent* Part = PlayerShip->GetPartComponent(static_cast<ESKKBShipPart>(Index));
				TestEqual(FString::Printf(TEXT("part %d rim cleared"), Index), DataAt(*Part, SKKBRewardFx::HullRimDataIndex), 0.f);
				TestEqual(FString::Printf(TEXT("part %d flash cleared"), Index), DataAt(*Part, SKKBRewardFx::HullFlashDataIndex), 0.f);
			}
		});

		It("lights the hull to the larger of the reward's glow and another source's, and a clear takes only its own", [this]()
		{
			ASKKBShipPawn* PlayerShip = SpawnPlayerShipBesidePlanet();
			if (!PlayUntilTheOrbArrives())
			{
				return;
			}
			Fx->Advance(Frame);
			const auto RimOf = [PlayerShip]()
			{
				const TArray<float>& Data = PlayerShip->GetPartComponent(ESKKBShipPart::Hull)->GetCustomPrimitiveData().Data;
				return Data.IsValidIndex(SKKBRewardFx::HullRimDataIndex) ? Data[SKKBRewardFx::HullRimDataIndex] : 0.f;
			};
			const float RewardRim = RimOf();
			TestTrue(TEXT("the reward lights the hull"), RewardRim > 0.f);

			PlayerShip->SetHullGlow(TEXT("Brighter"), { RewardRim + 1.f, 0.f });
			Fx->Advance(Frame);
			TestEqual(TEXT("the brighter source wins"), RimOf(), RewardRim + 1.f);

			PlayerShip->SetHullGlow(TEXT("Brighter"), {});
			TestTrue(TEXT("the reward's glow stays"), RimOf() > 0.f);

			PlayerShip->SetHullGlow(TEXT("Dimmer"), { 0.0001f, 0.f });
			Fx->StopAll();
			TestEqual(TEXT("the stop clears only the reward's glow"), RimOf(), 0.0001f);
			PlayerShip->SetHullGlow(TEXT("Dimmer"), {});
			TestEqual(TEXT("dark"), RimOf(), 0.f);
		});

		It("colours the flash by the source that flashes most, leaves it gold for a rim, and goes back to gold when it ends", [this]()
		{
			ASKKBShipPawn* PlayerShip = SpawnPlayerShipBesidePlanet();
			if (!PlayUntilTheOrbArrives())
			{
				return;
			}
			Fx->Advance(Frame);
			const auto ColourOf = [PlayerShip](const ESKKBShipPart Part)
			{
				const TArray<float>& Data = PlayerShip->GetPartComponent(Part)->GetCustomPrimitiveData().Data;
				const int32 First = SKKBRewardFx::HullFlashColourDataIndex;
				return Data.IsValidIndex(First + 2) ? FLinearColor(Data[First], Data[First + 1], Data[First + 2]) : FLinearColor(-1.f, -1.f, -1.f);
			};
			const FLinearColor Blue(0.f, 0.f, 1.f);
			PlayerShip->SetHullGlow(TEXT("BlueRim"), { 50.f, 0.f, Blue });
			TestTrue(TEXT("a rim does not recolour the flash"), ColourOf(ESKKBShipPart::Hull).Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			PlayerShip->SetHullGlow(TEXT("BlueRim"), {});
			PlayerShip->SetHullGlow(TEXT("Blue"), { 0.f, 5.f, Blue });
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
			{
				TestTrue(FString::Printf(TEXT("part %d is blue"), Index), ColourOf(static_cast<ESKKBShipPart>(Index)).Equals(Blue, 1e-5f));
			}
			PlayerShip->SetHullGlow(TEXT("Blue"), {});
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
			{
				TestTrue(FString::Printf(TEXT("part %d is flash gold again"), Index),
					ColourOf(static_cast<ESKKBShipPart>(Index)).Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			}
		});

		It("gives the ship effect the camera in the effect's own frame and the pixel scale", [this]()
		{
			USKKBRewardFxSettings* Settings = NewObject<USKKBRewardFxSettings>(GetTransientPackage());
			Settings->ShipSystem = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Reward/NS_RewardShip.NS_RewardShip"));
			Fx->SetSettings(Settings);
			SpawnPlayerShipBesidePlanet();
			// Without initialised actors the controller spawns no camera manager on its own.
			World->GetFirstPlayerController()->SpawnPlayerCameraManager();
			if (!TestNotNull(TEXT("ship system"), Settings->ShipSystem.Get()) || !PlayUntilTheOrbArrives())
			{
				return;
			}
			// Without an RHI the effect completes and destroys itself on activation, so look among the garbage too.
			UNiagaraComponent* Effect = nullptr;
			ForEachObjectWithOuter(Fx->GetOwner(), [&Effect, Settings](UObject* Object)
			{
				UNiagaraComponent* Candidate = Cast<UNiagaraComponent>(Object);
				Effect = Candidate && Candidate->GetAsset() == Settings->ShipSystem ? Candidate : Effect;
			}, false, RF_NoFlags, EInternalObjectFlags::None);
			if (!TestNotNull(TEXT("ship effect"), Effect))
			{
				return;
			}
			const APlayerCameraManager* Camera = World->GetFirstPlayerController()->PlayerCameraManager;
			const FTransform& EffectTransform = Effect->GetComponentTransform();
			const FVector ExpectedOffset =
				EffectTransform.InverseTransformVectorNoScale(Camera->GetCameraLocation() - EffectTransform.GetLocation());
			const float ExpectedCmPerPxPerCm =
				2.f * FMath::Tan(SKKBRewardFx::VerticalFovRad(Camera->GetFOVAngle(), WideAspect) * 0.5f) / 720.f;
			const FNiagaraUserRedirectionParameterStore& Parameters = Effect->GetOverrideParameters();
			const FVector3f Offset = Parameters.GetParameterValue<FVector3f>(
				FNiagaraVariable(FNiagaraTypeDefinition::GetVec3Def(), TEXT("User.ViewOffset")));
			const float CmPerPxPerCm = Parameters.GetParameterValue<float>(
				FNiagaraVariable(FNiagaraTypeDefinition::GetFloatDef(), TEXT("User.CmPerPxPerCm")));
			TestTrue(TEXT("camera offset"), FVector(Offset).Equals(ExpectedOffset, 1.f));
			TestTrue(TEXT("pixel scale from the camera"), FMath::IsNearlyEqual(CmPerPxPerCm, ExpectedCmPerPxPerCm, 1e-6f));
		});

		It("puts its screen material on the player ship's camera for the pop and gives the camera back after", [this]()
		{
			USKKBRewardFxSettings* Settings = NewObject<USKKBRewardFxSettings>(GetTransientPackage());
			Settings->Screen.Material = UMaterial::GetDefaultMaterial(MD_PostProcess);
			Fx->SetSettings(Settings);
			ASKKBShipPawn* PlayerShip = SpawnPlayerShipBesidePlanet();
			const UCameraComponent* Camera = PlayerShip->FindComponentByClass<UCameraComponent>();
			const auto Blendables = [Camera]() -> const TArray<FWeightedBlendable>& { return Camera->PostProcessSettings.WeightedBlendables.Array; };
			if (!TestNotNull(TEXT("ship camera"), Camera) || !PlayUntilTheOrbArrives())
			{
				return;
			}
			const float PopS = *Fx->GetRuns()[0].ArrivalS + Settings->Ship.PopDelayS;
			while (Fx->GetRunCount() > 0 && Fx->GetRuns()[0].ElapsedS < PopS)
			{
				Fx->Advance(Frame);
			}
			const UMaterialInstanceDynamic* Added = Blendables().Num() == 1 ? Cast<UMaterialInstanceDynamic>(Blendables()[0].Object) : nullptr;
			if (TestNotNull(TEXT("screen material on the camera at the pop"), Added))
			{
				TestEqual(TEXT("its parent"), Added->Parent.Get(), Settings->Screen.Material.Get());
				TestEqual(TEXT("full weight"), Blendables()[0].Weight, 1.f);
			}
			for (int32 Step = 0; Step < 120 && Fx->GetRunCount() > 0; ++Step)
			{
				Fx->Advance(Frame);
			}
			TestEqual(TEXT("run over"), Fx->GetRunCount(), 0);
			TestEqual(TEXT("camera given back"), Blendables().Num(), 0);
		});
	});
}

#endif

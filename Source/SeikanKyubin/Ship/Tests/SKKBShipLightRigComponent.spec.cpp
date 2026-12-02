#include "Misc/AutomationTest.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Ship/SKKBShipLightRigComponent.h"
#include "Ship/SKKBShipLightRigSettings.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Star.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipLightRigComponentSpec, "SKKB.Ship.LightRigComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	USKKBShipLightRigComponent* LightRig = nullptr;

	static const TCHAR* SettingsPath() { return TEXT("/Game/Ship/DA_ShipLightRig.DA_ShipLightRig"); }

	static bool IsOnChannelOneOnly(const FLightingChannels& Channels)
	{
		return !Channels.bChannel0 && Channels.bChannel1 && !Channels.bChannel2;
	}

	/** Every model part is on the stars' channel 0 and the rig's channel 1, and off the menu studio's channel 2. */
	static bool AreAllPartsOnChannels0And1(const ASKKBShipPawn& OfShip)
	{
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
		{
			const FLightingChannels& Channels = OfShip.GetPartComponent(static_cast<ESKKBShipPart>(Index))->LightingChannels;
			if (!Channels.bChannel0 || !Channels.bChannel1 || Channels.bChannel2) return false;
		}
		return true;
	}

	TArray<UDirectionalLightComponent*> Lights() const
	{
		return {LightRig->GetKeyLight(), LightRig->GetFillLight(), LightRig->GetRimLight()};
	}

	/** The direction AngleDeg from From towards To, turning in their common plane. */
	static FVector Turned(const FVector& From, const FVector& To, float AngleDeg)
	{
		const FVector Axis = (From ^ To).GetSafeNormal();
		return FQuat(Axis, FMath::DegreesToRadians(AngleDeg)).RotateVector(From);
	}

	/** A star 200 m down +X, bright enough to reach the ship at the origin. */
	AStar* SpawnStar() const
	{
		const FTransform StarTransform(FVector(20000, 0, 0));
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), StarTransform);
		FStarSpawnParams Params;
		Params.Light.Intensity = 2.f;
		Params.Light.AttenuationRadius = 100000.f;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(StarTransform);
		return Star;
	}

	/** The key comes from Star, lifted by ElevationDeg, and tops its light up to TargetLux. */
	void TestKeyTurnedTowards(const AStar& Star)
	{
		const USKKBShipLightRigSettings& Numbers = *LightRig->Settings;
		const FVector ToStar = Turned((Star.GetActorLocation() - Ship->GetActorLocation()).GetSafeNormal(), FVector::UpVector, Numbers.Key.ElevationDeg);
		const UDirectionalLightComponent* Key = LightRig->GetKeyLight();
		if (!TestNotNull(TEXT("key"), Key)) return;
		TestTrue(*FString::Printf(TEXT("from the star, lifted: %s"), *Key->GetForwardVector().ToString()), Key->GetForwardVector().Equals(-ToStar, 1e-3));
		const float StarLuminance = FLinearColor(Star.GetIlluminanceAt(Ship->GetActorLocation())).GetLuminance();
		const float KeyLuminance = Key->Intensity * Key->GetLightColor().GetLuminance();
		TestEqual(TEXT("tops the star up"), KeyLuminance, FMath::Max(Numbers.Key.MinLux, Numbers.Key.TargetLux - StarLuminance), 0.02f);
	}

	/** Writes the weight the ViewFlow director writes, to the test world's instance of MPC_Menu. */
	void SetMenuLightWeight(float Weight)
	{
		UMaterialParameterCollection* Collection = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Flow/MPC_Menu.MPC_Menu"));
		if (!TestNotNull(TEXT("MPC_Menu (run git lfs pull)"), Collection)) return;
		UMaterialParameterCollectionInstance* Instance = World->GetParameterCollectionInstance(Collection);
		if (!TestNotNull(TEXT("the world's MPC_Menu instance"), Instance)) return;
		TestTrue(TEXT("MenuLightWeight is a scalar of MPC_Menu"), Instance->SetScalarParameterValue(TEXT("MenuLightWeight"), Weight));
	}

	/** One frame of key 3, fill 2 and rim 5 handed to the lights at the given menu light weight. */
	void ApplyFrameAtMenuLightWeight(float Weight)
	{
		Ship->DispatchBeginPlay();
		SetMenuLightWeight(Weight);
		FSKKBShipLightRigFrame Frame;
		Frame.Key = {FVector::RightVector, 3.f, FLinearColor::White};
		Frame.Fill = {FVector::UpVector, 2.f, FLinearColor::White};
		Frame.Rim = {FVector::BackwardVector, 5.f, FLinearColor::White};
		LightRig->ApplyFrame(Frame);
	}

	static void SetSolo(int32 Value)
	{
		if (IConsoleVariable* Solo = IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Light.Solo")))
		{
			Solo->Set(Value, ECVF_SetByConsole);
		}
	}

	/** Solo Value, one tick, then which of key, fill and rim show, and whether the stars still reach the model. */
	void TestSolo(int32 Value, bool bKey, bool bFill, bool bRim, bool bStars)
	{
		SetSolo(Value);
		Ship->DispatchBeginPlay();
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
		if (!TestNotNull(TEXT("key"), LightRig->GetKeyLight())) return;
		TestEqual(*FString::Printf(TEXT("solo %d: key shows"), Value), LightRig->GetKeyLight()->IsVisible(), bKey);
		TestEqual(*FString::Printf(TEXT("solo %d: fill shows"), Value), LightRig->GetFillLight()->IsVisible(), bFill);
		TestEqual(*FString::Printf(TEXT("solo %d: rim shows"), Value), LightRig->GetRimLight()->IsVisible(), bRim);
		const FLightingChannels& Channels = Ship->GetShipModel()->LightingChannels;
		TestEqual(*FString::Printf(TEXT("solo %d: the stars reach the model"), Value), static_cast<bool>(Channels.bChannel0), bStars);
		TestTrue(*FString::Printf(TEXT("solo %d: the rig still reaches the model"), Value), static_cast<bool>(Channels.bChannel1));
	}

END_DEFINE_SPEC(FSKKBShipLightRigComponentSpec)

void FSKKBShipLightRigComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Ship = World ? World->SpawnActor<ASKKBShipPawn>() : nullptr;
		LightRig = Ship ? Ship->FindComponentByClass<USKKBShipLightRigComponent>() : nullptr;
		TestNotNull(TEXT("the ship has its light rig"), LightRig);
	});

	AfterEach([this]()
	{
		SetSolo(0);
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		LightRig = nullptr;
	});

	It("reads DA_ShipLightRig", [this]()
	{
		if (!LightRig) return;
		const USKKBShipLightRigSettings* Asset = LoadObject<USKKBShipLightRigSettings>(nullptr, SettingsPath());
		TestNotNull(TEXT("DA_ShipLightRig (run git lfs pull)"), Asset);
		TestTrue(TEXT("the rig's settings"), LightRig->Settings == Asset);
	});

	It("builds no light before BeginPlay", [this]()
	{
		if (!LightRig) return;
		for (const UDirectionalLightComponent* Light : Lights())
		{
			TestNull(TEXT("no light yet"), Light);
		}
	});

	It("builds a key, a fill and a rim at BeginPlay that light channel 1 only, with no bounce and no fog", [this]()
	{
		if (!LightRig) return;
		Ship->DispatchBeginPlay();
		for (const UDirectionalLightComponent* Light : Lights())
		{
			if (!TestNotNull(TEXT("light"), Light)) return;
			TestTrue(*FString::Printf(TEXT("%s on channel 1 only"), *Light->GetName()), IsOnChannelOneOnly(Light->LightingChannels));
			TestEqual(*FString::Printf(TEXT("%s gives Lumen no bounce"), *Light->GetName()), Light->IndirectLightingIntensity, 0.f);
			TestEqual(*FString::Printf(TEXT("%s lights no fog"), *Light->GetName()), Light->VolumetricScatteringIntensity, 0.f);
			TestFalse(*FString::Printf(TEXT("%s is no sky's sun"), *Light->GetName()), Light->IsUsedAsAtmosphereSunLight());
			TestEqual(*FString::Printf(TEXT("%s moves"), *Light->GetName()), Light->Mobility.GetValue(), EComponentMobility::Movable);
		}
		TestTrue(TEXT("the key casts the ship's shadow"), static_cast<bool>(LightRig->GetKeyLight()->CastShadows));
		TestFalse(TEXT("the fill casts none"), static_cast<bool>(LightRig->GetFillLight()->CastShadows));
		TestFalse(TEXT("the rim casts none"), static_cast<bool>(LightRig->GetRimLight()->CastShadows));
	});

	It("makes the key the one forward-shaded light, so the rig's lights do not compete for it", [this]()
	{
		if (!LightRig) return;
		Ship->DispatchBeginPlay();
		if (!TestNotNull(TEXT("key"), LightRig->GetKeyLight())) return;
		TestEqual(TEXT("key priority"), LightRig->GetKeyLight()->ForwardShadingPriority, 1);
		TestEqual(TEXT("fill priority"), LightRig->GetFillLight()->ForwardShadingPriority, 0);
		TestEqual(TEXT("rim priority"), LightRig->GetRimLight()->ForwardShadingPriority, 0);
	});

	It("builds no light without settings", [this]()
	{
		if (!LightRig) return;
		AddExpectedMessage(TEXT("has no light rig settings"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1, false);
		LightRig->Settings = nullptr;
		Ship->DispatchBeginPlay();
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
		for (const UDirectionalLightComponent* Light : Lights())
		{
			TestNull(TEXT("no light"), Light);
		}
	});

	It("hands a frame to its lights, with the settings' source angle and specular scales", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		Ship->DispatchBeginPlay();
		FSKKBShipLightRigFrame Frame;
		Frame.Key = {FVector::RightVector, 3.f, FLinearColor(1.f, 0.f, 0.f)};
		Frame.Fill = {FVector::UpVector, 2.f, FLinearColor(0.f, 1.f, 0.f)};
		Frame.Rim = {FVector::BackwardVector, 5.f, FLinearColor(0.f, 0.f, 1.f)};
		LightRig->ApplyFrame(Frame);
		const UDirectionalLightComponent* Key = LightRig->GetKeyLight();
		if (!TestNotNull(TEXT("key"), Key)) return;
		TestTrue(*FString::Printf(TEXT("the key shines from +Y: %s"), *Key->GetForwardVector().ToString()),
			Key->GetForwardVector().Equals(FVector::LeftVector, 1e-4));
		TestEqual(TEXT("key intensity"), Key->Intensity, 3.f);
		TestTrue(TEXT("key colour"), Key->GetLightColor().Equals(FLinearColor(1.f, 0.f, 0.f), 0.01f));
		TestTrue(TEXT("the fill shines from above"), LightRig->GetFillLight()->GetForwardVector().Equals(FVector::DownVector, 1e-4));
		TestTrue(TEXT("the rim shines from -X"), LightRig->GetRimLight()->GetForwardVector().Equals(FVector::ForwardVector, 1e-4));
		const USKKBShipLightRigSettings& Numbers = *LightRig->Settings;
		TestEqual(TEXT("key source angle"), Key->LightSourceAngle, Numbers.Key.SourceAngleDeg);
		TestEqual(TEXT("key specular"), Key->SpecularScale, Numbers.Key.SpecularScale);
		TestEqual(TEXT("fill specular"), LightRig->GetFillLight()->SpecularScale, Numbers.Fill.SpecularScale);
		TestEqual(TEXT("rim specular"), LightRig->GetRimLight()->SpecularScale, Numbers.Rim.SpecularScale);
	});

	It("is dark while the menu's MenuLightWeight is 1: the menu level's ship lights have the ship", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		ApplyFrameAtMenuLightWeight(1.f);
		TestEqual(TEXT("key"), LightRig->GetKeyLight()->Intensity, 0.f);
		TestEqual(TEXT("fill"), LightRig->GetFillLight()->Intensity, 0.f);
		TestEqual(TEXT("rim"), LightRig->GetRimLight()->Intensity, 0.f);
	});

	It("keeps the share the menu light weight leaves", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		ApplyFrameAtMenuLightWeight(0.25f);
		TestEqual(TEXT("key"), LightRig->GetKeyLight()->Intensity, 2.25f, 1e-4f);
		TestEqual(TEXT("fill"), LightRig->GetFillLight()->Intensity, 1.5f, 1e-4f);
		TestEqual(TEXT("rim"), LightRig->GetRimLight()->Intensity, 3.75f, 1e-4f);
	});

	It("takes the model off the stars' channel while the menu light weight is above 0, and the key gives the star's share", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		const AStar* Star = SpawnStar();
		Ship->DispatchBeginPlay();
		SetMenuLightWeight(0.5f);
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
		const UDirectionalLightComponent* Key = LightRig->GetKeyLight();
		if (!TestNotNull(TEXT("key"), Key)) return;
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
		{
			const FLightingChannels& Channels = Ship->GetPartComponent(static_cast<ESKKBShipPart>(Index))->LightingChannels;
			TestTrue(*FString::Printf(TEXT("part %d is on channel 1 only"), Index), IsOnChannelOneOnly(Channels));
		}
		TestEqual(TEXT("half of all of TargetLux"), Key->Intensity * Key->GetLightColor().GetLuminance(), LightRig->Settings->Key.TargetLux * 0.5f, 0.02f);

		SetMenuLightWeight(0.f);
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
		TestTrue(TEXT("back on channels 0 and 1 in flight"), AreAllPartsOnChannels0And1(*Ship));
		TestKeyTurnedTowards(*Star);
	});

	It("turns the key towards a star in the world and tops its light up", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		const AStar* Star = SpawnStar();
		Ship->DispatchBeginPlay();
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
		TestKeyTurnedTowards(*Star);
	});

	It("turns the key towards a star spawned after BeginPlay", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		Ship->DispatchBeginPlay();
		const AStar* Star = SpawnStar();
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
		TestKeyTurnedTowards(*Star);
	});

	Describe("skkb.Light.Solo", [this]()
	{
		It("is a console variable", [this]()
		{
			TestNotNull(TEXT("skkb.Light.Solo"), IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Light.Solo")));
		});

		It("0 shows every light and the stars", [this]()
		{
			if (!LightRig || !LightRig->Settings) return;
			TestSolo(0, true, true, true, true);
		});

		It("1 shows the key alone", [this]()
		{
			if (!LightRig || !LightRig->Settings) return;
			TestSolo(1, true, false, false, false);
		});

		It("2 shows the fill alone", [this]()
		{
			if (!LightRig || !LightRig->Settings) return;
			TestSolo(2, false, true, false, false);
		});

		It("3 shows the rim alone", [this]()
		{
			if (!LightRig || !LightRig->Settings) return;
			TestSolo(3, false, false, true, false);
		});

		It("4 shows the stars alone", [this]()
		{
			if (!LightRig || !LightRig->Settings) return;
			TestSolo(4, false, false, false, true);
		});

		It("back to 0 shows every light and the stars again", [this]()
		{
			if (!LightRig || !LightRig->Settings) return;
			TestSolo(1, true, false, false, false);
			SetSolo(0);
			LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);
			TestTrue(TEXT("fill shows"), LightRig->GetFillLight()->IsVisible());
			TestTrue(TEXT("rim shows"), LightRig->GetRimLight()->IsVisible());
			TestTrue(TEXT("the stars reach the model"), static_cast<bool>(Ship->GetShipModel()->LightingChannels.bChannel0));
		});
	});

	It("lights the ship's five parts on channels 0 and 1, not 2", [this]()
	{
		if (!Ship) return;
		TestTrue(TEXT("channel 0: the stars, channel 1: the rig, channel 2 (the menu studio) off"), AreAllPartsOnChannels0And1(*Ship));
	});

	It("gives BP_SKKBShip's parts channels 0 and 1, not 2, and the rig DA_ShipLightRig", [this]()
	{
		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull)"), ShipClass)) return;
		ASKKBShipPawn* BlueprintShip = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("a BP_SKKBShip instance"), BlueprintShip)) return;
		TestTrue(TEXT("channels 0 and 1, not 2"), AreAllPartsOnChannels0And1(*BlueprintShip));
		const USKKBShipLightRigComponent* BlueprintRig = BlueprintShip->FindComponentByClass<USKKBShipLightRigComponent>();
		if (!TestNotNull(TEXT("the Blueprint's rig"), BlueprintRig)) return;
		TestTrue(TEXT("DA_ShipLightRig"), BlueprintRig->Settings == LoadObject<USKKBShipLightRigSettings>(nullptr, SettingsPath()));
	});
}

#endif

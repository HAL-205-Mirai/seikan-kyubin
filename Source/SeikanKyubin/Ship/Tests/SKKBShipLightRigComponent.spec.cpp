#include "Misc/AutomationTest.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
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

	It("turns the key towards a star in the world and tops its light up", [this]()
	{
		if (!LightRig || !LightRig->Settings) return;
		const FTransform StarTransform(FVector(20000, 0, 0));
		AStar* Star = World->SpawnActorDeferred<AStar>(AStar::StaticClass(), StarTransform);
		FStarSpawnParams Params;
		Params.Light.Intensity = 2.f;
		Params.Light.AttenuationRadius = 100000.f;
		Star->InitializeFromSystem(Params);
		Star->FinishSpawning(StarTransform);
		Ship->DispatchBeginPlay();
		LightRig->TickComponent(0.1f, LEVELTICK_All, nullptr);

		const USKKBShipLightRigSettings& Numbers = *LightRig->Settings;
		const FVector ToStar = Turned((Star->GetActorLocation() - Ship->GetActorLocation()).GetSafeNormal(), FVector::UpVector, Numbers.Key.ElevationDeg);
		const UDirectionalLightComponent* Key = LightRig->GetKeyLight();
		if (!TestNotNull(TEXT("key"), Key)) return;
		TestTrue(*FString::Printf(TEXT("from the star, lifted: %s"), *Key->GetForwardVector().ToString()), Key->GetForwardVector().Equals(-ToStar, 1e-3));
		const float StarLuminance = FLinearColor(Star->GetIlluminanceAt(Ship->GetActorLocation())).GetLuminance();
		const float KeyLuminance = Key->Intensity * Key->GetLightColor().GetLuminance();
		TestEqual(TEXT("tops the star up"), KeyLuminance, FMath::Max(Numbers.Key.MinLux, Numbers.Key.TargetLux - StarLuminance), 0.02f);
	});

	It("lights the ship's model on channels 0 and 1", [this]()
	{
		if (!Ship) return;
		const FLightingChannels& Channels = Ship->GetShipModel()->LightingChannels;
		TestTrue(TEXT("channel 0: the stars"), static_cast<bool>(Channels.bChannel0));
		TestTrue(TEXT("channel 1: the rig"), static_cast<bool>(Channels.bChannel1));
		TestFalse(TEXT("not channel 2"), static_cast<bool>(Channels.bChannel2));
	});

	It("gives BP_SKKBShip's model channels 0 and 1 and the rig DA_ShipLightRig", [this]()
	{
		UClass* ShipClass = LoadClass<ASKKBShipPawn>(nullptr, TEXT("/Game/Ship/BP_SKKBShip.BP_SKKBShip_C"));
		if (!TestNotNull(TEXT("BP_SKKBShip (run git lfs pull)"), ShipClass)) return;
		ASKKBShipPawn* BlueprintShip = World->SpawnActor<ASKKBShipPawn>(ShipClass, FTransform::Identity);
		if (!TestNotNull(TEXT("a BP_SKKBShip instance"), BlueprintShip)) return;
		const FLightingChannels& Channels = BlueprintShip->GetShipModel()->LightingChannels;
		TestTrue(TEXT("channels 0 and 1"), Channels.bChannel0 && Channels.bChannel1 && !Channels.bChannel2);
		const USKKBShipLightRigComponent* BlueprintRig = BlueprintShip->FindComponentByClass<USKKBShipLightRigComponent>();
		if (!TestNotNull(TEXT("the Blueprint's rig"), BlueprintRig)) return;
		TestTrue(TEXT("DA_ShipLightRig"), BlueprintRig->Settings == LoadObject<USKKBShipLightRigSettings>(nullptr, SettingsPath()));
	});
}

#endif

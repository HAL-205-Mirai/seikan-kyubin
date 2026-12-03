#include "Ship/SKKBShipLightRigComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Ship/SKKBShipLightRigSettings.h"
#include "Ship/SKKBShipLog.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Star.h"
#include "UObject/ConstructorHelpers.h"

#if !UE_BUILD_SHIPPING
namespace SKKBShipLightRigDebug
{
	enum class ESolo : int32
	{
		All = 0,
		Key = 1,
		Fill = 2,
		Rim = 3,
		StarsOnly = 4,
	};

	TAutoConsoleVariable<int32> CVarSolo(
		TEXT("skkb.Light.Solo"), 0,
		TEXT("Which lights reach the ship: 0 all, 1 the key alone, 2 the fill alone, 3 the rim alone, 4 the stars alone."));

	TAutoConsoleVariable<int32> CVarDebug(
		TEXT("skkb.Light.Debug"), 0,
		TEXT("1 draws the ship light rig's dominant system, turn progress, key lux, star lux and rim share on screen."));

	/** Two fixed keys: the engine updates each line in place. */
	constexpr int32 SystemLineKey = 130;
	constexpr int32 LuxLineKey = 131;

	ESolo ReadSolo()
	{
		const int32 Value = CVarSolo.GetValueOnGameThread();
		return Value >= static_cast<int32>(ESolo::Key) && Value <= static_cast<int32>(ESolo::StarsOnly)
			? static_cast<ESolo>(Value)
			: ESolo::All;
	}

	float Luminance(const FSKKBShipLight& Light)
	{
		return Light.Intensity * Light.Color.GetLuminance();
	}
}
#endif

USKKBShipLightRigComponent::USKKBShipLightRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// After the camera's arm, which flies in its own post-physics tick (BeginPlay makes that the order).
	PrimaryComponentTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<USKKBShipLightRigSettings> SettingsAsset(TEXT("/Game/Ship/DA_ShipLightRig.DA_ShipLightRig"));
	Settings = SettingsAsset.Object;
}

void USKKBShipLightRigComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Settings)
	{
		UE_LOG(LogSKKBShip, Warning, TEXT("%s has no light rig settings; the ship gets no key, fill or rim."), *GetPathName());
		return;
	}
	Camera = Owner->FindComponentByClass<UCameraComponent>();
	MenuCollection = Settings->MenuCollection.LoadSynchronous();
	if (const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(Owner))
	{
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
		{
			ModelParts.Add(Ship->GetPartComponent(static_cast<ESKKBShipPart>(Index)));
		}
	}
	KeyLight = MakeLight(TEXT("LightRigKey"), true);
	FillLight = MakeLight(TEXT("LightRigFill"), false);
	RimLight = MakeLight(TEXT("LightRigRim"), false);
	// Translucency and water take one directional light only; equal priorities make the editor warn every frame.
	KeyLight->SetForwardShadingPriority(1);

	if (USpringArmComponent* Arm = Owner->FindComponentByClass<USpringArmComponent>())
	{
		AddTickPrerequisiteComponent(Arm);
	}
}

void USKKBShipLightRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Settings || !KeyLight)
	{
		return;
	}
	const FSKKBShipLightRigFrame Frame = Rig.Step(GatherInput(DeltaTime), *Settings);
	ApplyFrame(Frame);
	const bool bStarsLightModel = StarsLightModel();
	for (UPrimitiveComponent* Part : ModelParts)
	{
		Part->SetLightingChannels(bStarsLightModel, Part->LightingChannels.bChannel1, Part->LightingChannels.bChannel2);
	}
#if !UE_BUILD_SHIPPING
	ApplySolo();
	DrawDebugText(Frame);
#endif
}

void USKKBShipLightRigComponent::ApplyFrame(const FSKKBShipLightRigFrame& Frame)
{
	if (!Settings || !KeyLight)
	{
		return;
	}
	const float RigShare = 1.f - ReadMenuLightWeight();
	const auto Apply = [RigShare](UDirectionalLightComponent& Light, const FSKKBShipLight& Values, float SpecularScale)
	{
		Light.SetWorldRotation((-Values.DirectionToLight).Rotation());
		Light.SetIntensity(Values.Intensity * RigShare);
		Light.SetLightColor(Values.Color);
		// SetSpecularScale clamps to 1, but the property takes more: the matte ship model needs a stronger highlight.
		if (Light.SpecularScale != SpecularScale)
		{
			Light.SpecularScale = SpecularScale;
			Light.MarkRenderStateDirty();
		}
	};
	Apply(*KeyLight, Frame.Key, Settings->Key.SpecularScale);
	Apply(*FillLight, Frame.Fill, Settings->Fill.SpecularScale);
	Apply(*RimLight, Frame.Rim, Settings->Rim.SpecularScale);
	KeyLight->SetLightSourceAngle(Settings->Key.SourceAngleDeg);
}

#if !UE_BUILD_SHIPPING
void USKKBShipLightRigComponent::ApplySolo()
{
	using SKKBShipLightRigDebug::ESolo;
	const ESolo Solo = SKKBShipLightRigDebug::ReadSolo();
	KeyLight->SetVisibility(Solo == ESolo::All || Solo == ESolo::Key);
	FillLight->SetVisibility(Solo == ESolo::All || Solo == ESolo::Fill);
	RimLight->SetVisibility(Solo == ESolo::All || Solo == ESolo::Rim);
	const bool bStarsReachModel = (Solo == ESolo::All || Solo == ESolo::StarsOnly) && StarsLightModel();
	for (UPrimitiveComponent* Part : ModelParts)
	{
		Part->SetLightingChannels(bStarsReachModel, Part->LightingChannels.bChannel1, Part->LightingChannels.bChannel2);
	}
}

void USKKBShipLightRigComponent::DrawDebugText(const FSKKBShipLightRigFrame& Frame) const
{
	using namespace SKKBShipLightRigDebug;
	if (!GEngine || CVarDebug.GetValueOnGameThread() == 0)
	{
		return;
	}
	const AActor* System = Systems.IsValidIndex(Frame.DominantSystem) ? Systems[Frame.DominantSystem].Get() : nullptr;
	const float RimShare = Settings->Rim.Lux > 0.f ? Luminance(Frame.Rim) / Settings->Rim.Lux : 0.f;
	GEngine->AddOnScreenDebugMessage(SystemLineKey, 0.f, FColor::White,
		FString::Printf(TEXT("LIGHT SYSTEM %s TURN %.2f"),
			System ? *System->GetActorNameOrLabel() : TEXT("none"), Frame.TransitionAlpha));
	GEngine->AddOnScreenDebugMessage(LuxLineKey, 0.f, FColor::White,
		FString::Printf(TEXT("KEY %.2f lx STAR %.2f lx RIM x%.2f"),
			Luminance(Frame.Key), Frame.StarLuminance, RimShare));
}
#endif

UDirectionalLightComponent* USKKBShipLightRigComponent::MakeLight(FName Name, bool bCastShadows)
{
	UDirectionalLightComponent* Light = NewObject<UDirectionalLightComponent>(GetOwner(), Name);
	Light->SetMobility(EComponentMobility::Movable);
	Light->LightingChannels = FLightingChannels();
	Light->LightingChannels.bChannel0 = false;
	Light->LightingChannels.bChannel1 = true;
	// Lumen's bounce and the fog ignore lighting channels: the rig would light the planets through them.
	Light->IndirectLightingIntensity = 0.f;
	Light->VolumetricScatteringIntensity = 0.f;
	Light->SetAtmosphereSunLight(false);
	Light->SetCastShadows(bCastShadows);
	Light->SetIntensity(0.f);
	Light->SetUsingAbsoluteRotation(true);
	Light->SetupAttachment(GetOwner()->GetRootComponent());
	Light->RegisterComponent();
	return Light;
}

float USKKBShipLightRigComponent::ReadMenuLightWeight() const
{
	const UMaterialParameterCollectionInstance* Instance = MenuCollection ? GetWorld()->GetParameterCollectionInstance(MenuCollection) : nullptr;
	float Weight = 0.f;
	if (Instance)
	{
		Instance->GetScalarParameterValue(Settings->MenuLightWeightParam, Weight);
	}
	return FMath::Clamp(Weight, 0.f, 1.f);
}

bool USKKBShipLightRigComponent::StarsLightModel() const
{
	return ReadMenuLightWeight() <= 0.f;
}

FSKKBShipLightRigInput USKKBShipLightRigComponent::GatherInput(float DeltaTime)
{
	FSKKBShipLightRigInput In;
	In.bStarsLightShip = StarsLightModel();
	In.ShipCm = GetOwner()->GetActorLocation();
	In.CameraRotation = Camera ? Camera->GetComponentQuat() : GetOwner()->GetActorQuat();
	In.Dt = DeltaTime;
	for (const AStar* Star : TActorRange<AStar>(GetWorld()))
	{
		In.Stars.Add({Star->GetActorLocation(), Star->GetIlluminanceAt(In.ShipCm), Systems.AddUnique(Star->GetOwner())});
	}
	return In;
}

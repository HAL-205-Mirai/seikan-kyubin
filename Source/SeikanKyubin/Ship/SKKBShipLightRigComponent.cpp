#include "Ship/SKKBShipLightRigComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "Ship/SKKBShipLightRigSettings.h"
#include "Ship/SKKBShipLog.h"
#include "Stellar/Star.h"
#include "UObject/ConstructorHelpers.h"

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
	KeyLight = MakeLight(TEXT("LightRigKey"), true);
	FillLight = MakeLight(TEXT("LightRigFill"), false);
	RimLight = MakeLight(TEXT("LightRigRim"), false);

	TArray<const AActor*> Systems;
	for (TActorIterator<AStar> It(GetWorld()); It; ++It)
	{
		Stars.Emplace(*It, Systems.AddUnique(It->GetOwner()));
	}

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
	ApplyFrame(Rig.Step(GatherInput(DeltaTime), *Settings));
}

void USKKBShipLightRigComponent::ApplyFrame(const FSKKBShipLightRigFrame& Frame)
{
	if (!Settings || !KeyLight)
	{
		return;
	}
	const auto Apply = [](UDirectionalLightComponent& Light, const FSKKBShipLight& Values, float SpecularScale)
	{
		Light.SetWorldRotation((-Values.DirectionToLight).Rotation());
		Light.SetIntensity(Values.Intensity);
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

FSKKBShipLightRigInput USKKBShipLightRigComponent::GatherInput(float DeltaTime) const
{
	FSKKBShipLightRigInput In;
	In.ShipCm = GetOwner()->GetActorLocation();
	In.CameraRotation = Camera ? Camera->GetComponentQuat() : GetOwner()->GetActorQuat();
	In.Dt = DeltaTime;
	for (const TPair<TWeakObjectPtr<AStar>, int32>& Entry : Stars)
	{
		if (const AStar* Star = Entry.Key.Get())
		{
			In.Stars.Add({Star->GetActorLocation(), Star->GetIlluminanceAt(In.ShipCm), Entry.Value});
		}
	}
	return In;
}

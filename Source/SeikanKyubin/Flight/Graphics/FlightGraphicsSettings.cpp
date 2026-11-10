#include "Flight/Graphics/FlightGraphicsSettings.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "RHIStats.h"

const FString UFlightGraphicsSettings::GraphicsSaveSlot = TEXT("SKKBGraphics");

namespace
{
	constexpr int32 GraphicsSaveUserIndex = 0;
	constexpr int32 GraphicsSaveVersion = 1;

	bool IsValidPreset(EFlightGraphicsPreset Value)
	{
		return static_cast<uint8>(Value) <= static_cast<uint8>(EFlightGraphicsPreset::High);
	}
}

void UFlightGraphicsSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!UGameplayStatics::DoesSaveGameExist(GraphicsSaveSlot, GraphicsSaveUserIndex))
	{
		return;
	}
	const UFlightGraphicsSettingsSave* Saved = Cast<UFlightGraphicsSettingsSave>(
		UGameplayStatics::LoadGameFromSlot(GraphicsSaveSlot, GraphicsSaveUserIndex));
	if (Saved && Saved->Version == GraphicsSaveVersion && IsValidPreset(Saved->Preset))
	{
		Preset = Saved->Preset;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Graphics settings could not be loaded; using Auto."));
	}
}

EFlightGraphicsPreset UFlightGraphicsSettings::ResolveAutoPreset(int64 VideoMemoryMB)
{
	if (VideoMemoryMB <= 0)
	{
		return EFlightGraphicsPreset::Medium;
	}
	if (VideoMemoryMB <= 4096)
	{
		return EFlightGraphicsPreset::Low;
	}
	return VideoMemoryMB >= 8192 ? EFlightGraphicsPreset::High : EFlightGraphicsPreset::Medium;
}

void UFlightGraphicsSettings::ReadDedicatedVideoMemory()
{
	if (GDynamicRHI)
	{
		FTextureMemoryStats Memory;
		RHIGetTextureMemoryStats(Memory);
		DedicatedVideoMemoryMB = Memory.DedicatedVideoMemory > 0
			? Memory.DedicatedVideoMemory / (1024ll * 1024ll) : -1;
	}
}

bool UFlightGraphicsSettings::EnsureApplied()
{
	if (bApplied)
	{
		return true;
	}
	ReadDedicatedVideoMemory();
	return ApplyPreset();
}

bool UFlightGraphicsSettings::SetPreset(EFlightGraphicsPreset NewPreset)
{
	if (!IsValidPreset(NewPreset))
	{
		return false;
	}
	Preset = NewPreset;
	ReadDedicatedVideoMemory();
	const bool bSucceeded = ApplyPreset();
	SavePreset();
	return bSucceeded;
}

bool UFlightGraphicsSettings::ApplyPreset()
{
	UGameUserSettings* Settings = GEngine && GEngine->IsInitialized() ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return false;
	}
	// Validate before assigning our tier: first-launch migration can otherwise reset the selection during Apply.
	Settings->ValidateSettings();
	EffectivePreset = Preset == EFlightGraphicsPreset::Auto ? ResolveAutoPreset(DedicatedVideoMemoryMB) : Preset;
	const int32 Quality = EffectivePreset == EFlightGraphicsPreset::Low ? 0
		: EffectivePreset == EFlightGraphicsPreset::High ? 2 : 1;
	Settings->SetOverallScalabilityLevel(Quality);
	// DefaultScalability.ini supplies modest mip bias and 768 / 1536 / 2048 MB pools for texture tiers 0 / 1 / 2.
	Settings->SetTextureQuality(Quality);
	// Keep useful temporal antialiasing/upscaling even on the low graphics tier.
	Settings->SetAntiAliasingQuality(2);
	Settings->SetGlobalIlluminationQuality(Quality);
	Settings->SetReflectionQuality(Quality);
	Settings->SetShadowQuality(Quality);
	Settings->SetResolutionScaleValueEx(Quality == 0 ? 75.f : Quality == 1 ? 85.f : 100.f);
	Settings->ApplyNonResolutionSettings();
	// Persist only our enum, never Scalability::SaveState: editor screenshot console overrides are transient.
	bApplied = true;
	UE_LOG(LogTemp, Log, TEXT("Graphics preset %d applied as tier %d (dedicated video memory: %lld MB)."),
		static_cast<int32>(Preset), Quality, DedicatedVideoMemoryMB);
	return true;
}

void UFlightGraphicsSettings::SavePreset() const
{
	UFlightGraphicsSettingsSave* Saved = Cast<UFlightGraphicsSettingsSave>(
		UGameplayStatics::CreateSaveGameObject(UFlightGraphicsSettingsSave::StaticClass()));
	if (!Saved)
	{
		UE_LOG(LogTemp, Warning, TEXT("Graphics settings could not be created for saving."));
		return;
	}
	Saved->Version = GraphicsSaveVersion;
	Saved->Preset = Preset;
	if (!UGameplayStatics::SaveGameToSlot(Saved, GraphicsSaveSlot, GraphicsSaveUserIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("Graphics settings could not be saved; the selection remains active this session."));
	}
}

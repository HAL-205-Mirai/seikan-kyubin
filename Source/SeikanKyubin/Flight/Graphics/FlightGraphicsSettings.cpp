#include "Flight/Graphics/FlightGraphicsSettings.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "RHIStats.h"

const FString UFlightGraphicsSettings::GraphicsSaveSlot = TEXT("SKKBGraphics");

namespace
{
	constexpr int32 GraphicsSaveUserIndex = 0;

	/** The saved tiers: the oldest version had the preset only. */
	constexpr int32 OldestReadableVersion = 1;

	/** What r.MotionBlurQuality gets when the blur is on; the scalability groups of the three tiers set at most this. */
	constexpr int32 MotionBlurOnQuality = 3;

	bool IsValidPreset(EFlightGraphicsPreset Value)
	{
		return static_cast<uint8>(Value) <= static_cast<uint8>(EFlightGraphicsPreset::High);
	}

	bool IsValidFrameLimit(int32 Value)
	{
		return Value == 0 || Value == 30 || Value == 60 || Value == 120;
	}
}

void UFlightGraphicsSettings::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	bPersistent = true;
	if (!UGameplayStatics::DoesSaveGameExist(GraphicsSaveSlot, GraphicsSaveUserIndex))
	{
		return;
	}
	const UFlightGraphicsSettingsSave* Saved = Cast<UFlightGraphicsSettingsSave>(
		UGameplayStatics::LoadGameFromSlot(GraphicsSaveSlot, GraphicsSaveUserIndex));
	if (!Saved)
	{
		UE_LOG(LogTemp, Warning, TEXT("Graphics settings could not be loaded; using the defaults."));
	}
	ReadFrom(Saved);
}

void UFlightGraphicsSettings::ReadFrom(const UFlightGraphicsSettingsSave* Saved)
{
	const bool bReadable = Saved && Saved->Version >= OldestReadableVersion && Saved->Version <= UFlightGraphicsSettingsSave::CurrentVersion;
	Preset = bReadable && IsValidPreset(Saved->Preset) ? Saved->Preset : EFlightGraphicsPreset::Auto;
	FrameLimit = bReadable && IsValidFrameLimit(Saved->FrameLimit) ? Saved->FrameLimit : DefaultFrameLimit;
	bVSync = bReadable ? Saved->bVSync : true;
	bMotionBlur = bReadable ? Saved->bMotionBlur : true;
}

void UFlightGraphicsSettings::WriteTo(UFlightGraphicsSettingsSave& Save) const
{
	Save.Version = UFlightGraphicsSettingsSave::CurrentVersion;
	Save.Preset = Preset;
	Save.FrameLimit = FrameLimit;
	Save.bVSync = bVSync;
	Save.bMotionBlur = bMotionBlur;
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
	if (!bPersistent)
	{
		return true;
	}
	ReadDedicatedVideoMemory();
	const bool bSucceeded = ApplyPreset();
	SaveSettings();
	return bSucceeded;
}

void UFlightGraphicsSettings::SetFrameLimit(int32 NewLimit)
{
	if (!IsValidFrameLimit(NewLimit))
	{
		return;
	}
	FrameLimit = NewLimit;
	ApplyDisplayChange();
	SaveSettings();
}

void UFlightGraphicsSettings::SetVSyncEnabled(bool bEnable)
{
	bVSync = bEnable;
	ApplyDisplayChange();
	SaveSettings();
}

void UFlightGraphicsSettings::SetMotionBlurEnabled(bool bEnable)
{
	bMotionBlur = bEnable;
	ApplyMotionBlur();
	SaveSettings();
}

void UFlightGraphicsSettings::ApplyDisplayChange() const
{
	UGameUserSettings* Settings = bPersistent && GEngine && GEngine->IsInitialized() ? GEngine->GetGameUserSettings() : nullptr;
	if (Settings)
	{
		ApplyDisplay(*Settings);
	}
}

void UFlightGraphicsSettings::ApplyDisplay(UGameUserSettings& Settings) const
{
	// In the editor the limit would throttle the editor itself; only the value changes there.
	if (!GIsEditor)
	{
		Settings.SetFrameRateLimit(static_cast<float>(FrameLimit));
		Settings.SetVSyncEnabled(bVSync);
	}
	Settings.ApplyNonResolutionSettings();
	// The apply sets r.MotionBlurQuality from the scalability group again.
	ApplyMotionBlur();
}

void UFlightGraphicsSettings::ApplyMotionBlur() const
{
	IConsoleVariable* Quality = bPersistent ? IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")) : nullptr;
	if (Quality)
	{
		const int32 Target = bMotionBlur ? FMath::Max(Quality->GetInt(), MotionBlurOnQuality) : 0;
		Quality->Set(Target, ECVF_SetByScalability);
	}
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
	ApplyDisplay(*Settings);
	// Persist only our own values, never Scalability::SaveState: editor screenshot console overrides are transient.
	bApplied = true;
	UE_LOG(LogTemp, Log, TEXT("Graphics preset %d applied as tier %d (dedicated video memory: %lld MB)."),
		static_cast<int32>(Preset), Quality, DedicatedVideoMemoryMB);
	return true;
}

void UFlightGraphicsSettings::SaveSettings() const
{
	if (!bPersistent)
	{
		return;
	}
	UFlightGraphicsSettingsSave* Saved = Cast<UFlightGraphicsSettingsSave>(
		UGameplayStatics::CreateSaveGameObject(UFlightGraphicsSettingsSave::StaticClass()));
	if (!Saved)
	{
		UE_LOG(LogTemp, Warning, TEXT("Graphics settings could not be created for saving."));
		return;
	}
	WriteTo(*Saved);
	if (!UGameplayStatics::SaveGameToSlot(Saved, GraphicsSaveSlot, GraphicsSaveUserIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("Graphics settings could not be saved; the selection remains active this session."));
	}
}

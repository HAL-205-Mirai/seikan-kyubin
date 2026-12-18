#include "Audio/SKKBSfx.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Kismet/GameplayStatics.h"
#include "ViewFlowDirector.h"

DEFINE_LOG_CATEGORY(LogSKKBSfx);

namespace
{
constexpr double DirectorSearchIntervalSeconds = 1.0;

TSet<FName>& WarnedIds()
{
	static TSet<FName> Ids;
	return Ids;
}

TMap<FName, uint64>& LastPlayedFrameById()
{
	static TMap<FName, uint64> Frames;
	return Frames;
}

int32 StartedSoundCount = 0;

bool IsGameplayViewTarget(const AViewFlowDirector* Director)
{
	return !Director || Director->GetTargetView() == USKKBSfxProfile::Get().GameplayView;
}

/** True when the Id was not warned about before. */
bool WarnOncePerId(FName Id)
{
	bool bAlreadyWarned = false;
	WarnedIds().Add(Id, &bAlreadyWarned);
	return !bAlreadyWarned;
}
}

FSKKBSfxRequested& SKKBSfx::OnRequested()
{
	static FSKKBSfxRequested Requested;
	return Requested;
}

bool SKKBSfx::IsInGameplayView(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	const ASKKBGameState* GameState = World->GetGameState<ASKKBGameState>();
	return IsGameplayViewTarget(GameState ? GameState->GetRunningFlowDirector() : nullptr);
}

bool SKKBSfx::IsInGameplayView(const UObject* WorldContext, FSKKBViewGateCache& Cache)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	if (!Cache.Director.IsValid() && World->GetTimeSeconds() >= Cache.NextSearchSeconds)
	{
		const ASKKBGameState* GameState = World->GetGameState<ASKKBGameState>();
		Cache.Director = GameState ? GameState->GetRunningFlowDirector() : nullptr;
		Cache.NextSearchSeconds = World->GetTimeSeconds() + DirectorSearchIntervalSeconds;
	}
	return IsGameplayViewTarget(Cache.Director.Get());
}

FName SKKBSfx::CargoTypeId(const FGameplayTag& CargoType, const TCHAR* Slot)
{
	const FString TagName = CargoType.GetTagName().ToString();
	int32 LastDot = INDEX_NONE;
	TagName.FindLastChar(TEXT('.'), LastDot);
	return FName(*FString::Printf(TEXT("CargoType.%s.%s"), *TagName.RightChop(LastDot + 1), Slot));
}

float SKKBSfx::LoopVolume(const FSKKBSfxLoop& Slot, float Drive)
{
	return Slot.Volume * FMath::Lerp(Slot.VolumeAtZero, 1.f, FMath::Clamp(Drive, 0.f, 1.f));
}

float SKKBSfx::LoopPitch(const FSKKBSfxLoop& Slot, float Drive)
{
	return FMath::Lerp(Slot.PitchAtZero, Slot.PitchAtOne, FMath::Clamp(Drive, 0.f, 1.f));
}

namespace
{
void StartLoopComponent(const UObject* WorldContext, const FSKKBSfxLoop& Slot, FName Id, FSKKBSfxLoopVoice& Voice, float Drive, USceneComponent* AttachTo)
{
	if (!Slot.Sound)
	{
		return;
	}
	if (!Slot.Sound->IsLooping())
	{
		if (WarnOncePerId(Id))
		{
			UE_LOG(LogSKKBSfx, Warning, TEXT("%s: %s does not loop and is not played in a loop slot"), *Id.ToString(), *Slot.Sound->GetName());
		}
		return;
	}
	// bAutoDestroy: the 2D component is destroyed when its fade-out ends; an attached one gets the flag when it stops.
	UAudioComponent* Component = AttachTo
		? UGameplayStatics::SpawnSoundAttached(Slot.Sound, AttachTo, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
			  SKKBSfx::LoopVolume(Slot, Drive), SKKBSfx::LoopPitch(Slot, Drive), 0.f, USKKBSfxProfile::Get().Attenuation3D, nullptr, false)
		: UGameplayStatics::CreateSound2D(WorldContext, Slot.Sound, SKKBSfx::LoopVolume(Slot, Drive), SKKBSfx::LoopPitch(Slot, Drive), 0.f, nullptr, false, true);
	if (!Component)
	{
		return;
	}
	// Not a UI sound, so the engine pauses it with the game. The fade level is 1; the drive uses the multipliers.
	Component->SetUISound(false);
	Component->FadeIn(Slot.FadeSeconds, 1.f);
	Voice.Component = Component;
}

void StopLoopComponent(const FSKKBSfxLoop& Slot, FSKKBSfxLoopVoice& Voice)
{
	if (UAudioComponent* Component = Voice.Component)
	{
		Component->bAutoDestroy = true;
		if (Slot.FadeSeconds > 0.f)
		{
			Component->FadeOut(Slot.FadeSeconds, 0.f);
		}
		else
		{
			Component->Stop();
		}
	}
	Voice.Component = nullptr;
}

void ApplyDrive(const FSKKBSfxLoop& Slot, const FSKKBSfxLoopVoice& Voice, float Drive)
{
	if (UAudioComponent* Component = Voice.Component)
	{
		const float Volume = SKKBSfx::LoopVolume(Slot, Drive);
		const float Pitch = SKKBSfx::LoopPitch(Slot, Drive);
		if (!FMath::IsNearlyEqual(Component->VolumeMultiplier, Volume))
		{
			Component->SetVolumeMultiplier(Volume);
		}
		if (!FMath::IsNearlyEqual(Component->PitchMultiplier, Pitch))
		{
			Component->SetPitchMultiplier(Pitch);
		}
	}
}
}

namespace
{
void ApplyLoop(const UObject* WorldContext, const FSKKBSfxLoop& Slot, FName Id, FSKKBSfxLoopVoice& Voice, bool bOn, float Drive, USceneComponent* AttachTo)
{
	if (bOn == Voice.bOn)
	{
		if (bOn)
		{
			ApplyDrive(Slot, Voice, Drive);
		}
		return;
	}
	Voice.bOn = bOn;
	if (bOn)
	{
		StartLoopComponent(WorldContext, Slot, Id, Voice, Drive, AttachTo);
	}
	else
	{
		StopLoopComponent(Slot, Voice);
	}
}
}

void SKKBSfx::AnnounceLoopSet(const FSKKBSfxLoop& Slot, FName Id, bool bOn, int32 SourceCount)
{
	if (bOn)
	{
		const FString Sources = SourceCount > 0 ? FString::Printf(TEXT(" (%d sources)"), SourceCount) : FString();
		UE_LOG(LogSKKBSfx, Verbose, TEXT("%s on: %s%s"), *Id.ToString(), Slot.Sound ? *Slot.Sound->GetName() : TEXT("(empty)"), *Sources);
	}
	else
	{
		UE_LOG(LogSKKBSfx, Verbose, TEXT("%s off"), *Id.ToString());
	}
	OnRequested().Broadcast(FName(*FString::Printf(TEXT("%s %s"), *Id.ToString(), bOn ? TEXT("on") : TEXT("off"))));
}

void SKKBSfx::SetLoop(const UObject* WorldContext, const FSKKBSfxLoop& Slot, FName Id, FSKKBSfxLoopVoice& Voice, bool bOn, float Drive)
{
	if (bOn != Voice.bOn)
	{
		AnnounceLoopSet(Slot, Id, bOn, 0);
	}
	ApplyLoop(WorldContext, Slot, Id, Voice, bOn, Drive, nullptr);
}

void SKKBSfx::SetLoopAttached(const UObject* WorldContext, const FSKKBSfxLoop& Slot, FName Id, FSKKBSfxLoopVoice& Voice, USceneComponent* AttachTo, bool bOn)
{
	ApplyLoop(WorldContext, Slot, Id, Voice, bOn && AttachTo, 1.f, AttachTo);
}

void SKKBSfx::StopLoop(FName Id, FSKKBSfxLoopVoice& Voice)
{
	if (Voice.bOn)
	{
		AnnounceLoopSet(FSKKBSfxLoop(), Id, false, 0);
	}
	StopLoopAttached(Voice);
}

void SKKBSfx::StopLoopAttached(FSKKBSfxLoopVoice& Voice)
{
	static const FSKKBSfxLoop NoFade = []()
	{
		FSKKBSfxLoop Slot;
		Slot.FadeSeconds = 0.f;
		return Slot;
	}();
	Voice.bOn = false;
	StopLoopComponent(NoFade, Voice);
}

void SKKBSfx::Play(const UObject* WorldContext, const FSKKBSfx& Slot, FName Id, const TOptional<FVector>& Location, float PitchMultiplier, bool bUISound)
{
	if (!IsInGameplayView(WorldContext))
	{
		return;
	}
	UE_LOG(LogSKKBSfx, Verbose, TEXT("%s: %s"), *Id.ToString(), Slot.Sound ? *Slot.Sound->GetName() : TEXT("(empty)"));
	OnRequested().Broadcast(Id);

	if (!Slot.Sound)
	{
		return;
	}
	if (Slot.Sound->IsLooping())
	{
		if (WarnOncePerId(Id))
		{
			UE_LOG(LogSKKBSfx, Warning, TEXT("%s: %s loops and is not played in a one-shot slot"), *Id.ToString(), *Slot.Sound->GetName());
		}
		return;
	}

	uint64& LastPlayedFrame = LastPlayedFrameById().FindOrAdd(Id, MAX_uint64);
	if (LastPlayedFrame == GFrameCounter)
	{
		return;
	}
	LastPlayedFrame = GFrameCounter;
	++StartedSoundCount;
	PitchMultiplier = Slot.PlaybackPitch(PitchMultiplier);

	if (Location.IsSet())
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Slot.Sound, Location.GetValue(), FRotator::ZeroRotator, Slot.Volume,
			PitchMultiplier, 0.f, USKKBSfxProfile::Get().Attenuation3D);
	}
	else
	{
		UGameplayStatics::PlaySound2D(WorldContext, Slot.Sound, Slot.Volume, PitchMultiplier, 0.f, nullptr, nullptr, bUISound);
	}
}

#if WITH_DEV_AUTOMATION_TESTS
void SKKBSfx::ResetWarnedIdsForTest()
{
	WarnedIds().Reset();
	LastPlayedFrameById().Reset();
	StartedSoundCount = 0;
}

int32 SKKBSfx::StartedSoundCountForTest()
{
	return StartedSoundCount;
}
#endif

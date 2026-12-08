#include "Audio/SKKBBgmComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "ViewFlowDirector.h"

DEFINE_LOG_CATEGORY_STATIC(LogSKKBBgm, Log, All);

namespace
{
float StartFadeSeconds(const FSKKBBgmTrack& Track)
{
	return Track.bFade ? Track.FadeSeconds : 0.f;
}
}

USKKBBgmComponent::USKKBBgmComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void USKKBBgmComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const ASKKBGameState* GameState = Cast<ASKKBGameState>(GetOwner()))
	{
		FlowDirector = GameState->GetRunningFlowDirector();
	}
	if (!FlowDirector.IsValid())
	{
		SetView(USKKBBgmProfile::Get().ViewWithoutFlow);
	}
}

void USKKBBgmComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (const AViewFlowDirector* Director = FlowDirector.Get())
	{
		const FName TargetView = Director->GetTargetView();
		if (TargetView != CurrentView)
		{
			SetView(TargetView);
		}
	}
	SetGamePaused(GetWorld()->IsPaused());
}

void USKKBBgmComponent::SetView(FName View)
{
	const USKKBBgmProfile& Profile = USKKBBgmProfile::Get();
	const FSKKBBgmTrack* FoundTrack = Profile.ViewMusic.Find(View);
	const FSKKBBgmTrack NewTrack = FoundTrack ? *FoundTrack : FSKKBBgmTrack();
	const bool bViewChanged = View != CurrentView;
	CurrentView = View;

	if (NewTrack.Sound != ViewTrack.Sound)
	{
		EndLayer(ViewLayer, ViewTrack);
		ViewTrack = NewTrack;
		UE_LOG(LogSKKBBgm, Verbose, TEXT("%s -> %s"), *View.ToString(), *GetNameSafe(ViewTrack.Sound));
		if (ViewTrack.Sound)
		{
			ViewLayer = StartLayer(ViewTrack, bPauseMusicActive ? 0.f : Profile.Volume, StartFadeSeconds(ViewTrack));
		}
	}
	else
	{
		ViewTrack = NewTrack;
	}

	if (bViewChanged && ViewLayer)
	{
		ViewLayer->SetStringParameter(TEXT("View"), View.ToString());
	}
}

void USKKBBgmComponent::SetGamePaused(bool bPaused)
{
	if (bPaused == bGamePaused)
	{
		return;
	}
	bGamePaused = bPaused;

	const USKKBBgmProfile& Profile = USKKBBgmProfile::Get();
	if (!Profile.bSwitchToPauseMusic)
	{
		return;
	}
	bPauseMusicActive = bPaused;
	UE_LOG(LogSKKBBgm, Verbose, TEXT("pause music %s"), bPaused ? TEXT("on") : TEXT("off"));

	if (bPaused)
	{
		FadeViewLayerTo(0.f);
		if (Profile.PauseMusic.Sound)
		{
			PauseLayer = StartLayer(Profile.PauseMusic, Profile.Volume, StartFadeSeconds(Profile.PauseMusic));
		}
	}
	else
	{
		EndLayer(PauseLayer, Profile.PauseMusic);
		FadeViewLayerTo(Profile.Volume);
	}
}

UAudioComponent* USKKBBgmComponent::StartLayer(const FSKKBBgmTrack& Track, float VolumeLevel, float FadeInSeconds)
{
	// Without a world there is no audio device; the decisions stay in the plain state.
	if (!GetWorld())
	{
		return nullptr;
	}
	UAudioComponent* Layer = UGameplayStatics::CreateSound2D(this, Track.Sound);
	if (Layer)
	{
		Layer->OnAudioPlaybackPercentNative.AddUObject(this, &USKKBBgmComponent::HandlePlaybackPercent);
		// FadeIn and AdjustVolume set the same fade level, so every volume change goes through it.
		Layer->FadeIn(FadeInSeconds, VolumeLevel);
	}
	return Layer;
}

void USKKBBgmComponent::HandlePlaybackPercent(const UAudioComponent* Layer, const USoundWave* Wave, float PlaybackPercent)
{
	const bool bIsViewLayer = Layer == ViewLayer;
	if (!Wave || (!bIsViewLayer && Layer != PauseLayer))
	{
		return;
	}
	const USKKBBgmProfile& Profile = USKKBBgmProfile::Get();
	const FSKKBBgmTrack& Track = bIsViewLayer ? ViewTrack : Profile.PauseMusic;
	// A source that is still starting reports the percent of the pooled source's last sound (FMixerSource::GetPlaybackPercent),
	// so a layer starts its next pass only after it reported a percent before the overlap.
	TWeakObjectPtr<const UAudioComponent>& LayerSeenBeforeOverlap = bIsViewLayer ? ViewLayerSeenBeforeOverlap : PauseLayerSeenBeforeOverlap;
	if (!Track.ShouldStartNextPass(PlaybackPercent, Wave->Duration))
	{
		LayerSeenBeforeOverlap = Layer;
		return;
	}
	if (LayerSeenBeforeOverlap != Layer)
	{
		return;
	}

	const float CrossfadeSeconds = Track.CrossfadeSecondsFor(Wave->Duration);
	UE_LOG(LogSKKBBgm, Verbose, TEXT("next pass of %s, crossfade %.1f s"), *GetNameSafe(Track.Sound), CrossfadeSeconds);
	TObjectPtr<UAudioComponent>& Current = bIsViewLayer ? ViewLayer : PauseLayer;
	Current->FadeOut(CrossfadeSeconds, 0.f);
	Current = StartLayer(Track, bIsViewLayer && bPauseMusicActive ? 0.f : Profile.Volume, CrossfadeSeconds);
	if (bIsViewLayer && Current)
	{
		Current->SetStringParameter(TEXT("View"), CurrentView.ToString());
	}
}

void USKKBBgmComponent::EndLayer(TObjectPtr<UAudioComponent>& Layer, const FSKKBBgmTrack& Track)
{
	if (Layer)
	{
		if (Track.bFade && Track.FadeSeconds > 0.f)
		{
			Layer->FadeOut(Track.FadeSeconds, 0.f);
		}
		else
		{
			Layer->Stop();
		}
	}
	Layer = nullptr;
}

void USKKBBgmComponent::FadeViewLayerTo(float VolumeLevel)
{
	if (ViewLayer)
	{
		ViewLayer->AdjustVolume(ViewTrack.bFade ? ViewTrack.FadeSeconds : 0.f, VolumeLevel);
	}
}

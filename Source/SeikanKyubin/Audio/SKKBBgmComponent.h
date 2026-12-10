#pragma once

#include "CoreMinimal.h"
#include "Audio/SKKBBgmProfile.h"
#include "Components/ActorComponent.h"
#include "SKKBBgmComponent.generated.h"

class AViewFlowDirector;
class UAudioComponent;
class USoundWave;

/** Plays the music of the current view, and the pause music while the game is paused. */
UCLASS()
class SEIKANKYUBIN_API USKKBBgmComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBBgmComponent();

	void SetView(FName View);
	void SetGamePaused(bool bPaused);

	/** The sound the view layer should play now; null = silence. It stays set while the pause music is active. */
	USoundBase* GetViewMusic() const { return ViewTrack.Sound; }

	/** The game is paused and the profile switches to the pause music. */
	bool IsPauseMusicActive() const { return bPauseMusicActive; }

	/** Pauses the view layer once its fade toward silence has run; TickComponent calls it with the frame time. */
	void AdvancePauseFade(float DeltaSeconds);

	UAudioComponent* GetViewLayer() const { return ViewLayer; }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UAudioComponent* StartLayer(const FSKKBBgmTrack& Track, float VolumeLevel, float FadeInSeconds);
	UAudioComponent* StartViewLayer(float FadeInSeconds);
	void HandlePlaybackPercent(const UAudioComponent* Layer, const USoundWave* Wave, float PlaybackPercent);
	void EndLayer(TObjectPtr<UAudioComponent>& Layer, const FSKKBBgmTrack& Track);
	void FadeViewLayerTo(float VolumeLevel);

	UPROPERTY(Transient) TObjectPtr<UAudioComponent> ViewLayer;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> PauseLayer;
	UPROPERTY(Transient) FSKKBBgmTrack ViewTrack;

	TWeakObjectPtr<const UAudioComponent> ViewLayerSeenBeforeOverlap;
	TWeakObjectPtr<const UAudioComponent> PauseLayerSeenBeforeOverlap;

	FName CurrentView;
	bool bGamePaused = false;
	bool bPauseMusicActive = false;
	TOptional<float> ViewLayerPausesInS;
	TWeakObjectPtr<AViewFlowDirector> FlowDirector;
};

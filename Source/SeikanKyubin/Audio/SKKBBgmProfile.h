#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Sound/SoundBase.h"
#include "SKKBBgmProfile.generated.h"

class USoundClass;

UENUM(BlueprintType)
enum class ESKKBBgmLoop : uint8
{
	/** The sound loops by itself; a sound that does not loop plays once. */
	Seamless,
	/** The next pass fades in over the end of the current one; the sound may loop or not. */
	Crossfade
};

/** One looping music track and how it starts and ends. An empty Sound means silence. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBBgmTrack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Track") TObjectPtr<USoundBase> Sound;
	/** Off = the track starts and stops at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Track", meta=(DisplayName="Fade")) bool bFade = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Track", meta=(EditCondition="bFade", ClampMin="0", Units="s")) float FadeSeconds = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Track") ESKKBBgmLoop Loop = ESKKBBgmLoop::Seamless;
	/** At most half of the sound's length is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Track", meta=(EditCondition="Loop == ESKKBBgmLoop::Crossfade", ClampMin="0", Units="s")) float LoopCrossfadeSeconds = 2.f;

	/** Length of the overlap between two passes of a sound of DurationSeconds; 0 without a crossfade loop. */
	float CrossfadeSecondsFor(float DurationSeconds) const;

	/** True once a crossfade loop has only its overlap left at PlaybackPercent (0..1). */
	bool ShouldStartNextPass(float PlaybackPercent, float DurationSeconds) const;
};

/** The background music of each view and of the pause. A view that is not in the map plays silence. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBBgmProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music", meta=(ClampMin="0")) float Volume = 1.f;

	/** The sound class that the music volume setting drives; every sound of this profile belongs to it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music") TObjectPtr<USoundClass> SoundClass;

	/** Off = the view's track keeps playing while the game is paused. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pause", meta=(DisplayName="Switch To Pause Music")) bool bSwitchToPauseMusic = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Pause") FSKKBBgmTrack PauseMusic;

	/** View name of the flow asset -> track. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music") TMap<FName, FSKKBBgmTrack> ViewMusic;

	/** The view whose track plays when no view flow runs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Music") FName ViewWithoutFlow = TEXT("gameplay");

	/** The profile of the project settings; without one, the defaults of this class (silence). */
	static const USKKBBgmProfile& Get();
};

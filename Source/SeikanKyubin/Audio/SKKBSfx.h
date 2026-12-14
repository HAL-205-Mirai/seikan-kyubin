#pragma once

#include "CoreMinimal.h"
#include "Audio/SKKBSfxProfile.h"
#include "SKKBSfx.generated.h"

class AViewFlowDirector;
class UAudioComponent;
class USceneComponent;

DECLARE_LOG_CATEGORY_EXTERN(LogSKKBSfx, Log, All);

/** Id is "<Group>.<Slot>" for a one-shot, for example "Ship.AfterburnerOn"; a loop change is "<Group>.<Slot> on" or "<Group>.<Slot> off". */
DECLARE_MULTICAST_DELEGATE_OneParam(FSKKBSfxRequested, FName /*Id*/);

/** The state of one loop, held by the caller. The component exists only while the loop is on and has a sound. */
USTRUCT()
struct SEIKANKYUBIN_API FSKKBSfxLoopVoice
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Component;

	bool bOn = false;
};

/** Lets a per-frame caller find the view flow director once instead of every frame. */
struct FSKKBViewGateCache
{
	TWeakObjectPtr<AViewFlowDirector> Director;
	double NextSearchSeconds = 0.0;
};

/** "<Group>.<Slot>" from the profile's member names; a renamed or missing member fails the build. */
#define SKKB_SFX_ID(Group, Slot) \
	((void)GET_MEMBER_NAME_CHECKED(USKKBSfxProfile, Group), \
	 (void)GET_MEMBER_NAME_CHECKED(decltype(USKKBSfxProfile::Group), Slot), \
	 FName(TEXT(#Group) TEXT(".") TEXT(#Slot)))

#define SKKB_SFX_PLAY(WorldContext, Profile, Group, Slot) \
	SKKBSfx::Play(WorldContext, (Profile).Group.Slot, SKKB_SFX_ID(Group, Slot))

#define SKKB_SFX_PLAY_AT(WorldContext, Profile, Group, Slot, Location) \
	SKKBSfx::Play(WorldContext, (Profile).Group.Slot, SKKB_SFX_ID(Group, Slot), Location)

#define SKKB_SFX_PLAY_PITCH(WorldContext, Profile, Group, Slot, Pitch) \
	SKKBSfx::Play(WorldContext, (Profile).Group.Slot, SKKB_SFX_ID(Group, Slot), TOptional<FVector>(), Pitch)

#define SKKB_SFX_PLAY_UI(WorldContext, Profile, Group, Slot) \
	SKKBSfx::Play(WorldContext, (Profile).Group.Slot, SKKB_SFX_ID(Group, Slot), TOptional<FVector>(), 1.f, true)

#define SKKB_SFX_LOOP(WorldContext, Profile, Group, Slot, Voice, bOn, Drive) \
	SKKBSfx::SetLoop(WorldContext, (Profile).Group.Slot, SKKB_SFX_ID(Group, Slot), Voice, bOn, Drive)

/** "CargoType.<type>.<Slot>" from the cargo type sfx's member names; a renamed or missing member fails the build. */
#define SKKB_SFX_TYPE_ID(CargoType, Slot) \
	SKKBSfx::CargoTypeId(CargoType, ((void)GET_MEMBER_NAME_CHECKED(FSKKBCargoTypeSfx, Slot), TEXT(#Slot)))

#define SKKB_SFX_TYPE_PLAY(WorldContext, Entry, CargoType, Slot) \
	SKKBSfx::Play(WorldContext, (Entry).Slot, SKKB_SFX_TYPE_ID(CargoType, Slot))

#define SKKB_SFX_TYPE_PLAY_AT(WorldContext, Entry, CargoType, Slot, Location) \
	SKKBSfx::Play(WorldContext, (Entry).Slot, SKKB_SFX_TYPE_ID(CargoType, Slot), Location)

#define SKKB_SFX_TYPE_LOOP(WorldContext, Entry, CargoType, Slot, Voice, bOn) \
	SKKBSfx::SetLoop(WorldContext, (Entry).Slot, SKKB_SFX_TYPE_ID(CargoType, Slot), Voice, bOn)

namespace SKKBSfx
{
/** "CargoType.<last element of the tag>.<Slot>", for example "CargoType.Frozen.Pickup". */
SEIKANKYUBIN_API FName CargoTypeId(const FGameplayTag& CargoType, const TCHAR* Slot);

/** Fires for every one-shot that passes the view gate and for every loop change, also when the slot is empty. */
SEIKANKYUBIN_API FSKKBSfxRequested& OnRequested();

/** True while the view flow's target view is the profile's gameplay view, or when no view flow runs. */
SEIKANKYUBIN_API bool IsInGameplayView(const UObject* WorldContext);

/** Same as above, finding the flow director through the cache: at most one actor search per second while none runs. */
SEIKANKYUBIN_API bool IsInGameplayView(const UObject* WorldContext, FSKKBViewGateCache& Cache);

/** Volume multiplier and pitch of a loop at a drive value of 0..1. */
SEIKANKYUBIN_API float LoopVolume(const FSKKBSfxLoop& Slot, float Drive);
SEIKANKYUBIN_API float LoopPitch(const FSKKBSfxLoop& Slot, float Drive);

/**
 * Switches a loop on or off; only a change is logged and broadcast. While on, every call applies Drive (0..1).
 * It does not check the view gate: the caller passes bOn already gated. Never fails the caller.
 */
SEIKANKYUBIN_API void SetLoop(const UObject* WorldContext, const FSKKBSfxLoop& Slot, FName Id, FSKKBSfxLoopVoice& Voice, bool bOn, float Drive = 1.f);

/**
 * One source of a 3D loop: switches the voice's sound attached to AttachTo, with the profile's attenuation. It logs and
 * broadcasts nothing; the caller announces the change of the whole set with AnnounceLoopSet. A null AttachTo is off.
 */
SEIKANKYUBIN_API void SetLoopAttached(const UObject* WorldContext, const FSKKBSfxLoop& Slot, FName Id, FSKKBSfxLoopVoice& Voice, USceneComponent* AttachTo, bool bOn);

/**
 * Stops a loop at once without its slot, for EndPlay: the engine can run EndPlay inside garbage collection, where reading
 * the profile would load it and assert. Logs and broadcasts the change only when the loop was on.
 */
SEIKANKYUBIN_API void StopLoop(FName Id, FSKKBSfxLoopVoice& Voice);

/** StopLoop for one source of a 3D loop; like SetLoopAttached it logs and broadcasts nothing. */
SEIKANKYUBIN_API void StopLoopAttached(FSKKBSfxLoopVoice& Voice);

/** Logs and broadcasts the change of a loop's set: its first source on or its last source off. A SourceCount of 0 omits the count. */
SEIKANKYUBIN_API void AnnounceLoopSet(const FSKKBSfxLoop& Slot, FName Id, bool bOn, int32 SourceCount);

/**
 * Requests one sound: 2D without a Location, else 3D at it with the profile's attenuation. The same Id starts at most one sound per frame.
 * A 2D sound with bUISound plays while the game is paused. Never fails the caller.
 */
SEIKANKYUBIN_API void Play(const UObject* WorldContext, const FSKKBSfx& Slot, FName Id, const TOptional<FVector>& Location = {}, float PitchMultiplier = 1.f, bool bUISound = false);

#if WITH_DEV_AUTOMATION_TESTS
/** Forgets which Ids already warned and which Ids played this frame. */
SEIKANKYUBIN_API void ResetWarnedIdsForTest();

/** Number of times Play went on to start a sound since the last reset. */
SEIKANKYUBIN_API int32 StartedSoundCountForTest();
#endif
}

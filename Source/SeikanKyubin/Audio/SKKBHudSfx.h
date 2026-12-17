#pragma once

#include "CoreMinimal.h"

struct FSKKBSfx;
class USKKBSfxProfile;

/** A sound the HUD asks for; one value per slot of the SFX profile's Hud group. */
enum class EHudSound : uint8
{
	RoundIntroTitleSlamStart,
	RoundIntroTitleSlamLand,
	RoundEndTitleSlamStart,
	RoundEndTitleSlamLand,
	SettleGhostLand,
	ToastShow,
	RoundEndCardLand,
	RoundEndStampLand,
};

/** The slot that supplies a HUD sound, and the Id its request carries. */
struct FSKKBHudSfxSlot
{
	const FSKKBSfx& Slot;
	FName Id;
};

namespace SKKBHudSfx
{
	/** An empty slot gives the more general slot's sound; the Id stays the one of Sound's own slot. */
	SEIKANKYUBIN_API FSKKBHudSfxSlot FindSlot(const USKKBSfxProfile& Profile, EHudSound Sound);

	/** Requests Sound's slot of the settings' SFX profile through SKKBSfx::Play. */
	SEIKANKYUBIN_API void Play(const UObject* WorldContext, EHudSound Sound);
}

#include "Audio/SKKBHudSfx.h"

#include "Audio/SKKBSfx.h"
#include "Audio/SKKBSfxProfile.h"

FSKKBHudSfxSlot SKKBHudSfx::FindSlot(const USKKBSfxProfile& Profile, EHudSound Sound)
{
	const FSKKBHudSfx& Hud = Profile.Hud;
	const FSKKBSfx* Own = nullptr;
	const FSKKBSfx* Fallback = nullptr;
	FName Id;

	switch (Sound)
	{
	case EHudSound::RoundIntroTitleSlamStart:
		Own = &Hud.RoundIntroTitleSlamStart;
		Id = SKKB_SFX_ID(Hud, RoundIntroTitleSlamStart);
		Fallback = &Hud.SlamStart;
		break;
	case EHudSound::RoundIntroTitleSlamLand:
		Own = &Hud.RoundIntroTitleSlamLand;
		Id = SKKB_SFX_ID(Hud, RoundIntroTitleSlamLand);
		Fallback = &Hud.SlamLand;
		break;
	case EHudSound::RoundEndTitleSlamStart:
		Own = &Hud.RoundEndTitleSlamStart;
		Id = SKKB_SFX_ID(Hud, RoundEndTitleSlamStart);
		Fallback = &Hud.SlamStart;
		break;
	case EHudSound::RoundEndTitleSlamLand:
		Own = &Hud.RoundEndTitleSlamLand;
		Id = SKKB_SFX_ID(Hud, RoundEndTitleSlamLand);
		Fallback = &Hud.SlamLand;
		break;
	case EHudSound::SettleGhostLand:
		Own = &Hud.SettleGhostLand;
		Id = SKKB_SFX_ID(Hud, SettleGhostLand);
		break;
	case EHudSound::RoundEndCardLand:
		Own = &Hud.RoundEndCardLand;
		Id = SKKB_SFX_ID(Hud, RoundEndCardLand);
		break;
	case EHudSound::RoundEndStampLand:
		Own = &Hud.RoundEndStampLand;
		Id = SKKB_SFX_ID(Hud, RoundEndStampLand);
		break;
	case EHudSound::ToastShow:
		Own = &Hud.ToastShow;
		Id = SKKB_SFX_ID(Hud, ToastShow);
		break;
	}

	if (!Own)
	{
		static const FSKKBSfx NoSound;
		return {NoSound, NAME_None};
	}
	if (Own->Sound)
	{
		return {*Own, Id};
	}
	if (Fallback && Fallback->Sound)
	{
		return {*Fallback, Id};
	}
	return {*Own, Id};
}

void SKKBHudSfx::Play(const UObject* WorldContext, EHudSound Sound)
{
	const FSKKBHudSfxSlot Found = FindSlot(USKKBSfxProfile::Get(), Sound);
	SKKBSfx::Play(WorldContext, Found.Slot, Found.Id);
}

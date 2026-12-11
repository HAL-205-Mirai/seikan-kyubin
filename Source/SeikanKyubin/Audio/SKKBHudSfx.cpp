#include "Audio/SKKBHudSfx.h"

#include "Audio/SKKBSfx.h"
#include "Audio/SKKBSfxProfile.h"

FSKKBHudSfxSlot SKKBHudSfx::FindSlot(const USKKBSfxProfile& Profile, EHudSound Sound)
{
	const FSKKBHudSfx& Hud = Profile.Hud;
	const FSKKBSfx* Own = nullptr;
	const FSKKBSfx* Fallbacks[2] = {nullptr, nullptr};
	FName Id;

	switch (Sound)
	{
	case EHudSound::RoundIntroTitleSlamStart:
		Own = &Hud.RoundIntroTitleSlamStart;
		Id = SKKB_SFX_ID(Hud, RoundIntroTitleSlamStart);
		Fallbacks[0] = &Hud.SlamStart;
		break;
	case EHudSound::RoundIntroTitleSlamLand:
		Own = &Hud.RoundIntroTitleSlamLand;
		Id = SKKB_SFX_ID(Hud, RoundIntroTitleSlamLand);
		Fallbacks[0] = &Hud.SlamLand;
		break;
	case EHudSound::RoundEndTitleSlamStart:
		Own = &Hud.RoundEndTitleSlamStart;
		Id = SKKB_SFX_ID(Hud, RoundEndTitleSlamStart);
		Fallbacks[0] = &Hud.SlamStart;
		break;
	case EHudSound::RoundEndTitleSlamLand:
		Own = &Hud.RoundEndTitleSlamLand;
		Id = SKKB_SFX_ID(Hud, RoundEndTitleSlamLand);
		Fallbacks[0] = &Hud.SlamLand;
		break;
	case EHudSound::BannerSlamStart:
		Own = &Hud.BannerSlamStart;
		Id = SKKB_SFX_ID(Hud, BannerSlamStart);
		Fallbacks[0] = &Hud.SlamStart;
		break;
	case EHudSound::BannerSlamLand:
		Own = &Hud.BannerSlamLand;
		Id = SKKB_SFX_ID(Hud, BannerSlamLand);
		Fallbacks[0] = &Hud.SlamLand;
		break;
	case EHudSound::PerfectDeliveryBannerSlamStart:
		Own = &Hud.PerfectDeliveryBannerSlamStart;
		Id = SKKB_SFX_ID(Hud, PerfectDeliveryBannerSlamStart);
		Fallbacks[0] = &Hud.BannerSlamStart;
		Fallbacks[1] = &Hud.SlamStart;
		break;
	case EHudSound::PerfectDeliveryBannerSlamLand:
		Own = &Hud.PerfectDeliveryBannerSlamLand;
		Id = SKKB_SFX_ID(Hud, PerfectDeliveryBannerSlamLand);
		Fallbacks[0] = &Hud.BannerSlamLand;
		Fallbacks[1] = &Hud.SlamLand;
		break;
	case EHudSound::SettleGhostLand:
		Own = &Hud.SettleGhostLand;
		Id = SKKB_SFX_ID(Hud, SettleGhostLand);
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
	for (const FSKKBSfx* Fallback : Fallbacks)
	{
		if (Fallback && Fallback->Sound)
		{
			return {*Fallback, Id};
		}
	}
	return {*Own, Id};
}

void SKKBHudSfx::Play(const UObject* WorldContext, EHudSound Sound)
{
	const FSKKBHudSfxSlot Found = FindSlot(USKKBSfxProfile::Get(), Sound);
	SKKBSfx::Play(WorldContext, Found.Slot, Found.Id);
}

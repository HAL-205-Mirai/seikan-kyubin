#include "UI/Hud/SKKBHudCargoRowWidget.h"
#include "Audio/SKKBSfx.h"

#include "Components/PanelWidget.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Progression/SKKBProgressionComponent.h"
#include "UI/Hud/SKKBHudSideSlotWidget.h"

FSKKBHudWaitingSlot USKKBHudCargoRowWidget::GetWaitingSlot() const
{
	for (int32 Index = 0; Index < Lights.Num() && Index < Slots->GetChildrenCount(); ++Index)
	{
		if (Lights[Index].IsWaitingForFlash())
		{
			return { Cast<USKKBHudSideSlotWidget>(Slots->GetChildAt(Index)), FlashDelayS(CargoSlots[Index]) };
		}
	}
	return {};
}

float USKKBHudCargoRowWidget::FlashDelayS(const FSKKBHudCargoSlot& Entry) const
{
	return SKKBHudRewardLight::FlashDelayS(GetWorld(), [&Entry](const FPlanetReward& Reward)
	{
		return Reward.Content == EPlanetRewardContent::Unlock && Entry.Cargos.Contains(Reward.Cargo);
	});
}

void USKKBHudCargoRowWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(this);
	if (!Progression)
	{
		return;
	}
	const bool bFirstTick = WasUnlocked.Num() != CargoSlots.Num();
	if (bFirstTick)
	{
		WasUnlocked.Init(false, CargoSlots.Num());
		Lights.Init(FSKKBHudRewardLight(), CargoSlots.Num());
	}
	const float DeltaS = SKKBHudRewardLight::WorldDeltaS(GetWorld());
	for (int32 Index = 0; Index < CargoSlots.Num() && Index < Slots->GetChildrenCount(); ++Index)
	{
		USKKBHudSideSlotWidget* SideSlot = Cast<USKKBHudSideSlotWidget>(Slots->GetChildAt(Index));
		if (!SideSlot)
		{
			continue;
		}
		const FSKKBHudCargoSlot& Entry = CargoSlots[Index];
		const bool bUnlocked = Entry.Cargos.ContainsByPredicate([Progression](const UCargoTypeDefinition* Cargo) { return Progression->IsUnlocked(Cargo); });
		FSKKBHudRewardLight& EntryLight = Lights[Index];
		if (bUnlocked && !WasUnlocked[Index] && !bFirstTick)
		{
			EntryLight.Start();
		}
		else if (!bUnlocked)
		{
			EntryLight = FSKKBHudRewardLight();
		}
		WasUnlocked[Index] = bUnlocked;
		if (EntryLight.Advance(DeltaS, FlashDelayS(Entry), Light))
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Reward, Unlock);
		}

		const FSKKBHudRewardLightLook Look = EntryLight.GetLook(Light);
		SideSlot->Show(Entry.Icon, {}, bUnlocked ? FMath::Max(1.f - Look.FadeIn, Look.Ink) : 1.f);
		SideSlot->SetRenderScale(FVector2D(Look.Scale));
		SideSlot->ShowLight(Look);
	}
}

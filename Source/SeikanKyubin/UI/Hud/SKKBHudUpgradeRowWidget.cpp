#include "UI/Hud/SKKBHudUpgradeRowWidget.h"
#include "Audio/SKKBSfx.h"

#include "Components/PanelWidget.h"
#include "Progression/SKKBProgressionComponent.h"
#include "UI/Hud/SKKBHudSideSlotWidget.h"

TArray<EShipUpgrade> SKKBHudUpgradeRow::SlotOrder(TConstArrayView<EShipUpgrade> GainOrder, TConstArrayView<EShipUpgrade> RestOrder)
{
	TArray<EShipUpgrade> Order(GainOrder);
	for (const EShipUpgrade Upgrade : RestOrder)
	{
		Order.AddUnique(Upgrade);
	}
	return Order;
}

FSKKBHudWaitingSlot USKKBHudUpgradeRowWidget::GetWaitingSlot() const
{
	for (int32 Kind = 0; Kind < ShipUpgrade::Count; ++Kind)
	{
		if (Lights[Kind].IsWaitingForFlash())
		{
			return { SlotsByKind[Kind].Get(), FlashDelayS(static_cast<EShipUpgrade>(Kind)) };
		}
	}
	return {};
}

float USKKBHudUpgradeRowWidget::FlashDelayS(const EShipUpgrade Upgrade) const
{
	return SKKBHudRewardLight::FlashDelayS(GetWorld(), [Upgrade](const FPlanetReward& Reward)
	{
		return Reward.Content == EPlanetRewardContent::Upgrade && Reward.Upgrade == Upgrade;
	});
}

void USKKBHudUpgradeRowWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(this);
	if (!Progression)
	{
		return;
	}
	TrackLevels(*Progression);
	const float DeltaS = SKKBHudRewardLight::WorldDeltaS(GetWorld());
	for (int32 Kind = 0; Kind < ShipUpgrade::Count; ++Kind)
	{
		if (Lights[Kind].Advance(DeltaS, FlashDelayS(static_cast<EShipUpgrade>(Kind)), Light))
		{
			SKKB_SFX_PLAY(this, USKKBSfxProfile::Get(), Reward, Upgrade);
		}
	}

	const UShipUpgradeDefinition* Upgrades = Progression->GetUpgrades();
	const TArray<EShipUpgrade> Order = SKKBHudUpgradeRow::SlotOrder(GainOrder, RestOrder);
	for (int32 Index = 0; Index < Order.Num() && Index < Slots->GetChildrenCount(); ++Index)
	{
		USKKBHudSideSlotWidget* SideSlot = Cast<USKKBHudSideSlotWidget>(Slots->GetChildAt(Index));
		if (!SideSlot)
		{
			continue;
		}
		const EShipUpgrade Upgrade = Order[Index];
		const int32 Kind = static_cast<int32>(Upgrade);
		SlotsByKind[Kind] = SideSlot;
		const int32 Level = Progression->GetLevel(Upgrade);
		const FSKKBHudRewardLightLook Look = Lights[Kind].GetLook(Light);
		const bool bNewSlot = LevelsBeforeGain[Kind] == 0;
		const float DisabledShare = Level == 0 ? 1.f : FMath::Max(bNewSlot ? 1.f - Look.FadeIn : 0.f, Look.Ink);
		SideSlot->Show(Upgrades ? Upgrades->GetHudLook(Upgrade).Icon.Get() : nullptr, Look.bShowNewLevel ? Level : LevelsBeforeGain[Kind], DisabledShare);
		SideSlot->SetRenderScale(FVector2D(Look.Scale));
		SideSlot->ShowLight(Look);
	}
}

void USKKBHudUpgradeRowWidget::TrackLevels(const USKKBProgressionComponent& Progression)
{
	for (int32 Kind = 0; Kind < ShipUpgrade::Count; ++Kind)
	{
		const EShipUpgrade Upgrade = static_cast<EShipUpgrade>(Kind);
		const int32 Level = Progression.GetLevel(Upgrade);
		if (Level > SeenLevels[Kind])
		{
			GainOrder.AddUnique(Upgrade);
			LevelsBeforeGain[Kind] = SeenLevels[Kind];
			Lights[Kind].Start();
		}
		else if (Level == 0)
		{
			// Reset clears every level: the slot goes back to the rest.
			GainOrder.Remove(Upgrade);
			LevelsBeforeGain[Kind] = 0;
			Lights[Kind] = FSKKBHudRewardLight();
		}
		SeenLevels[Kind] = Level;
	}
}

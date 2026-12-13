#include "UI/Hud/SKKBHudUpgradeRowWidget.h"

#include "Components/PanelWidget.h"
#include "Progression/SKKBProgressionComponent.h"
#include "UI/Hud/SKKBHudOrderMotion.h"
#include "UI/Hud/SKKBHudSideSlotWidget.h"

namespace
{
	constexpr float LandShare = 0.48f;
	constexpr float FadeShare = 0.6f;
}

TArray<EShipUpgrade> SKKBHudUpgradeRow::SlotOrder(TConstArrayView<EShipUpgrade> GainOrder, TConstArrayView<EShipUpgrade> RestOrder)
{
	TArray<EShipUpgrade> Order(GainOrder);
	for (const EShipUpgrade Upgrade : RestOrder)
	{
		Order.AddUnique(Upgrade);
	}
	return Order;
}

float SKKBHudUpgradeRow::PopScale(float Progress, float From, float Under)
{
	return Progress < LandShare
		? FMath::Lerp(From, Under, SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase::EaseOutCubic, Progress / LandShare))
		: FMath::Lerp(Under, 1.f, FMath::SmoothStep(0.f, 1.f, (Progress - LandShare) / (1.f - LandShare)));
}

float SKKBHudUpgradeRow::FadeInShare(float Progress)
{
	return SKKBHudOrderMotion::ApplyEase(ESKKBHudOrderEase::EaseOutCubic, Progress / FadeShare);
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
	for (float& Age : PopAgeSeconds)
	{
		Age += InDeltaTime;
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
		const int32 Level = Progression->GetLevel(Upgrade);
		const float Progress = FMath::Clamp(PopAgeSeconds[Kind] / Pop.Seconds, 0.f, 1.f);
		const float DisabledShare = Level == 0 ? 1.f : bPopFadesIn[Kind] ? 1.f - SKKBHudUpgradeRow::FadeInShare(Progress) : 0.f;
		SideSlot->Show(Upgrades ? Upgrades->GetHudLook(Upgrade).Icon.Get() : nullptr, Level, DisabledShare);
		SideSlot->SetRenderScale(FVector2D(Level > 0 ? SKKBHudUpgradeRow::PopScale(Progress, Pop.From, Pop.Under) : 1.f));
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
			bPopFadesIn[Kind] = !GainOrder.Contains(Upgrade);
			GainOrder.AddUnique(Upgrade);
			PopAgeSeconds[Kind] = 0.f;
		}
		else if (Level == 0)
		{
			// Reset clears every level: the slot goes back to the rest.
			GainOrder.Remove(Upgrade);
		}
		SeenLevels[Kind] = Level;
	}
}

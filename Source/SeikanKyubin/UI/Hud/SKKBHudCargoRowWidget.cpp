#include "UI/Hud/SKKBHudCargoRowWidget.h"

#include "Components/PanelWidget.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Progression/SKKBProgressionComponent.h"
#include "UI/Hud/SKKBHudSideSlotWidget.h"

USKKBHudSideSlotWidget* USKKBHudCargoRowWidget::GetWaitingSlot() const
{
	for (int32 Index = 0; Index < Lights.Num() && Index < Slots->GetChildrenCount(); ++Index)
	{
		if (Lights[Index].IsWaitingForFlash())
		{
			return Cast<USKKBHudSideSlotWidget>(Slots->GetChildAt(Index));
		}
	}
	return nullptr;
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
	const float FlashDelayS = SKKBHudRewardLight::FlashDelayS(GetWorld());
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
		EntryLight.Advance(DeltaS, FlashDelayS, Light);

		const FSKKBHudRewardLightLook Look = EntryLight.GetLook(Light);
		SideSlot->Show(Entry.Icon, {}, bUnlocked ? FMath::Max(1.f - Look.FadeIn, Look.Ink) : 1.f);
		SideSlot->SetRenderScale(FVector2D(Look.Scale));
		SideSlot->ShowLight(Look);
	}
}

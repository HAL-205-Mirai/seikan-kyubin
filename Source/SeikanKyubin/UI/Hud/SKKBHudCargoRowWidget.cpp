#include "UI/Hud/SKKBHudCargoRowWidget.h"

#include "Components/PanelWidget.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Progression/SKKBProgressionComponent.h"
#include "UI/Hud/SKKBHudSideSlotWidget.h"

void USKKBHudCargoRowWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(this);
	if (!Progression)
	{
		return;
	}
	for (int32 Index = 0; Index < CargoSlots.Num() && Index < Slots->GetChildrenCount(); ++Index)
	{
		if (USKKBHudSideSlotWidget* SideSlot = Cast<USKKBHudSideSlotWidget>(Slots->GetChildAt(Index)))
		{
			const FSKKBHudCargoSlot& Entry = CargoSlots[Index];
			const bool bUnlocked = Entry.Cargos.ContainsByPredicate([Progression](const UCargoTypeDefinition* Cargo) { return Progression->IsUnlocked(Cargo); });
			SideSlot->Show(Entry.Icon, {}, bUnlocked ? 0.f : 1.f);
		}
	}
}

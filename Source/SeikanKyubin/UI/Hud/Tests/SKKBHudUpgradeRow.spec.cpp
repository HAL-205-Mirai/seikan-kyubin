#include "Misc/AutomationTest.h"

#include "UI/Hud/SKKBHudUpgradeRowWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudUpgradeRowSpec, "SKKB.Hud.UpgradeRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const TArray<EShipUpgrade> RestOrder = { EShipUpgrade::MaxSpeed, EShipUpgrade::Afterburner, EShipUpgrade::Turning, EShipUpgrade::PickupRange };

END_DEFINE_SPEC(FSKKBHudUpgradeRowSpec)

void FSKKBHudUpgradeRowSpec::Define()
{
	Describe("SlotOrder", [this]()
	{
		It("shows the rest order before any gain", [this]()
		{
			TestEqual(TEXT("slots"), SKKBHudUpgradeRow::SlotOrder({}, RestOrder), RestOrder);
		});

		It("fills the slots left to right in gain order, then the kinds not gained in rest order", [this]()
		{
			const EShipUpgrade GainOrder[] = { EShipUpgrade::Turning, EShipUpgrade::MaxSpeed };
			const TArray<EShipUpgrade> Expected = { EShipUpgrade::Turning, EShipUpgrade::MaxSpeed, EShipUpgrade::Afterburner, EShipUpgrade::PickupRange };
			TestEqual(TEXT("slots"), SKKBHudUpgradeRow::SlotOrder(GainOrder, RestOrder), Expected);
		});
	});
}

#endif

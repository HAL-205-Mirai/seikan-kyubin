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

	Describe("PopScale", [this]()
	{
		It("lands from From down to Under at 48 %, then back to 1", [this]()
		{
			TestEqual(TEXT("start"), SKKBHudUpgradeRow::PopScale(0.f, 1.15f, 0.97f), 1.15f);
			TestEqual(TEXT("48 %"), SKKBHudUpgradeRow::PopScale(0.48f, 1.15f, 0.97f), 0.97f, 1e-4f);
			TestEqual(TEXT("end"), SKKBHudUpgradeRow::PopScale(1.f, 1.15f, 0.97f), 1.f, 1e-4f);
		});
	});

	Describe("FadeInShare", [this]()
	{
		It("eases a new slot in over the first 60 % of the pop", [this]()
		{
			TestEqual(TEXT("start"), SKKBHudUpgradeRow::FadeInShare(0.f), 0.f);
			TestEqual(TEXT("half way"), SKKBHudUpgradeRow::FadeInShare(0.3f), 0.875f, 1e-4f);
			TestEqual(TEXT("60 %"), SKKBHudUpgradeRow::FadeInShare(0.6f), 1.f, 1e-4f);
		});
	});
}

#endif

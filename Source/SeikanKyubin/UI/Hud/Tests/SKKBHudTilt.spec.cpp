#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetTree.h"
#include "UI/Hud/SKKBHudWidget.h"
#include "ViewFlowTiltBox.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudTiltSpec, "SKKB.Hud.Tilt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBHudTiltSpec)

void FSKKBHudTiltSpec::Define()
{
	It("turns a field of view into the tilt box perspective", [this]()
	{
		TestNearlyEqual(TEXT("90 degrees"), SKKBHudTilt::PerspectiveForFov(90.f), 280.f, 0.01f);
		TestNearlyEqual(TEXT("100 degrees"), SKKBHudTilt::PerspectiveForFov(100.f), 234.95f, 0.01f);
		TestNearlyEqual(TEXT("115 degrees"), SKKBHudTilt::PerspectiveForFov(115.f), 178.38f, 0.01f);
	});

	It("clamps the field of view to the camera's 10-170 degrees", [this]()
	{
		const float AtMin = SKKBHudTilt::PerspectiveForFov(10.f);
		const float AtMax = SKKBHudTilt::PerspectiveForFov(170.f);
		TestTrue(TEXT("finite at the limits"), FMath::IsFinite(AtMin) && FMath::IsFinite(AtMax));
		TestEqual(TEXT("0 degrees"), SKKBHudTilt::PerspectiveForFov(0.f), AtMin);
		TestEqual(TEXT("negative"), SKKBHudTilt::PerspectiveForFov(-20.f), AtMin);
		TestEqual(TEXT("over 170"), SKKBHudTilt::PerspectiveForFov(200.f), AtMax);
	});

	It("widens the meter's field of view with the speed", [this]()
	{
		const USKKBHudWidget* Hud = GetDefault<USKKBHudWidget>();
		TestEqual(TEXT("at rest"), Hud->GetMeterTiltFovAtSpeed(0.f), 100.f);
		TestEqual(TEXT("60"), Hud->GetMeterTiltFovAtSpeed(60.f), 100.f);
		TestEqual(TEXT("80"), Hud->GetMeterTiltFovAtSpeed(80.f), 105.f);
		TestEqual(TEXT("100"), Hud->GetMeterTiltFovAtSpeed(100.f), 110.f);
		TestEqual(TEXT("110"), Hud->GetMeterTiltFovAtSpeed(110.f), 112.5f);
		TestEqual(TEXT("120"), Hud->GetMeterTiltFovAtSpeed(120.f), 115.f);
		TestEqual(TEXT("over 120"), Hud->GetMeterTiltFovAtSpeed(200.f), 115.f);
	});

#if WITH_EDITOR
	It("writes the meter tilt's perspective for a speed, which the designer preview also uses", [this]()
	{
		UClass* HudClass = LoadClass<USKKBHudWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_Hud.WBP_Hud_C"));
		if (!TestNotNull(TEXT("WBP_Hud class"), HudClass))
		{
			return;
		}
		USKKBHudWidget* Hud = CreateWidget<USKKBHudWidget>(GEditor->GetEditorWorldContext().World(), HudClass);
		const TSharedRef<SWidget> HudSlate = Hud->TakeWidget();
		const UViewFlowTiltBox* MeterTilt = Hud->WidgetTree->FindWidget<UViewFlowTiltBox>(TEXT("MeterTilt"));
		if (!TestNotNull(TEXT("MeterTilt"), MeterTilt))
		{
			return;
		}

		Hud->RefreshMeterTilt(100.f);
		TestNearlyEqual(TEXT("speed 100"), MeterTilt->Perspective, 196.06f, 0.01f);
		Hud->RefreshMeterTilt(0.f);
		TestNearlyEqual(TEXT("at rest"), MeterTilt->Perspective, 234.95f, 0.01f);
	});
#endif
}

#endif

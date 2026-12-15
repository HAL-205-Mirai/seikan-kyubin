#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Expressway/SKKBExpresswayTuning.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "UI/Hud/SKKBHudWidget.h"
#include "UI/Hud/SKKBSpeedMeterViewModel.h"
#if WITH_EDITOR
#include "Editor.h"
#endif
#include "UI/Hud/Tests/SKKBSpeedMeterWidgetTestDouble.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Style/SKKBText.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBSpeedMeterWidgetSpec, "SKKB.Hud.SpeedMeter.Widget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	USKKBSpeedMeterWidgetTestDouble* MakeMeter() const
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = NewObject<USKKBSpeedMeterWidgetTestDouble>(GetTransientPackage());
		Meter->Assemble();
		Meter->FillMinWidth = 168.f;
		Meter->FillMaxWidth = 408.f;
		Meter->RunPreConstruct();
		return Meter;
	}
END_DEFINE_SPEC(FSKKBSpeedMeterWidgetSpec)

void FSKKBSpeedMeterWidgetSpec::Define()
{
	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
	});

	AfterEach([this]()
	{
		ProfileGuard.Reset();
	});

	It("ends the shipped dial's third round at the expressway tuning's flow top speed", [this]()
	{
		const UWidgetBlueprintGeneratedClass* Hud = Cast<UWidgetBlueprintGeneratedClass>(
			LoadClass<USKKBHudWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_Hud.WBP_Hud_C")));
		const USKKBExpresswayTuning* Tuning = LoadObject<USKKBExpresswayTuning>(nullptr,
			TEXT("/Game/Expressway/DA_ExpresswayTuning.DA_ExpresswayTuning"));
		if (!TestTrue(TEXT("shipped assets"), Hud && Hud->GetWidgetTreeArchetype() && Tuning)) return;

		const USKKBSpeedMeterWidget* Meter = Hud->GetWidgetTreeArchetype()->FindWidget<USKKBSpeedMeterWidget>(TEXT("SpeedMeter"));
		if (!TestNotNull(TEXT("the HUD's meter"), Meter)) return;
		TestEqual(TEXT("dial end"), Meter->ExpresswayTopSpeedMs, Tuning->FlowTopSpeedMs);
	});

	It("sizes the energy clip to the middle width at 0.5 on the first tick", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBoostEnergy01(0.5f);
		Meter->RunTick(0.016f);
		TestEqual(TEXT("energy clip"), Meter->Clip_BarFill->GetWidthOverride(), 288.f);
	});

	It("sizes the drift clip to the fill of the current level when there is no material", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetDrift01(0.25f);
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestEqual(TEXT("level 0"), Meter->GetDriftLook().Segment, 0);
		TestEqual(TEXT("drift clip"), Meter->Clip_DriftFill->GetWidthOverride(), 168.f + 0.75f * 240.f, 1e-2f);
	});

	It("moves the energy clip toward the value over ticks", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBoostEnergy01(0.f);
		Meter->RunTick(0.016f);
		Meter->SetBoostEnergy01(1.f);
		Meter->RunTick(0.016f);
		const float AfterOneTick = Meter->Clip_BarFill->GetWidthOverride();
		TestTrue(TEXT("moved"), AfterOneTick > 168.f);
		TestTrue(TEXT("not there yet"), AfterOneTick < 408.f);
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestEqual(TEXT("arrived"), Meter->Clip_BarFill->GetWidthOverride(), 408.f, 1e-2f);
	});

	It("moves the drift clip toward the value over ticks", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetDrift01(0.f);
		Meter->RunTick(0.016f);
		Meter->SetDrift01(1.f);
		Meter->RunTick(0.016f);
		const float AfterOneTick = Meter->Clip_DriftFill->GetWidthOverride();
		TestTrue(TEXT("moved"), AfterOneTick > 168.f);
		TestTrue(TEXT("not there yet"), AfterOneTick < 408.f);
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestEqual(TEXT("arrived"), Meter->Clip_DriftFill->GetWidthOverride(), 408.f, 1e-2f);
	});

	It("clamps the values and keeps the ends at the minimum and maximum width", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBoostEnergy01(-1.f);
		Meter->RunTick(0.016f);
		TestEqual(TEXT("empty"), Meter->Clip_BarFill->GetWidthOverride(), 168.f);
		Meter->SetBoostEnergy01(3.f);
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestEqual(TEXT("full"), Meter->Clip_BarFill->GetWidthOverride(), 408.f, 1e-2f);
	});

	It("previews the default values at pre-construct, which is all the designer runs", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		TestEqual(TEXT("energy preview"), Meter->Clip_BarFill->GetWidthOverride(), 168.f + 0.6f * 240.f, 1e-3f);
		TestEqual(TEXT("drift preview level"), Meter->GetDriftLook().Segment, 1);
		TestEqual(TEXT("drift preview"), Meter->Clip_DriftFill->GetWidthOverride(), 168.f + 0.65f * 240.f, 1e-3f);
	});

	It("tints the images and the texts from the palette tokens", [this]()
	{
		const FLinearColor Pink(1.f, 0.1f, 0.5f, 1.f);
		const FLinearColor Green(0.1f, 1.f, 0.2f, 1.f);
		ProfileGuard->Profile->DefaultPalette->Swatches.Accent = Pink;
		ProfileGuard->Profile->DefaultPalette->Swatches.Ink = Green;
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		TestTrue(TEXT("dial frame takes the accent"), Meter->Img_DialFrame->GetColorAndOpacity().Equals(Pink, 1e-4f));
		TestTrue(TEXT("bar frame takes the accent"), Meter->Img_BarFrame->GetColorAndOpacity().Equals(Pink, 1e-4f));
		TestTrue(TEXT("speed text takes the ink"), Meter->Txt_Speed->GetColorAndOpacity().GetSpecifiedColor().Equals(Green, 1e-4f));
	});

	It("tints the bar fill with the colour of its level", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		TestTrue(TEXT("bar fill at the preview energy 0.6 is level 1"), Meter->Img_BarFill->GetColorAndOpacity().Equals(FLinearColor::FromSRGBColor(FColor(0xEA, 0xC5, 0x48)), 1e-4f));
	});

	It("tints the drift fill with the colour of its level and ignores the palette", [this]()
	{
		const FLinearColor Low = FLinearColor::FromSRGBColor(FColor(0x6B, 0xA5, 0xF1));
		const FLinearColor Mid = FLinearColor::FromSRGBColor(FColor(0xEA, 0xC5, 0x48));
		const FLinearColor High = FLinearColor::FromSRGBColor(FColor(0xCD, 0x2F, 0x58));
		ProfileGuard->Profile->DefaultPalette->Swatches.Pop = FLinearColor(1.f, 0.1f, 0.5f, 1.f);
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		const TArray<TPair<float, FLinearColor>> Cases = { { 0.2f, Low }, { 0.5f, Mid }, { 0.9f, High } };
		for (const TPair<float, FLinearColor>& Case : Cases)
		{
			Meter->SetDrift01(Case.Key);
			for (int32 Index = 0; Index < 100; ++Index)
			{
				Meter->RunTick(0.016f);
			}
			TestTrue(*FString::Printf(TEXT("drift fill at %.1f"), Case.Key), Meter->Img_DriftFill->GetColorAndOpacity().Equals(Case.Value, 1e-4f));
		}
		Meter->ApplyTheme();
		TestTrue(TEXT("theme change keeps the level colour"), Meter->Img_DriftFill->GetColorAndOpacity().Equals(High, 1e-4f));
	});

	It("flashes the drift strip while the charge rises, then stops after the hold", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetDrift01(0.f);
		Meter->RunTick(0.016f);
		TestEqual(TEXT("idle"), Meter->GetDriftFlash01(), 0.f);

		Meter->SetDrift01(0.3f);
		Meter->RunTick(0.016f);
		TestTrue(TEXT("on at the rise"), Meter->GetDriftFlash01() > 0.f);
		Meter->SetDrift01(0.4f);
		Meter->RunTick(0.016f);
		TestTrue(TEXT("on while rising"), Meter->GetDriftFlash01() > 0.f);

		for (int32 Index = 0; Index < 10; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestEqual(TEXT("off after the hold with the target paused"), Meter->GetDriftFlash01(), 0.f);
	});

	It("runs the rainbow without a flash at full and ends it when the charge runs back", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetDrift01(0.f);
		Meter->RunTick(0.016f);
		Meter->SetDrift01(1.f);
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestTrue(TEXT("rainbow at full"), Meter->GetDriftLook().bRainbow);
		float Maximum = 0.f;
		for (int32 Index = 0; Index < 60; ++Index)
		{
			Meter->RunTick(0.016f);
			Maximum = FMath::Max(Maximum, Meter->GetDriftFlash01());
		}
		TestEqual(TEXT("no flash at full"), Maximum, 0.f);
		Meter->SetDrift01(0.5f);
		for (int32 Index = 0; Index < 300; ++Index)
		{
			Meter->RunTick(0.016f);
		}
		TestFalse(TEXT("no rainbow after the run-back"), Meter->GetDriftLook().bRainbow);
	});

	It("does not flash from the first sample after construction", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->Drift01 = 0.4f;
		Meter->RunPreConstruct();
		Meter->RunTick(0.016f);
		TestEqual(TEXT("no flash"), Meter->GetDriftFlash01(), 0.f);
	});

	It("tints the shadow with the dial frame token colour", [this]()
	{
		FThemeSwatches& Swatches = ProfileGuard->Profile->DefaultPalette->Swatches;
		Swatches.Accent = FLinearColor(1.f, 0.1f, 0.5f, 1.f);
		Swatches.Ink = FLinearColor(0.1f, 1.f, 0.2f, 1.f);
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		const FLinearColor Expected = UThemePaletteLibrary::GetThemeColor(Meter, Meter->DialFrameColourToken);
		TestTrue(TEXT("shadow"), Meter->Img_Shadow->GetColorAndOpacity().Equals(Expected, 1e-4f));	});

	It("tints the bar fill with the colour of its level while ticking", [this]()
	{
		const FLinearColor Low = FLinearColor::FromSRGBColor(FColor(0x6B, 0xA5, 0xF1));
		const FLinearColor Mid = FLinearColor::FromSRGBColor(FColor(0xEA, 0xC5, 0x48));
		const FLinearColor High = FLinearColor::FromSRGBColor(FColor(0xCD, 0x2F, 0x58));
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		const TArray<TPair<float, FLinearColor>> Cases = { { 0.2f, Low }, { 0.5f, Mid }, { 0.9f, High } };
		for (const TPair<float, FLinearColor>& Case : Cases)
		{
			Meter->SetBoostEnergy01(Case.Key);
			for (int32 Index = 0; Index < 100; ++Index)
			{
				Meter->RunTick(0.016f);
			}
			TestTrue(*FString::Printf(TEXT("bar fill at energy %.1f"), Case.Key), Meter->Img_BarFill->GetColorAndOpacity().Equals(Case.Value, 1e-4f));
		}
	});

	It("keeps a safe fill colour when no level colour is set", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->BarLevelColours.Reset();
		Meter->RunTick(0.016f);
		Meter->ApplyTheme();
		TestTrue(TEXT("no crash and a defined colour"), Meter->GetBarLevelColour(0).Equals(FLinearColor::White, 1e-4f));
	});

	It("keeps the glow off and the speed text at scale 1 while not burning", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->RunTick(0.016f);
		TestEqual(TEXT("glow alpha"), Meter->Img_Glow->GetColorAndOpacity().A, 0.f, 1e-4f);
		TestEqual(TEXT("text scale"), Meter->Txt_Speed->GetRenderTransform().Scale.X, 1.0, 1e-4);
	});

	It("starts the burn with the glow at its peak, tinted by the level, and the text at the largest scale", [this]()
	{
		const FLinearColor Mid = FLinearColor::FromSRGBColor(FColor(0xEA, 0xC5, 0x48));
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBoostEnergy01(0.5f);
		Meter->SetBurning(true);
		Meter->RunTick(0.f);
		const FLinearColor Glow = Meter->Img_Glow->GetColorAndOpacity();
		TestEqual(TEXT("glow alpha"), Glow.A, Meter->Motion.GlowMaxOpacity, 1e-4f);
		TestTrue(TEXT("glow colour is the level colour"), FLinearColor(Glow.R, Glow.G, Glow.B, 1.f).Equals(Mid, 1e-4f));
		const double PeakScale = 1.0 + Meter->Motion.TextPulseAmount;
		TestEqual(TEXT("text scale X"), Meter->Txt_Speed->GetRenderTransform().Scale.X, PeakScale, 1e-4);
		TestEqual(TEXT("text scale Y"), Meter->Txt_Speed->GetRenderTransform().Scale.Y, PeakScale, 1e-4);
	});

	It("keeps the glow dark while burning when its switch is off", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->Motion.bBurnFlashGlow = false;
		Meter->SetBoostEnergy01(0.5f);
		Meter->SetBurning(true);
		Meter->RunTick(0.f);
		TestEqual(TEXT("glow alpha"), Meter->Img_Glow->GetColorAndOpacity().A, 0.f, 1e-4f);
		TestEqual(TEXT("text scale"), Meter->Txt_Speed->GetRenderTransform().Scale.X, 1.0 + Meter->Motion.TextPulseAmount, 1e-4);
	});

	It("tints the glow white while the rainbow runs", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBoostEnergy01(1.f);
		Meter->SetBurning(true);
		Meter->RunTick(0.f);
		const FLinearColor Glow = Meter->Img_Glow->GetColorAndOpacity();
		TestTrue(TEXT("glow colour is white"), FLinearColor(Glow.R, Glow.G, Glow.B, 1.f).Equals(FLinearColor::White, 1e-4f));
	});

	It("puts the glow and the text scale back when the burn stops", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBoostEnergy01(0.5f);
		Meter->SetBurning(true);
		Meter->RunTick(0.f);
		Meter->SetBurning(false);
		Meter->RunTick(0.016f);
		TestEqual(TEXT("glow alpha"), Meter->Img_Glow->GetColorAndOpacity().A, 0.f, 1e-4f);
		TestEqual(TEXT("text scale"), Meter->Txt_Speed->GetRenderTransform().Scale.X, 1.0, 1e-4);
	});

	It("fills the speed ring round by round from the ship's caps", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetCruiseCapMs(80.f);
		Meter->SetBoostCapMs(160.f);
		const TArray<TTuple<float, int32, float>> Cases = { { 40.f, 0, 0.5f }, { 120.f, 1, 0.5f }, { 266.f, 2, 0.5f }, { -5.f, 0, 0.f } };
		for (const TTuple<float, int32, float>& Case : Cases)
		{
			Meter->SetSpeedMs(Case.Get<0>());
			Meter->RunTick(0.016f);
			const FString Label = FString::Printf(TEXT("%.0f m/s"), Case.Get<0>());
			TestEqual(Label + TEXT(" round"), Meter->GetDialLook().Segment, Case.Get<1>());
			TestEqual(Label + TEXT(" fill"), Meter->GetDialLook().SegmentFill01, Case.Get<2>(), 1e-4f);
		}
	});

	It("starts the rotating star at half of the first round", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		const auto ImpulseAt = [Meter](float CruiseCapMs, float SpeedMs)
		{
			Meter->SetCruiseCapMs(CruiseCapMs);
			Meter->SetBoostCapMs(CruiseCapMs * 2.f);
			Meter->SetSpeedMs(SpeedMs);
			Meter->RunTick(0.016f);
			return Meter->GetDialImpulse01();
		};
		TestEqual(TEXT("none at half of 60"), ImpulseAt(60.f, 30.f), 0.f, 1e-4f);
		TestEqual(TEXT("half way through the fade"), ImpulseAt(60.f, 32.5f), 0.5f, 1e-4f);
		TestEqual(TEXT("full 5 m/s later"), ImpulseAt(60.f, 35.f), 1.f, 1e-4f);
		TestEqual(TEXT("full in the boost round"), ImpulseAt(60.f, 100.f), 1.f, 1e-4f);
		TestEqual(TEXT("none at half of an upgraded 90"), ImpulseAt(90.f, 45.f), 0.f, 1e-4f);
		TestEqual(TEXT("full above it"), ImpulseAt(90.f, 50.f), 1.f, 1e-4f);
	});

	It("stores the burning flag", [this]()
	{
		USKKBSpeedMeterWidgetTestDouble* Meter = MakeMeter();
		Meter->SetBurning(true);
		TestTrue(TEXT("burning"), Meter->bBurning);
		Meter->SetBurning(false);
		TestFalse(TEXT("not burning"), Meter->bBurning);
	});

#if WITH_EDITOR
	It("applies the viewmodel through the View Bindings of WBP_Hud, including the Self setter destinations", [this]()
	{
		UClass* HudClass = LoadClass<USKKBHudWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_Hud.WBP_Hud_C"));
		if (!TestNotNull(TEXT("WBP_Hud class"), HudClass))
		{
			return;
		}
		// Without a local player, UMG skips NativeOnInitialized, which is where the MVVM view is created.
		UWidgetBlueprintGeneratedClass* HudGenerated = Cast<UWidgetBlueprintGeneratedClass>(HudClass);
		UWidgetBlueprintGeneratedClass* MeterGenerated = Cast<UWidgetBlueprintGeneratedClass>(LoadClass<USKKBSpeedMeterWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_SpeedMeter.WBP_SpeedMeter_C")));
		if (!TestTrue(TEXT("generated classes"), HudGenerated && MeterGenerated))
		{
			return;
		}
		const bool bHudInitBefore = HudGenerated->bCanCallInitializedWithoutPlayerContext;
		const bool bMeterInitBefore = MeterGenerated->bCanCallInitializedWithoutPlayerContext;
		HudGenerated->bCanCallInitializedWithoutPlayerContext = true;
		MeterGenerated->bCanCallInitializedWithoutPlayerContext = true;
		ON_SCOPE_EXIT
		{
			HudGenerated->bCanCallInitializedWithoutPlayerContext = bHudInitBefore;
			MeterGenerated->bCanCallInitializedWithoutPlayerContext = bMeterInitBefore;
		};
		UWorld* World = GEditor->GetEditorWorldContext().World();

		USKKBHudWidget* Hud = CreateWidget<USKKBHudWidget>(World, HudClass);
		const TSharedRef<SWidget> HudSlate = Hud->TakeWidget();
		USKKBSpeedMeterWidget* ChildMeter = Hud->WidgetTree->FindWidget<USKKBSpeedMeterWidget>(TEXT("SpeedMeter"));
		UMVVMView* ChildView = ChildMeter ? UMVVMSubsystem::GetViewFromUserWidget(ChildMeter) : nullptr;
		TestNotNull(TEXT("viewmodel handed to the meter by the hud"), ChildView ? ChildView->GetViewModel(TEXT("SpeedMeter")).GetObject() : nullptr);

		USKKBSpeedMeterWidget* Meter = CreateWidget<USKKBSpeedMeterWidget>(World, MeterGenerated);
		const TSharedRef<SWidget> MeterSlate = Meter->TakeWidget();
		UMVVMView* View = UMVVMSubsystem::GetViewFromUserWidget(Meter);
		if (!TestNotNull(TEXT("meter view"), View))
		{
			return;
		}
		USKKBSpeedMeterViewModel* ViewModel = NewObject<USKKBSpeedMeterViewModel>(GetTransientPackage());
		View->SetViewModel(TEXT("SpeedMeter"), ViewModel);
		ViewModel->SetBoostEnergy01(0.5f);
		ViewModel->SetDrift01(0.25f);
		ViewModel->SetSpeedMs(100.f);
		ViewModel->SetSpeedCaps(69.f, 127.f);
		View->ExecuteViewModelBindings(TEXT("SpeedMeter"));
		TestEqual(TEXT("cruise cap"), Meter->CruiseCapMs, 69.f);
		TestEqual(TEXT("boost cap"), Meter->BoostCapMs, 127.f);
		TestEqual(TEXT("energy"), Meter->BoostEnergy01, 0.5f);
		TestEqual(TEXT("drift"), Meter->Drift01, 0.25f);
		TestEqual(TEXT("speed text"), Meter->WidgetTree->FindWidget<UTextBlock>(TEXT("Txt_Speed"))->GetText().ToString(), FString(TEXT("100")));
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS

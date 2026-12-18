#include "Misc/AutomationTest.h"
#include "UI/Sound/SKKBUISoundProfile.h"

#include "Audio/SKKBAudioSettings.h"
#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"
#include "Flight/Graphics/FlightGraphicsSettings.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flow/Tests/SKKBSettingsPanelWidgetTestDouble.h"
#include "GameRound/SKKBRoundTimeSettings.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/Tests/SKKBSettingLevelRowWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBSettingsPanelWidgetTest
{
	USKKBSettingsPanelWidgetTestDouble* MakePanel()
	{
		USKKBSettingsPanelWidgetTestDouble* Panel = NewObject<USKKBSettingsPanelWidgetTestDouble>(GetTransientPackage());
		Panel->Assemble();
		return Panel;
	}

	void PickOption(USKKBSettingsPanelWidgetTestDouble& Panel, USKKBSettingRowWidget* Row, int32 Index)
	{
		Panel.Option(Row)->GetOption(Index)->Btn_Hit->OnClicked.Broadcast();
	}

	void StepLevel(USKKBSettingsPanelWidgetTestDouble& Panel, USKKBSettingLevelRowWidget* Row, EUINavigation Direction)
	{
		const FWidgetNavigationData& Data = Direction == EUINavigation::Left ? Row->GetHit()->Navigation->Left : Row->GetHit()->Navigation->Right;
		Data.CustomDelegate.Execute(Direction);
	}

	const FWidgetNavigationData& Rule(UButton* Hit, EUINavigation Direction)
	{
		switch (Direction)
		{
		case EUINavigation::Up: return Hit->Navigation->Up;
		case EUINavigation::Down: return Hit->Navigation->Down;
		case EUINavigation::Left: return Hit->Navigation->Left;
		default: return Hit->Navigation->Right;
		}
	}

	UWidget* CustomTarget(UButton* Hit, EUINavigation Direction)
	{
		return Rule(Hit, Direction).CustomDelegate.Execute(Direction);
	}
}

BEGIN_DEFINE_SPEC(FSKKBSettingsPanelWidgetSpec, "SKKB.Settings.Panel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;
END_DEFINE_SPEC(FSKKBSettingsPanelWidgetSpec)

void FSKKBSettingsPanelWidgetSpec::Define()
{
	using namespace SKKBSettingsPanelWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
		MotionGuard = MakeUnique<FSKKBMotionProfileTestGuard>();
	});

	AfterEach([this]()
	{
		MotionGuard.Reset();
		ProfileGuard.Reset();
	});

	Describe("mapping", [this]()
	{
		It("maps the options of the frame limit row", [this]()
		{
			TestEqual(TEXT("30"), USKKBSettingsPanelWidget::FrameLimitForIndex(0), 30);
			TestEqual(TEXT("60"), USKKBSettingsPanelWidget::FrameLimitForIndex(1), 60);
			TestEqual(TEXT("120"), USKKBSettingsPanelWidget::FrameLimitForIndex(2), 120);
			TestEqual(TEXT("no limit"), USKKBSettingsPanelWidget::FrameLimitForIndex(3), 0);
			TestEqual(TEXT("outside"), USKKBSettingsPanelWidget::FrameLimitForIndex(9), 60);
			TestEqual(TEXT("index of 0"), USKKBSettingsPanelWidget::IndexForFrameLimit(0), 3);
			TestEqual(TEXT("index of 120"), USKKBSettingsPanelWidget::IndexForFrameLimit(120), 2);
			TestEqual(TEXT("index of a limit not offered"), USKKBSettingsPanelWidget::IndexForFrameLimit(144), 1);
		});

		It("wraps the tab step", [this]()
		{
			TestEqual(TEXT("next"), USKKBSettingsPanelWidget::NextTab(0, 1), 1);
			TestEqual(TEXT("next wraps"), USKKBSettingsPanelWidget::NextTab(2, 1), 0);
			TestEqual(TEXT("previous wraps"), USKKBSettingsPanelWidget::NextTab(0, -1), 2);
		});

		It("takes Esc and the gamepad B as back keys, not P or the Menu button", [this]()
		{
			TestTrue(TEXT("Esc"), USKKBSettingsPanelWidget::IsBackKey(EKeys::Escape));
			TestTrue(TEXT("B"), USKKBSettingsPanelWidget::IsBackKey(EKeys::Gamepad_FaceButton_Right));
			TestFalse(TEXT("P"), USKKBSettingsPanelWidget::IsBackKey(EKeys::P));
			TestFalse(TEXT("Menu"), USKKBSettingsPanelWidget::IsBackKey(EKeys::Gamepad_Special_Right));
		});
	});

	Describe("opening", [this]()
	{
		It("shows the first tab, its first row as the focus and the default values", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->OnOpened();
			TestEqual(TEXT("tab"), Panel->GetShownTab(), 0);
			TestEqual(TEXT("page"), Panel->Switcher_Pages->GetActiveWidgetIndex(), 0);
			TestEqual(TEXT("tab row"), Panel->Row_Tabs->SelectedIndex, 0);
			TestTrue(TEXT("focus"), Panel->GetInitialFocus() == Panel->Row_Fullscreen->GetHit());
			TestEqual(TEXT("full screen off"), Panel->Row_Fullscreen->SelectedIndex, USKKBSettingsPanelWidget::OffOptionIndex);
			TestEqual(TEXT("quality auto"), Panel->Row_Quality->SelectedIndex, 0);
			TestEqual(TEXT("60 fps"), Panel->Row_FrameLimit->SelectedIndex, 1);
			TestEqual(TEXT("vsync on"), Panel->Row_VSync->SelectedIndex, USKKBSettingsPanelWidget::OnOptionIndex);
			TestEqual(TEXT("blur on"), Panel->Row_MotionBlur->SelectedIndex, USKKBSettingsPanelWidget::OnOptionIndex);
			TestEqual(TEXT("3 minutes"), Panel->Row_RoundTime->SelectedIndex, 1);
			TestEqual(TEXT("not inverted"), Panel->Row_InvertY->SelectedIndex, USKKBSettingsPanelWidget::OffOptionIndex);
			TestEqual(TEXT("sensitivity"), Panel->Row_Sensitivity->Value, 5);
			TestEqual(TEXT("master"), Panel->Row_MasterVolume->Value, 100);
			TestEqual(TEXT("bgm"), Panel->Row_BgmVolume->Value, 80);
			TestEqual(TEXT("sfx"), Panel->Row_SfxVolume->Value, 100);
		});

		It("shows the stored values and goes back to the first tab", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->GraphicsSettings->SetPreset(EFlightGraphicsPreset::High);
			Panel->GraphicsSettings->SetFrameLimit(0);
			Panel->GraphicsSettings->SetVSyncEnabled(false);
			Panel->GraphicsSettings->SetMotionBlurEnabled(false);
			Panel->RoundTimeSettings->SetMinutes(5);
			Panel->InputSettings->SetInvertPitch(true);
			Panel->InputSettings->SetStickSensitivity(8);
			Panel->AudioSettings->SetMasterVolume(30);
			Panel->AudioSettings->SetBgmVolume(60);
			Panel->AudioSettings->SetSfxVolume(90);
			Panel->bFullscreen = true;
			Panel->PressKey(EKeys::E);
			Panel->OnOpened();
			TestEqual(TEXT("tab"), Panel->GetShownTab(), 0);
			TestEqual(TEXT("full screen"), Panel->Row_Fullscreen->SelectedIndex, USKKBSettingsPanelWidget::OnOptionIndex);
			TestEqual(TEXT("quality high"), Panel->Row_Quality->SelectedIndex, 3);
			TestEqual(TEXT("no limit"), Panel->Row_FrameLimit->SelectedIndex, 3);
			TestEqual(TEXT("vsync off"), Panel->Row_VSync->SelectedIndex, USKKBSettingsPanelWidget::OffOptionIndex);
			TestEqual(TEXT("blur off"), Panel->Row_MotionBlur->SelectedIndex, USKKBSettingsPanelWidget::OffOptionIndex);
			TestEqual(TEXT("5 minutes"), Panel->Row_RoundTime->SelectedIndex, 2);
			TestEqual(TEXT("inverted"), Panel->Row_InvertY->SelectedIndex, USKKBSettingsPanelWidget::OnOptionIndex);
			TestEqual(TEXT("sensitivity"), Panel->Row_Sensitivity->Value, 8);
			TestEqual(TEXT("master"), Panel->Row_MasterVolume->Value, 30);
			TestEqual(TEXT("bgm"), Panel->Row_BgmVolume->Value, 60);
			TestEqual(TEXT("sfx"), Panel->Row_SfxVolume->Value, 90);
		});
	});

	Describe("writing", [this]()
	{
		It("writes what the player picks in an option row", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			PickOption(*Panel, Panel->Row_Fullscreen, USKKBSettingsPanelWidget::OnOptionIndex);
			TestTrue(TEXT("full screen"), Panel->bFullscreen);
			PickOption(*Panel, Panel->Row_Quality, 2);
			TestEqual(TEXT("quality"), Panel->GraphicsSettings->GetPreset(), EFlightGraphicsPreset::Medium);
			PickOption(*Panel, Panel->Row_FrameLimit, 3);
			TestEqual(TEXT("frame limit"), Panel->GraphicsSettings->GetFrameLimit(), 0);
			PickOption(*Panel, Panel->Row_VSync, USKKBSettingsPanelWidget::OffOptionIndex);
			TestFalse(TEXT("vsync"), Panel->GraphicsSettings->IsVSyncEnabled());
			PickOption(*Panel, Panel->Row_MotionBlur, USKKBSettingsPanelWidget::OffOptionIndex);
			TestFalse(TEXT("blur"), Panel->GraphicsSettings->IsMotionBlurEnabled());
			PickOption(*Panel, Panel->Row_RoundTime, 0);
			TestEqual(TEXT("round time"), Panel->RoundTimeSettings->GetMinutes(), 1);
			PickOption(*Panel, Panel->Row_InvertY, USKKBSettingsPanelWidget::OnOptionIndex);
			TestTrue(TEXT("inverted"), Panel->InputSettings->IsPitchInverted());
		});

		It("writes what the player steps in a level row", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			Panel->OnOpened();
			StepLevel(*Panel, Panel->Row_Sensitivity, EUINavigation::Right);
			TestEqual(TEXT("sensitivity"), Panel->InputSettings->GetStickSensitivity(), 6);
			StepLevel(*Panel, Panel->Row_MasterVolume, EUINavigation::Left);
			TestEqual(TEXT("master"), Panel->AudioSettings->GetMasterVolume(), 90);
			StepLevel(*Panel, Panel->Row_BgmVolume, EUINavigation::Left);
			TestEqual(TEXT("bgm"), Panel->AudioSettings->GetBgmVolume(), 70);
			StepLevel(*Panel, Panel->Row_SfxVolume, EUINavigation::Left);
			TestEqual(TEXT("sfx"), Panel->AudioSettings->GetSfxVolume(), 90);
		});

		It("keeps the default of a row whose subsystem is missing", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->GraphicsSettings = nullptr;
			Panel->AudioSettings = nullptr;
			Panel->InputSettings = nullptr;
			Panel->RunConstruct();
			Panel->OnOpened();
			PickOption(*Panel, Panel->Row_Quality, 2);
			StepLevel(*Panel, Panel->Row_BgmVolume, EUINavigation::Right);
			TestEqual(TEXT("quality"), Panel->Row_Quality->SelectedIndex, 2);
			TestEqual(TEXT("bgm"), Panel->Row_BgmVolume->Value, 10);
		});
	});

	Describe("tabs", [this]()
	{
		It("shows the page of the tab the player picks and keeps the focus on the tabs", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			PickOption(*Panel, Panel->Row_Tabs, 2);
			TestEqual(TEXT("tab"), Panel->GetShownTab(), 2);
			TestEqual(TEXT("page"), Panel->Switcher_Pages->GetActiveWidgetIndex(), 2);
			TestNull(TEXT("no focus move"), Panel->FocusedWidget.Get());
		});

		It("plays only the tab change for a click on another tab, and the confirm for the shown tab", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			TArray<ESKKBUISound> Requested;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requested](ESKKBUISound Event)
			{
				Requested.Add(Event);
			});
			PickOption(*Panel, Panel->Row_Tabs, 1);
			const TArray<ESKKBUISound> AnotherTab = Requested;
			Requested.Reset();
			PickOption(*Panel, Panel->Row_Tabs, 1);
			SKKBUISound::OnRequested().Remove(Handle);
			TestTrue(TEXT("another tab: tab change only"), AnotherTab == TArray<ESKKBUISound>{ESKKBUISound::TabChange});
			TestTrue(TEXT("shown tab: confirm only"), Requested == TArray<ESKKBUISound>{ESKKBUISound::Confirm});
		});

		It("keeps the confirm for a changed option in a row that is not the tabs", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			int32 Confirms = 0;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Confirms](ESKKBUISound Event)
			{
				Confirms += Event == ESKKBUISound::Confirm ? 1 : 0;
			});
			PickOption(*Panel, Panel->Row_Fullscreen, USKKBSettingsPanelWidget::OnOptionIndex);
			SKKBUISound::OnRequested().Remove(Handle);
			TestEqual(TEXT("confirm"), Confirms, 1);
		});

		It("goes to the next and the previous tab on RB / E and LB / Q, wrapping, with the focus on the first row", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			Panel->PressKey(EKeys::Gamepad_RightShoulder);
			TestEqual(TEXT("RB"), Panel->GetShownTab(), 1);
			TestTrue(TEXT("first row of the gameplay tab"), Panel->FocusedWidget.Get() == Panel->Row_RoundTime->GetHit());
			Panel->PressKey(EKeys::E);
			TestEqual(TEXT("E"), Panel->GetShownTab(), 2);
			Panel->PressKey(EKeys::E);
			TestEqual(TEXT("E wraps"), Panel->GetShownTab(), 0);
			Panel->PressKey(EKeys::Gamepad_LeftShoulder);
			TestEqual(TEXT("LB wraps"), Panel->GetShownTab(), 2);
			TestTrue(TEXT("first row of the audio tab"), Panel->FocusedWidget.Get() == Panel->Row_MasterVolume->GetHit());
			Panel->PressKey(EKeys::Q);
			TestEqual(TEXT("Q"), Panel->GetShownTab(), 1);
			TestEqual(TEXT("selected tab"), Panel->Row_Tabs->SelectedIndex, 1);
		});

		It("keeps the focus on the tabs when it was there, and ignores a repeat", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			int32 Requests = 0;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requests](ESKKBUISound Event)
			{
				Requests += Event == ESKKBUISound::TabChange ? 1 : 0;
			});
			Panel->bTabsFocused = true;
			Panel->PressKey(EKeys::E);
			TestEqual(TEXT("tab"), Panel->GetShownTab(), 1);
			TestNull(TEXT("focus stays"), Panel->FocusedWidget.Get());
			Panel->PressKey(EKeys::E, true);
			TestEqual(TEXT("a repeat does nothing"), Panel->GetShownTab(), 1);
			SKKBUISound::OnRequested().Remove(Handle);
			TestEqual(TEXT("one tab change"), Requests, 1);
		});
	});

	Describe("back", [this]()
	{
		It("asks to go back on the release of Esc and of B, not on the press", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			int32 Requests = 0;
			Panel->OnBackRequested.AddLambda([&Requests]() { ++Requests; });
			TestTrue(TEXT("press is handled"), Panel->PressKey(EKeys::Escape).IsEventHandled());
			TestEqual(TEXT("not yet"), Requests, 0);
			Panel->ReleaseKey(EKeys::Escape);
			TestEqual(TEXT("Esc"), Requests, 1);
			Panel->PressKey(EKeys::Gamepad_FaceButton_Right);
			Panel->ReleaseKey(EKeys::Gamepad_FaceButton_Right);
			TestEqual(TEXT("B"), Requests, 2);
		});

		It("ignores a release whose press it did not see, and P and the Menu button", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			int32 Requests = 0;
			Panel->OnBackRequested.AddLambda([&Requests]() { ++Requests; });
			Panel->ReleaseKey(EKeys::Escape);
			Panel->PressKey(EKeys::P);
			Panel->ReleaseKey(EKeys::P);
			Panel->PressKey(EKeys::Gamepad_Special_Right);
			Panel->ReleaseKey(EKeys::Gamepad_Special_Right);
			TestEqual(TEXT("requests"), Requests, 0);
		});

		It("asks to go back on a click of Back", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			int32 Requests = 0;
			Panel->OnBackRequested.AddLambda([&Requests]() { ++Requests; });
			Panel->Btn_Back->OnClicked.Broadcast();
			TestEqual(TEXT("requests"), Requests, 1);
		});
	});

	Describe("navigation", [this]()
	{
		It("goes from the tabs to the first row of the shown tab and back from Back to its last row", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			UButton* TabsHit = Panel->Row_Tabs->GetHit();
			UButton* BackHit = Panel->Btn_Back->GetHit();
			TestTrue(TEXT("graphics first"), CustomTarget(TabsHit, EUINavigation::Down) == Panel->Row_Fullscreen->GetHit());
			TestTrue(TEXT("graphics last"), CustomTarget(BackHit, EUINavigation::Up) == Panel->Row_MotionBlur->GetHit());
			Panel->PressKey(EKeys::E);
			TestTrue(TEXT("gameplay first"), CustomTarget(TabsHit, EUINavigation::Down) == Panel->Row_RoundTime->GetHit());
			TestTrue(TEXT("gameplay last"), CustomTarget(BackHit, EUINavigation::Up) == Panel->Row_Sensitivity->GetHit());
			Panel->PressKey(EKeys::E);
			TestTrue(TEXT("audio first"), CustomTarget(TabsHit, EUINavigation::Down) == Panel->Row_MasterVolume->GetHit());
			TestTrue(TEXT("audio last"), CustomTarget(BackHit, EUINavigation::Up) == Panel->Row_SfxVolume->GetHit());
		});

		It("chains the rows of a page, from the tabs to Back, without a wrap", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			UButton* Graphics[] = { Panel->Row_Fullscreen->GetHit(), Panel->Row_Quality->GetHit(), Panel->Row_FrameLimit->GetHit(), Panel->Row_VSync->GetHit(), Panel->Row_MotionBlur->GetHit() };
			for (int32 Index = 0; Index + 1 < UE_ARRAY_COUNT(Graphics); ++Index)
			{
				TestTrue(*FString::Printf(TEXT("down from %d"), Index), Rule(Graphics[Index], EUINavigation::Down).Widget.Get() == Graphics[Index + 1]);
				TestTrue(*FString::Printf(TEXT("up to %d"), Index), Rule(Graphics[Index + 1], EUINavigation::Up).Widget.Get() == Graphics[Index]);
			}
			TestTrue(TEXT("first row up to the tabs"), Rule(Graphics[0], EUINavigation::Up).Widget.Get() == Panel->Row_Tabs->GetHit());
			TestTrue(TEXT("last row down to Back"), Rule(Graphics[4], EUINavigation::Down).Widget.Get() == Panel->Btn_Back->GetHit());
			TestTrue(TEXT("gameplay: first up to the tabs"), Rule(Panel->Row_RoundTime->GetHit(), EUINavigation::Up).Widget.Get() == Panel->Row_Tabs->GetHit());
			TestTrue(TEXT("gameplay: round time down to the inversion"), Rule(Panel->Row_RoundTime->GetHit(), EUINavigation::Down).Widget.Get() == Panel->Row_InvertY->GetHit());
			TestTrue(TEXT("gameplay: last down to Back"), Rule(Panel->Row_Sensitivity->GetHit(), EUINavigation::Down).Widget.Get() == Panel->Btn_Back->GetHit());
			TestTrue(TEXT("audio: middle down"), Rule(Panel->Row_BgmVolume->GetHit(), EUINavigation::Down).Widget.Get() == Panel->Row_SfxVolume->GetHit());
		});

		It("stops Up on the tabs, Down on Back and Left and Right on Back", [this]()
		{
			USKKBSettingsPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			UButton* TabsHit = Panel->Row_Tabs->GetHit();
			UButton* BackHit = Panel->Btn_Back->GetHit();
			TestTrue(TEXT("tabs up"), Rule(TabsHit, EUINavigation::Up).Rule == EUINavigationRule::Stop);
			TestTrue(TEXT("back down"), Rule(BackHit, EUINavigation::Down).Rule == EUINavigationRule::Stop);
			TestTrue(TEXT("back left"), Rule(BackHit, EUINavigation::Left).Rule == EUINavigationRule::Stop);
			TestTrue(TEXT("back right"), Rule(BackHit, EUINavigation::Right).Rule == EUINavigationRule::Stop);
		});
	});
}

#endif

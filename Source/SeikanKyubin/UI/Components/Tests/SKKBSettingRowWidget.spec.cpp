#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBSettingRowWidgetTest
{
	constexpr float TestGap = 12.f;

	USKKBSettingRowWidgetTestDouble* MakeRow(int32 OptionCount = 2)
	{
		USKKBSettingRowWidgetTestDouble* Row = NewObject<USKKBSettingRowWidgetTestDouble>(GetTransientPackage());
		Row->Caption = FText::FromString(TEXT("Caption"));
		Row->OptionGap = TestGap;
		TArray<FText> Options;
		for (int32 Index = 0; Index < OptionCount; ++Index)
		{
			Options.Add(FText::FromString(FString::Printf(TEXT("Option %d"), Index)));
		}
		Row->Assemble(Options);
		return Row;
	}

	UWidget* Navigate(USKKBSettingRowWidgetTestDouble& Row, EUINavigation Direction)
	{
		const FWidgetNavigationData& Data = Direction == EUINavigation::Left ? Row.Hit->Navigation->Left : Row.Hit->Navigation->Right;
		return Data.CustomDelegate.Execute(Direction);
	}

	USKKBSettingRowWidgetTestListener* Listen(USKKBSettingRowWidgetTestDouble& Row)
	{
		USKKBSettingRowWidgetTestListener* Listener = NewObject<USKKBSettingRowWidgetTestListener>(GetTransientPackage());
		Row.OnValueChanged.AddDynamic(Listener, &USKKBSettingRowWidgetTestListener::OnValueChanged);
		return Listener;
	}

	TArray<ESKKBUISound> CaptureSoundRequests(TFunctionRef<void()> Action)
	{
		TArray<ESKKBUISound> Requested;
		const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requested](ESKKBUISound Event)
		{
			Requested.Add(Event);
		});
		Action();
		SKKBUISound::OnRequested().Remove(Handle);
		return Requested;
	}
}

BEGIN_DEFINE_SPEC(FSKKBSettingRowWidgetSpec, "SKKB.SettingRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;

	void TestOptionStates(USKKBSettingRowWidgetTestDouble& Row, ESKKBUIState First, ESKKBUIState Second)
	{
		TestTrue(TEXT("first option state"), Row.GetOption(0)->Plate->GetState() == First);
		TestTrue(TEXT("second option state"), Row.GetOption(1)->Plate->GetState() == Second);
	}

	void TestOutlines(USKKBSettingRowWidgetTestDouble& Row, bool bFirst, bool bSecond)
	{
		const auto IsOutlined = [&Row](int32 Index) { return Row.GetOption(Index)->Outline->GetVisibility() == ESlateVisibility::HitTestInvisible; };
		TestEqual(TEXT("first option outline"), IsOutlined(0), bFirst);
		TestEqual(TEXT("second option outline"), IsOutlined(1), bSecond);
	}

	void TestReboundStart(USKKBSettingOptionWidgetTestDouble& Option)
	{
		Option.RunTick(0.f);
		TestEqual(TEXT("rebound flash"), Option.Flash->GetRenderOpacity(), 0.f);
		TestEqual(TEXT("rebound start scale"), Option.Body->GetRenderTransform().Scale.X, (double)Option.Motion.PressScale, 0.0001);
	}
END_DEFINE_SPEC(FSKKBSettingRowWidgetSpec)

void FSKKBSettingRowWidgetSpec::Define()
{
	using namespace SKKBSettingRowWidgetTest;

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

	Describe("options", [this]()
	{
		It("builds one option plate per entry with its label", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			TestEqual(TEXT("option count"), Row->Box_Options->GetChildrenCount(), 2);
			TestEqual(TEXT("caption"), Row->Txt_Caption->GetText().ToString(), FString(TEXT("Caption")));
			if (USKKBSettingOptionWidgetTestDouble* Second = Row->GetOption(1))
			{
				TestEqual(TEXT("second label"), Second->Txt_Label->GetText().ToString(), FString(TEXT("Option 1")));
			}
			else
			{
				AddError(TEXT("the second option plate is missing"));
			}
		});

		It("pads every plate but the first on the left by the gap", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow(3);
			const auto LeftPadding = [Row](int32 Index)
			{
				return Cast<UHorizontalBoxSlot>(Row->Box_Options->GetSlots()[Index])->GetPadding().Left;
			};
			TestEqual(TEXT("first"), LeftPadding(0), 0.f);
			TestEqual(TEXT("second"), LeftPadding(1), TestGap);
			TestEqual(TEXT("third"), LeftPadding(2), TestGap);
		});

		It("builds the plates again from the current entries", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow(3);
			Row->Options.RemoveAt(2);
			Row->Options[0] = FText::FromString(TEXT("Changed"));
			Row->RunPreConstruct();
			TestEqual(TEXT("option count"), Row->Box_Options->GetChildrenCount(), 2);
			TestEqual(TEXT("first label"), Row->GetOption(0)->Txt_Label->GetText().ToString(), FString(TEXT("Changed")));
		});
	});

	Describe("states", [this]()
	{
		It("shows the selected plate Active and the others Default", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			TestOptionStates(*Row, ESKKBUIState::Active, ESKKBUIState::Default);
			Row->SetSelectedIndex(1);
			TestOptionStates(*Row, ESKKBUIState::Default, ESKKBUIState::Active);
		});

		It("keeps the selected plate Active while the row has focus", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->SetSelectedIndex(1);
			Row->EnterFocusPath();
			TestOptionStates(*Row, ESKKBUIState::Default, ESKKBUIState::Active);
			Row->LeaveFocusPath();
			TestOptionStates(*Row, ESKKBUIState::Default, ESKKBUIState::Active);
		});

		It("moves the Active look on confirm, not on Left or Right", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->EnterFocusPath();
			Navigate(*Row, EUINavigation::Right);
			TestOptionStates(*Row, ESKKBUIState::Active, ESKKBUIState::Default);
			Row->Hit->OnClicked.Broadcast();
			TestOptionStates(*Row, ESKKBUIState::Default, ESKKBUIState::Active);
		});
	});

	Describe("outline", [this]()
	{
		It("outlines the selected option only while the row has focus", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->SetSelectedIndex(1);
			TestOutlines(*Row, false, false);
			Row->EnterFocusPath();
			TestOutlines(*Row, false, true);
			Row->LeaveFocusPath();
			TestOutlines(*Row, false, false);
		});

		It("outlines the hovered option instead of the selected one, focused or not", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->GetOption(1)->Btn_Hit->OnHovered.Broadcast();
			TestOutlines(*Row, false, true);
			Row->EnterFocusPath();
			Row->GetOption(0)->Btn_Hit->OnHovered.Broadcast();
			Row->GetOption(1)->Btn_Hit->OnUnhovered.Broadcast();
			TestOutlines(*Row, true, false);
			Row->GetOption(0)->Btn_Hit->OnUnhovered.Broadcast();
			TestOutlines(*Row, true, false);
			Row->LeaveFocusPath();
			TestOutlines(*Row, false, false);
		});

		It("starts again on the selected option when the row gets the focus", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->EnterFocusPath();
			Navigate(*Row, EUINavigation::Right);
			TestOutlines(*Row, false, true);
			Row->LeaveFocusPath();
			Row->EnterFocusPath();
			TestOutlines(*Row, true, false);
		});

		It("starts once on the option the owner asked for, also with the pointer on another one", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->GetOption(0)->Btn_Hit->OnHovered.Broadcast();
			TestTrue(TEXT("focus target"), Row->EnterAt(1) == Row->Hit);
			Row->EnterFocusPath();
			TestOutlines(*Row, false, true);
			TestEqual(TEXT("selection unchanged"), Row->SelectedIndex, 0);
			Row->LeaveFocusPath();
			Row->GetOption(0)->Btn_Hit->OnHovered.Broadcast();
			Row->GetOption(0)->Btn_Hit->OnUnhovered.Broadcast();
			Row->EnterFocusPath();
			TestOutlines(*Row, true, false);
		});

		It("resets the hover when the options are built again", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->GetOption(1)->Btn_Hit->OnHovered.Broadcast();
			Row->RunPreConstruct();
			Row->EnterFocusPath();
			TestOutlines(*Row, true, false);
		});
	});

	Describe("SetSelectedIndex", [this]()
	{
		It("clamps the index to the entries", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->SetSelectedIndex(7);
			TestEqual(TEXT("above"), Row->SelectedIndex, 1);
			Row->SetSelectedIndex(-3);
			TestEqual(TEXT("below"), Row->SelectedIndex, 0);
		});

		It("does not broadcast", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingRowWidgetTestListener* Listener = Listen(*Row);
			Row->SetSelectedIndex(1);
			TestEqual(TEXT("broadcasts"), Listener->Changes.Num(), 0);
		});
	});

	Describe("stepping", [this]()
	{
		It("moves the outline with Left and Right, stops at the ends and changes no value", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingRowWidgetTestListener* Listener = Listen(*Row);
			Row->EnterFocusPath();
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Row]()
			{
				Navigate(*Row, EUINavigation::Right);
				Navigate(*Row, EUINavigation::Right);
			});
			TestOutlines(*Row, false, true);
			TestTrue(TEXT("one sound for one move"), Requested == TArray<ESKKBUISound>({ ESKKBUISound::FocusMove }));
			Navigate(*Row, EUINavigation::Left);
			Navigate(*Row, EUINavigation::Left);
			TestOutlines(*Row, true, false);
			TestEqual(TEXT("selected"), Row->SelectedIndex, 0);
			TestEqual(TEXT("broadcasts"), Listener->Changes.Num(), 0);
		});
	});

	Describe("click", [this]()
	{
		It("selects the clicked plate and broadcasts once", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingRowWidgetTestListener* Listener = Listen(*Row);
			Row->GetOption(1)->Btn_Hit->OnClicked.Broadcast();
			TestEqual(TEXT("selected"), Row->SelectedIndex, 1);
			Row->GetOption(1)->Btn_Hit->OnClicked.Broadcast();
			TestTrue(TEXT("broadcast values"), Listener->Changes == TArray<int32>({ 1 }));
		});

		It("rebounds the newly selected option from the press scale without a flash", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->GetOption(1)->Btn_Hit->OnClicked.Broadcast();
			TestReboundStart(*Row->GetOption(1));
		});

		It("replays the rebound on the selected plate without a broadcast", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingRowWidgetTestListener* Listener = Listen(*Row);
			Row->GetOption(0)->Btn_Hit->OnClicked.Broadcast();
			TestReboundStart(*Row->GetOption(0));
			TestEqual(TEXT("broadcasts"), Listener->Changes.Num(), 0);
		});
	});

	Describe("confirm", [this]()
	{
		It("keeps the selection when the selected option is highlighted", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingRowWidgetTestListener* Listener = Listen(*Row);
			Row->EnterFocusPath();
			Row->Hit->OnClicked.Broadcast();
			Row->Hit->OnClicked.Broadcast();
			TestEqual(TEXT("selected"), Row->SelectedIndex, 0);
			TestEqual(TEXT("broadcasts"), Listener->Changes.Num(), 0);
			TestReboundStart(*Row->GetOption(0));
		});

		It("gives an unselected option the Active label colour only while it is held", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->EnterFocusPath();
			Navigate(*Row, EUINavigation::Right);
			Row->Hit->OnPressed.Broadcast();
			TestOptionStates(*Row, ESKKBUIState::Active, ESKKBUIState::Active);
			Row->Hit->OnReleased.Broadcast();
			TestOptionStates(*Row, ESKKBUIState::Active, ESKKBUIState::Default);
		});

		It("selects the highlighted option and broadcasts once", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingRowWidgetTestListener* Listener = Listen(*Row);
			Row->EnterFocusPath();
			Navigate(*Row, EUINavigation::Right);
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Row]() { Row->Hit->OnClicked.Broadcast(); });
			TestEqual(TEXT("selected"), Row->SelectedIndex, 1);
			TestTrue(TEXT("broadcast values"), Listener->Changes == TArray<int32>({ 1 }));
			TestTrue(TEXT("sound"), Requested == TArray<ESKKBUISound>({ ESKKBUISound::Confirm }));
			TestReboundStart(*Row->GetOption(1));
		});

		It("holds the highlighted option pink while pressed and restores it on release", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			USKKBSettingOptionWidgetTestDouble* Selected = Row->GetOption(0);
			Row->Hit->OnPressed.Broadcast();
			Selected->RunTick(1.f);
			TestEqual(TEXT("held flash"), Selected->Flash->GetRenderOpacity(), 1.f);
			TestEqual(TEXT("held scale"), Selected->Body->GetRenderTransform().Scale.X, (double)Selected->Motion.PressScale, 0.0001);
			TestEqual(TEXT("selected while held"), Row->SelectedIndex, 0);
			Row->Hit->OnReleased.Broadcast();
			TestEqual(TEXT("released flash"), Selected->Flash->GetRenderOpacity(), 0.f);
			TestEqual(TEXT("released scale"), Selected->Body->GetRenderTransform().Scale.X, 1.0);
		});

	});

	Describe("feedback", [this]()
	{
		It("does not animate when the owner sets the selection", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			Row->SetSelectedIndex(1);
			TestEqual(TEXT("flash"), Row->GetOption(1)->Flash->GetRenderOpacity(), 0.f);
		});
	});

	Describe("option", [this]()
	{
		It("starts with no outline, no flash and scale 1", [this]()
		{
			USKKBSettingOptionWidgetTestDouble* Option = MakeRow()->GetOption(0);
			TestTrue(TEXT("outline"), Option->Outline->GetVisibility() == ESlateVisibility::Hidden);
			TestEqual(TEXT("flash"), Option->Flash->GetRenderOpacity(), 0.f);
			TestEqual(TEXT("scale"), Option->Body->GetRenderTransform().Scale.X, 1.0);
		});

		It("shrinks the body and stays pink while pressed", [this]()
		{
			USKKBSettingOptionWidgetTestDouble* Option = MakeRow()->GetOption(0);
			Option->Btn_Hit->OnPressed.Broadcast();
			TestEqual(TEXT("flash at the start"), Option->Flash->GetRenderOpacity(), 1.f);
			Option->RunTick(1.f);
			TestEqual(TEXT("flash while held"), Option->Flash->GetRenderOpacity(), 1.f);
			TestEqual(TEXT("scale"), Option->Body->GetRenderTransform().Scale.X, (double)Option->Motion.PressScale, 0.0001);
		});

		It("returns the body to scale 1 when the pointer leaves while pressed", [this]()
		{
			USKKBSettingOptionWidgetTestDouble* Option = MakeRow()->GetOption(0);
			Option->Btn_Hit->OnPressed.Broadcast();
			Option->RunTick(Option->Motion.PressSeconds);
			Option->Btn_Hit->OnUnhovered.Broadcast();
			TestEqual(TEXT("scale"), Option->Body->GetRenderTransform().Scale.X, 1.0);
			TestEqual(TEXT("flash"), Option->Flash->GetRenderOpacity(), 0.f);
		});

		It("restores its colour and scale as soon as the press is released", [this]()
		{
			USKKBSettingOptionWidgetTestDouble* Option = MakeRow()->GetOption(0);
			Option->Btn_Hit->OnPressed.Broadcast();
			Option->RunTick(Option->Motion.PressSeconds);
			Option->Btn_Hit->OnReleased.Broadcast();
			TestEqual(TEXT("flash"), Option->Flash->GetRenderOpacity(), 0.f);
			TestEqual(TEXT("scale"), Option->Body->GetRenderTransform().Scale.X, 1.0);
		});

		It("ignores the click of a press that was left, also when the pointer comes back", [this]()
		{
			USKKBSettingOptionWidgetTestDouble* Option = MakeRow()->GetOption(0);
			int32 Clicks = 0;
			Option->OnClicked.BindLambda([&Clicks]() { ++Clicks; });
			Option->Btn_Hit->OnPressed.Broadcast();
			Option->Btn_Hit->OnUnhovered.Broadcast();
			Option->Btn_Hit->OnHovered.Broadcast();
			Option->Btn_Hit->OnClicked.Broadcast();
			TestEqual(TEXT("clicks after leaving"), Clicks, 0);
			Option->Btn_Hit->OnPressed.Broadcast();
			Option->Btn_Hit->OnClicked.Broadcast();
			TestEqual(TEXT("clicks of a new press"), Clicks, 1);
		});

		It("reports the hover", [this]()
		{
			USKKBSettingOptionWidgetTestDouble* Option = MakeRow()->GetOption(0);
			TArray<bool> Hovers;
			Option->OnHoverChanged.BindLambda([&Hovers](bool bHovered) { Hovers.Add(bHovered); });
			Option->Btn_Hit->OnHovered.Broadcast();
			Option->Btn_Hit->OnUnhovered.Broadcast();
			TestTrue(TEXT("hovers"), Hovers == TArray<bool>({ true, false }));
		});

	});

	Describe("navigation", [this]()
	{
		It("sets custom Left and Right rules on the hit button", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			const UWidgetNavigation* Navigation = Row->Hit->Navigation;
			TestNotNull(TEXT("navigation"), Navigation);
			if (Navigation)
			{
				TestTrue(TEXT("left"), Navigation->Left.Rule == EUINavigationRule::Custom);
				TestTrue(TEXT("right"), Navigation->Right.Rule == EUINavigationRule::Custom);
			}
		});

		It("returns the hit button so the focus stays", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			TestTrue(TEXT("left"), Navigate(*Row, EUINavigation::Left) == Row->Hit);
			TestTrue(TEXT("right"), Navigate(*Row, EUINavigation::Right) == Row->Hit);
		});

		It("plays Focus Move when the focus arrives by navigation only", [this]()
		{
			USKKBSettingRowWidgetTestDouble* Row = MakeRow();
			const TArray<ESKKBUISound> ByNavigation = CaptureSoundRequests([Row]() { Row->EnterFocusPath(EFocusCause::Navigation); });
			TestTrue(TEXT("navigation"), ByNavigation == TArray<ESKKBUISound>({ ESKKBUISound::FocusMove }));
			Row->LeaveFocusPath();
			const TArray<ESKKBUISound> Directly = CaptureSoundRequests([Row]() { Row->EnterFocusPath(EFocusCause::SetDirectly); });
			TestEqual(TEXT("set directly"), Directly.Num(), 0);
		});
	});
}

#endif

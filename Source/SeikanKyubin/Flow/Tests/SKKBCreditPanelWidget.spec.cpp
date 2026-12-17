#include "Misc/AutomationTest.h"
#include "UI/Sound/SKKBUISoundProfile.h"

#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Flow/Tests/SKKBCreditPanelWidgetTestDouble.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Input/SKKBPadState.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBCreditPanelTest
{
	USKKBCreditPanelWidgetTestDouble* MakePanel()
	{
		USKKBCreditPanelWidgetTestDouble* Panel = NewObject<USKKBCreditPanelWidgetTestDouble>(GetTransientPackage());
		Panel->Assemble();
		return Panel;
	}
}

BEGIN_DEFINE_SPEC(FSKKBCreditPanelWidgetSpec, "SKKB.CreditPanel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBCreditPanelWidgetSpec)

void FSKKBCreditPanelWidgetSpec::Define()
{
	using namespace SKKBCreditPanelTest;

	Describe("mapping", [this]()
	{
		It("takes Esc and the gamepad B as back keys, not P or the Menu button", [this]()
		{
			TestTrue(TEXT("Esc"), USKKBCreditPanelWidget::IsBackKey(EKeys::Escape));
			TestTrue(TEXT("B"), USKKBCreditPanelWidget::IsBackKey(EKeys::Gamepad_FaceButton_Right));
			TestFalse(TEXT("P"), USKKBCreditPanelWidget::IsBackKey(EKeys::P));
			TestFalse(TEXT("Menu"), USKKBCreditPanelWidget::IsBackKey(EKeys::Gamepad_Special_Right));
		});
	});

	Describe("opening", [this]()
	{
		It("focuses the Back button", [this]()
		{
			USKKBCreditPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			Panel->OnOpened();
			TestTrue(TEXT("focus"), Panel->GetInitialFocus() == static_cast<UWidget*>(Panel->Btn_Back->GetHit()));
		});
	});

	Describe("back", [this]()
	{
		It("asks to go back on the release of Esc and of B, not on the press", [this]()
		{
			USKKBCreditPanelWidgetTestDouble* Panel = MakePanel();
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

		It("ignores a release without its press", [this]()
		{
			USKKBCreditPanelWidgetTestDouble* Panel = MakePanel();
			int32 Requests = 0;
			Panel->OnBackRequested.AddLambda([&Requests]() { ++Requests; });
			Panel->ReleaseKey(EKeys::Escape);
			Panel->PressKey(EKeys::P);
			Panel->ReleaseKey(EKeys::P);
			Panel->PressKey(EKeys::Gamepad_Special_Right);
			Panel->ReleaseKey(EKeys::Gamepad_Special_Right);
			TestEqual(TEXT("no request"), Requests, 0);
		});

		It("asks to go back on a click of Back", [this]()
		{
			USKKBCreditPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			int32 Requests = 0;
			Panel->OnBackRequested.AddLambda([&Requests]() { ++Requests; });
			Panel->Btn_Back->OnClicked.Broadcast();
			TestEqual(TEXT("requests"), Requests, 1);
		});
	});

	Describe("scrolling", [this]()
	{
		It("scrolls continuously with RS, ignores drift and clamps both ends", [this]()
		{
			USKKBCreditPanelWidgetTestDouble* Panel = MakePanel();
			UScrollBox* Scroll = Panel->Scroll_Body;
			USpacer* Content = NewObject<USpacer>(Scroll);
			Content->SetSize(FVector2D(100.f, 1000.f));
			Scroll->AddChild(Content);
			const TSharedRef<SWidget> SlateScroll = Scroll->TakeWidget();
			SlateScroll->SlatePrepass(1.f);
			const float End = Scroll->GetScrollOffsetOfEnd();
			TestTrue(TEXT("scrollable content"), End > 200.f);

			TArray<ESKKBUISound> Sounds;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Sounds](ESKKBUISound Event) { Sounds.Add(Event); });
			FSKKBPadState Pad;
			Pad.ReportAxis(EKeys::Gamepad_RightY, -1.f);
			Panel->ScrollFromPad(Pad, 0.05f);
			const float First = Scroll->GetScrollOffset();
			TestTrue(TEXT("RS down"), First > 0.f);
			Panel->ScrollFromPad(Pad, 0.05f);
			TestEqual(TEXT("held RS"), Scroll->GetScrollOffset(), 2.f * First);
			Pad.ReportAxis(EKeys::Gamepad_RightY, 0.05f);
			Panel->ScrollFromPad(Pad, 0.05f);
			TestEqual(TEXT("deadzone"), Scroll->GetScrollOffset(), 2.f * First);
			Pad.ReportAxis(EKeys::Gamepad_RightY, 1.f);
			Panel->ScrollFromPad(Pad, 0.05f);
			TestEqual(TEXT("RS up"), Scroll->GetScrollOffset(), First);
			Panel->ScrollFromPad(Pad, 0.1f);
			TestEqual(TEXT("top"), Scroll->GetScrollOffset(), 0.f);
			Scroll->SetScrollOffset(End - 1.f);
			Pad.ReportAxis(EKeys::Gamepad_RightY, 0.f);
			Pad.ReportAxis(EKeys::Gamepad_LeftY, -1.f);
			Panel->ScrollFromPad(Pad, 0.05f);
			TestEqual(TEXT("LS reaches bottom"), Scroll->GetScrollOffset(), End);
			Panel->ScrollFromPad(Pad, 0.2f);
			SKKBUISound::OnRequested().Remove(Handle);
			TestEqual(TEXT("throttle and boundaries"), Sounds, TArray<ESKKBUISound>({ ESKKBUISound::ScrollStep,
				ESKKBUISound::ScrollStep, ESKKBUISound::ScrollBoundary, ESKKBUISound::ScrollBoundary }));
			Scroll->ReleaseSlateResources(true);
		});

		It("handles the scroll keys without asking to go back", [this]()
		{
			USKKBCreditPanelWidgetTestDouble* Panel = MakePanel();
			Panel->RunConstruct();
			int32 Requests = 0;
			Panel->OnBackRequested.AddLambda([&Requests]() { ++Requests; });
			TestTrue(TEXT("Up"), Panel->PressKey(EKeys::Up).IsEventHandled());
			TestTrue(TEXT("Down"), Panel->PressKey(EKeys::Down).IsEventHandled());
			TestTrue(TEXT("PageUp"), Panel->PressKey(EKeys::PageUp).IsEventHandled());
			TestTrue(TEXT("PageDown"), Panel->PressKey(EKeys::PageDown).IsEventHandled());
			TestEqual(TEXT("no back"), Requests, 0);
		});
	});
}

#endif

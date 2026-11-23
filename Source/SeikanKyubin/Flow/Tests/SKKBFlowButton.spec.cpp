#include "Misc/AutomationTest.h"

#include "Flow/SKKBFlowButton.h"
#include "Flow/Tests/SKKBFlowButtonTestListener.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Widgets/SWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBFlowButtonSpec, "SKKB.Flow.Button",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	int32 ClicksAfterAcceptKey(bool bLocked)
	{
		USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
		Button->bLocked = bLocked;
		USKKBFlowButtonTestListener* Listener = NewObject<USKKBFlowButtonTestListener>(Button);
		Button->OnClicked.AddDynamic(Listener, &USKKBFlowButtonTestListener::OnClicked);

		const TSharedRef<SWidget> SlateButton = Button->TakeWidget();
		const FKeyEvent AcceptKey(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
		SlateButton->OnKeyDown(FGeometry(), AcceptKey);
		SlateButton->OnKeyUp(FGeometry(), AcceptKey);
		return Listener->ClickCount;
	}

END_DEFINE_SPEC(FSKKBFlowButtonSpec)

void FSKKBFlowButtonSpec::Define()
{
	Describe("state resolution", [this]()
	{
		It("is Normal when unlocked, unselected and not pressed", [this]()
		{
			TestEqual(TEXT("state"), ResolveFlowButtonState(false, false, false), ESKKBFlowButtonState::Normal);
		});

		It("is Pressed when unlocked, unselected and pressed", [this]()
		{
			TestEqual(TEXT("state"), ResolveFlowButtonState(false, false, true), ESKKBFlowButtonState::Pressed);
		});

		It("is Selected when unlocked, selected and not pressed", [this]()
		{
			TestEqual(TEXT("state"), ResolveFlowButtonState(false, true, false), ESKKBFlowButtonState::Selected);
		});

		It("is Pressed when unlocked, selected and pressed", [this]()
		{
			TestEqual(TEXT("state"), ResolveFlowButtonState(false, true, true), ESKKBFlowButtonState::Pressed);
		});

		It("is Locked when locked and unselected, pressed or not", [this]()
		{
			TestEqual(TEXT("not pressed"), ResolveFlowButtonState(true, false, false), ESKKBFlowButtonState::Locked);
			TestEqual(TEXT("pressed"), ResolveFlowButtonState(true, false, true), ESKKBFlowButtonState::Locked);
		});

		It("is LockedSelected when locked and selected, pressed or not", [this]()
		{
			TestEqual(TEXT("not pressed"), ResolveFlowButtonState(true, true, false), ESKKBFlowButtonState::LockedSelected);
			TestEqual(TEXT("pressed"), ResolveFlowButtonState(true, true, true), ESKKBFlowButtonState::LockedSelected);
		});
	});

	Describe("lift", [this]()
	{
		// The prototype's translateZ values (1920x1080 stage units): 2cqw, 0.6cqw, 0.8cqw.
		It("has the prototype's lift for each state", [this]()
		{
			const USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			TestEqual(TEXT("Normal"), Button->GetLook(ESKKBFlowButtonState::Normal).Lift, 0.f);
			TestEqual(TEXT("Selected"), Button->GetLook(ESKKBFlowButtonState::Selected).Lift, 38.4f);
			TestEqual(TEXT("Pressed"), Button->GetLook(ESKKBFlowButtonState::Pressed).Lift, 11.52f);
			TestEqual(TEXT("Locked"), Button->GetLook(ESKKBFlowButtonState::Locked).Lift, 0.f);
			TestEqual(TEXT("LockedSelected"), Button->GetLook(ESKKBFlowButtonState::LockedSelected).Lift, 15.36f);
		});

		It("returns the look of the current state from RefreshLook", [this]()
		{
			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			TestEqual(TEXT("not selected"), Button->RefreshLook(false).Lift, 0.f);
			TestEqual(TEXT("selected"), Button->RefreshLook(true).Lift, 38.4f);
			Button->bLocked = true;
			TestEqual(TEXT("locked selected"), Button->RefreshLook(true).Lift, 15.36f);
		});
	});

	Describe("click", [this]()
	{
		It("fires OnClicked when unlocked", [this]()
		{
			TestEqual(TEXT("click count"), ClicksAfterAcceptKey(false), 1);
		});

		It("does not fire OnClicked when locked", [this]()
		{
			TestEqual(TEXT("click count"), ClicksAfterAcceptKey(true), 0);
		});
	});
}

#endif

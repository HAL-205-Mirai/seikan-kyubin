#include "Misc/AutomationTest.h"

#include "Flow/SKKBFlowButton.h"
#include "Flow/Tests/SKKBFlowButtonTestListener.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSettings.h"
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

	Describe("theme tokens", [this]()
	{
		const FLinearColor Orange(1.f, 0.2f, 0.f, 0.8f);
		const FLinearColor Azure(0.f, 0.2f, 1.f, 0.5f);

		It("takes the colours of a look's tokens from the palette", [this, Orange, Azure]()
		{
			UThemePaletteAsset* Palette = NewObject<UThemePaletteAsset>(GetTransientPackage());
			Palette->Swatches.Add({TEXT("orange"), Orange});
			Palette->Swatches.Add({TEXT("azure"), Azure});
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(Palette));

			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			Button->NormalLook.BackgroundToken = TEXT("orange");
			Button->NormalLook.ContentToken = TEXT("azure");
			Button->RefreshLook(false);
			TestEqual(TEXT("background"), Button->GetBackgroundColor(), Orange);
			TestEqual(TEXT("content"), Button->GetColorAndOpacity(), Azure);
		});

		It("keeps the look's own colours when its tokens are None", [this, Orange, Azure]()
		{
			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			Button->NormalLook = FSKKBFlowButtonLook(Orange, NAME_None, Azure, NAME_None, 0.f);
			Button->RefreshLook(false);
			TestEqual(TEXT("background"), Button->GetBackgroundColor(), Orange);
			TestEqual(TEXT("content"), Button->GetColorAndOpacity(), Azure);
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

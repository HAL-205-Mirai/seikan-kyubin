#include "Misc/AutomationTest.h"

#include "Flow/SKKBFlowButton.h"
#include "Flow/Tests/SKKBFlowButtonTestListener.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Plate/SKKBButtonStyle.h"
#include "UI/Plate/SKKBPlate.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"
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

	const FLinearColor Orange{1.f, 0.2f, 0.f, 0.8f};
	const FLinearColor Azure{0.f, 0.2f, 1.f, 0.5f};

	UThemePaletteAsset* MakePalette()
	{
		UThemePaletteAsset* Palette = NewObject<UThemePaletteAsset>(GetTransientPackage());
		Palette->Swatches.Accent = Orange;
		Palette->Swatches.Sub = Azure;
		return Palette;
	}

	USKKBPlateStyle* MakePlateStyle(float FillOpacity)
	{
		USKKBPlateStyle* PlateStyle = NewObject<USKKBPlateStyle>(GetTransientPackage());
		PlateStyle->Fill.bEnabled = true;
		PlateStyle->Fill.Token = TEXT("accent");
		PlateStyle->Fill.Opacity = FillOpacity;
		return PlateStyle;
	}

	USKKBButtonStyle* MakeStyle()
	{
		USKKBButtonStyle* Style = NewObject<USKKBButtonStyle>(GetTransientPackage());
		Style->Normal.Plate = MakePlateStyle(0.5f);
		Style->Normal.ContentToken = TEXT("sub");
		Style->Selected.Plate = MakePlateStyle(1.f);
		Style->Selected.Lift = ESKKBLift::Selected;
		Style->Pressed.Lift = ESKKBLift::Pressed;
		Style->Locked.Lift = ESKKBLift::Panel;
		Style->LockedSelected.Lift = ESKKBLift::LockedSelected;
		return Style;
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

	Describe("style", [this]()
	{
		It("returns the look of the current state from RefreshLook", [this]()
		{
			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			Button->Style = MakeStyle();
			TestEqual(TEXT("not selected"), Button->RefreshLook(false).Lift, ESKKBLift::None);
			TestEqual(TEXT("selected"), Button->RefreshLook(true).Lift, ESKKBLift::Selected);
			Button->bLocked = true;
			TestEqual(TEXT("locked"), Button->RefreshLook(false).Lift, ESKKBLift::Panel);
			TestEqual(TEXT("locked selected"), Button->RefreshLook(true).Lift, ESKKBLift::LockedSelected);
		});

		It("has a look for the pressed state", [this]()
		{
			TestEqual(TEXT("pressed"), MakeStyle()->GetLook(ESKKBFlowButtonState::Pressed).Lift, ESKKBLift::Pressed);
		});

		It("returns an empty look without a style", [this]()
		{
			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			TestEqual(TEXT("lift"), Button->RefreshLook(true).Lift, ESKKBLift::None);
			TestEqual(TEXT("background alpha"), Button->GetBackgroundColor().A, 0.f);
		});

		It("takes the content colour from the look's token, and its own background from the fill of the look's plate style", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());

			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			Button->Style = MakeStyle();
			Button->RefreshLook(false);
			TestEqual(TEXT("content"), Button->GetColorAndOpacity(), Azure);
			TestEqual(TEXT("background"), Button->GetBackgroundColor(), FLinearColor(Orange.R, Orange.G, Orange.B, Orange.A * 0.5f));
		});

		It("leaves the background to its plate and moves the plate to the plate style of each state in the transition time of the style profile", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			ProfileGuard.Profile->Motion.TransitionSec = 0.12f;

			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			Button->Style = MakeStyle();
			USKKBPlate* Plate = NewObject<USKKBPlate>(GetTransientPackage());
			Button->SetPlate(Plate);

			Button->RefreshLook(false);
			TestEqual(TEXT("background alpha"), Button->GetBackgroundColor().A, 0.f);
			TestEqual(TEXT("plate fill at once on the first look"), Plate->GetParams().Color(ESKKBPlateColor::Fill).A, Orange.A * 0.5f);

			Button->RefreshLook(true);
			TestEqual(TEXT("plate fill right after the change"), Plate->GetParams().Color(ESKKBPlateColor::Fill).A, Orange.A * 0.5f);
			Plate->Advance(0.06f);
			TestEqual(TEXT("plate fill halfway"), Plate->GetParams().Color(ESKKBPlateColor::Fill).A, Orange.A * 0.75f, 1e-4f);
			Plate->Advance(1.f);
			TestEqual(TEXT("plate fill at the end"), Plate->GetParams().Color(ESKKBPlateColor::Fill).A, Orange.A);
		});

		It("shears its content against the slant of the style profile when the look's plate style is slanted, unless Slant Content is off", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			ProfileGuard.Profile->Shape.SlantDeg = 10.f;

			USKKBFlowButton* Button = NewObject<USKKBFlowButton>(GetTransientPackage());
			Button->Style = MakeStyle();
			Button->Style->Normal.Plate->bSlanted = true;
			UButton* Content = NewObject<UButton>(Button);
			Button->SetContent(Content);

			Button->RefreshLook(false);
			TestEqual(TEXT("shear with a slanted plate"), Content->GetRenderTransform().Shear, FVector2D(-10., 0.));

			Button->bSlantContent = false;
			Button->RefreshLook(false);
			TestEqual(TEXT("shear with Slant Content off"), Content->GetRenderTransform().Shear, FVector2D::ZeroVector);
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

#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Button/Tests/SKKBButtonWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"
#include "ViewFlowTiltBox.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBButtonWidgetTest
{
	constexpr float TopElevation = 40.f;
	constexpr float LowElevation = 10.f;

	USKKBButtonWidgetTestDouble* MakeButton()
	{
		USKKBButtonWidgetTestDouble* Button = NewObject<USKKBButtonWidgetTestDouble>(GetTransientPackage());
		Button->Assemble();
		Button->RunInitialized();
		return Button;
	}

	void SetTestElevations(USKKBButtonWidgetTestDouble& Button)
	{
		Button.Elevation.Focus = ESKKBElevation::Top;
		Button.Elevation.Active = ESKKBElevation::Low;
		Button.Elevation.DisabledFocus = ESKKBElevation::Low;
	}

	void SetOneSecondTransition(USKKBButtonWidgetTestDouble& Button)
	{
		Button.ElevationTransition.bOverrideSeconds = true;
		Button.ElevationTransition.OverrideSeconds = 1.f;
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

BEGIN_DEFINE_SPEC(FSKKBButtonWidgetSpec, "SKKB.Button",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;

	void TestState(const TCHAR* What, ESKKBUIState Actual, ESKKBUIState Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s is %d, expected %d"), What, static_cast<int32>(Actual), static_cast<int32>(Expected)), Actual == Expected);
	}
END_DEFINE_SPEC(FSKKBButtonWidgetSpec)

void FSKKBButtonWidgetSpec::Define()
{
	using namespace SKKBButtonWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
		ProfileGuard->Profile->Shape.Elevation.Top = TopElevation;
		ProfileGuard->Profile->Shape.Elevation.Low = LowElevation;
		MotionGuard = MakeUnique<FSKKBMotionProfileTestGuard>();
	});

	AfterEach([this]()
	{
		MotionGuard.Reset();
		ProfileGuard.Reset();
	});

	Describe("state", [this]()
	{
		It("resolves every input combination, with Disabled first, then pressed, then focused", [this]()
		{
			TestState(TEXT("idle"), ResolveUIState(false, false, false), ESKKBUIState::Default);
			TestState(TEXT("focused"), ResolveUIState(false, true, false), ESKKBUIState::Focus);
			TestState(TEXT("pressed"), ResolveUIState(false, false, true), ESKKBUIState::Active);
			TestState(TEXT("focused and pressed"), ResolveUIState(false, true, true), ESKKBUIState::Active);
			TestState(TEXT("disabled"), ResolveUIState(true, false, false), ESKKBUIState::Disabled);
			TestState(TEXT("disabled and focused"), ResolveUIState(true, true, false), ESKKBUIState::DisabledFocus);
			TestState(TEXT("disabled and pressed"), ResolveUIState(true, false, true), ESKKBUIState::Disabled);
			TestState(TEXT("disabled, focused and pressed"), ResolveUIState(true, true, true), ESKKBUIState::DisabledFocus);
		});

		It("follows the focus path, the press of the hit button and the Disabled prop", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			TestState(TEXT("start"), Button->GetUIState(), ESKKBUIState::Default);
			Button->EnterFocusPath();
			TestState(TEXT("focus path entered"), Button->GetUIState(), ESKKBUIState::Focus);
			Button->Hit->OnPressed.Broadcast();
			TestState(TEXT("pressed"), Button->GetUIState(), ESKKBUIState::Active);
			Button->Hit->OnReleased.Broadcast();
			TestState(TEXT("released"), Button->GetUIState(), ESKKBUIState::Focus);
			Button->SetDisabled(true);
			TestState(TEXT("disabled"), Button->GetUIState(), ESKKBUIState::DisabledFocus);
			Button->LeaveFocusPath();
			TestState(TEXT("focus path left"), Button->GetUIState(), ESKKBUIState::Disabled);
			Button->SetDisabled(false);
			TestState(TEXT("enabled"), Button->GetUIState(), ESKKBUIState::Default);
		});

		It("tells the state to the boxes of its own tree, nested ones too, and not to the boxes of a user widget inside it", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestDouble* Nested = NewObject<USKKBButtonWidgetTestDouble>(GetTransientPackage());
			Nested->Assemble();
			Button->Root->AddChild(Nested);
			Button->RunConstruct();
			Nested->RunConstruct();

			Button->EnterFocusPath();
			TestState(TEXT("outer box"), Button->OuterBox->GetState(), ESKKBUIState::Focus);
			TestState(TEXT("inner box"), Button->InnerBox->GetState(), ESKKBUIState::Focus);
			TestState(TEXT("box of the nested user widget"), Nested->OuterBox->GetState(), ESKKBUIState::Default);
		});

		It("shows the state of the props at construct", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			Button->bDisabled = true;
			Button->RunConstruct();
			TestState(TEXT("outer box"), Button->OuterBox->GetState(), ESKKBUIState::Disabled);
			TestState(TEXT("inner box"), Button->InnerBox->GetState(), ESKKBUIState::Disabled);
		});

		It("ignores Preview State in a running game", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			Button->PreviewState = ESKKBUIState::Focus;
			Button->RunPreConstruct();
			Button->RunConstruct();
			TestState(TEXT("outer box"), Button->OuterBox->GetState(), ESKKBUIState::Default);
			TestEqual(TEXT("elevation"), Button->GetShownElevation(), 0.f);
		});

#if WITH_EDITOR
		It("snaps every box and the elevation to Preview State at design time", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			SetTestElevations(*Button);
			Button->SetDesignerFlags(EWidgetDesignFlags::Designing);
			Button->PreviewState = ESKKBUIState::Focus;
			Button->RunPreConstruct();
			TestState(TEXT("outer box"), Button->OuterBox->GetState(), ESKKBUIState::Focus);
			TestState(TEXT("inner box"), Button->InnerBox->GetState(), ESKKBUIState::Focus);
			TestEqual(TEXT("elevation"), Button->GetShownElevation(), TopElevation);
		});
#endif
	});

	Describe("click", [this]()
	{
		It("fires On Clicked when the hit button is clicked", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestListener* Listener = NewObject<USKKBButtonWidgetTestListener>(GetTransientPackage());
			Button->OnClicked.AddDynamic(Listener, &USKKBButtonWidgetTestListener::OnClicked);
			Button->Hit->OnClicked.Broadcast();
			TestEqual(TEXT("click count"), Listener->ClickCount, 1);
		});

		It("fires On Clicked while Disabled, and leaves the hit button enabled for navigation", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestListener* Listener = NewObject<USKKBButtonWidgetTestListener>(GetTransientPackage());
			Button->OnClicked.AddDynamic(Listener, &USKKBButtonWidgetTestListener::OnClicked);
			Button->SetDisabled(true);
			Button->Hit->OnClicked.Broadcast();
			TestEqual(TEXT("click count"), Listener->ClickCount, 1);
			TestTrue(TEXT("hit button enabled"), Button->Hit->GetIsEnabled());
		});
	});

	Describe("sound", [this]()
	{
		It("requests Click Disabled when a disabled button is clicked", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestListener* Listener = NewObject<USKKBButtonWidgetTestListener>(GetTransientPackage());
			Button->OnClicked.AddDynamic(Listener, &USKKBButtonWidgetTestListener::OnClicked);
			Button->SetDisabled(true);
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Button]() { Button->Hit->OnClicked.Broadcast(); });
			TestTrue(TEXT("requests are exactly [ClickDisabled]"), Requested == TArray<ESKKBUISound>{ ESKKBUISound::ClickDisabled });
		});

		It("requests Click Invalid when an enabled button with no listener is clicked", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Button]() { Button->Hit->OnClicked.Broadcast(); });
			TestTrue(TEXT("requests are exactly [ClickInvalid]"), Requested == TArray<ESKKBUISound>{ ESKKBUISound::ClickInvalid });
		});

		It("requests Confirm by default when an enabled button with a listener is clicked", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestListener* Listener = NewObject<USKKBButtonWidgetTestListener>(GetTransientPackage());
			Button->OnClicked.AddDynamic(Listener, &USKKBButtonWidgetTestListener::OnClicked);
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Button]() { Button->Hit->OnClicked.Broadcast(); });
			TestTrue(TEXT("requests are exactly [Confirm]"), Requested == TArray<ESKKBUISound>{ ESKKBUISound::Confirm });
		});

		It("requests the Click Sound of the button when it is set", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestListener* Listener = NewObject<USKKBButtonWidgetTestListener>(GetTransientPackage());
			Button->OnClicked.AddDynamic(Listener, &USKKBButtonWidgetTestListener::OnClicked);
			Button->ClickSound = ESKKBUISound::Back;
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Button]() { Button->Hit->OnClicked.Broadcast(); });
			TestTrue(TEXT("requests are exactly [Back]"), Requested == TArray<ESKKBUISound>{ ESKKBUISound::Back });
		});

		It("requests Focus Move when the focus path is entered by navigation", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Button]() { Button->EnterFocusPath(EFocusCause::Navigation); });
			TestTrue(TEXT("requests are exactly [FocusMove]"), Requested == TArray<ESKKBUISound>{ ESKKBUISound::FocusMove });
		});

		It("requests nothing when the focus path is entered by a direct set", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			const TArray<ESKKBUISound> Requested = CaptureSoundRequests([Button]() { Button->EnterFocusPath(EFocusCause::SetDirectly); });
			TestEqual(TEXT("request count"), Requested.Num(), 0);
		});
	});

	Describe("props", [this]()
	{
		It("pushes label, index text and icon to the bound parts through the setters", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			UTexture2D* Texture = NewObject<UTexture2D>(GetTransientPackage());
			Button->SetLabel(FText::FromString(TEXT("TUTORIAL")));
			Button->SetIndexText(FText::FromString(TEXT("02")));
			Button->SetIcon(Texture);
			TestEqual(TEXT("label"), Button->Txt_Label->GetText().ToString(), FString(TEXT("TUTORIAL")));
			TestEqual(TEXT("index"), Button->Txt_Index->GetText().ToString(), FString(TEXT("02")));
			TestTrue(TEXT("icon"), Button->Img_Icon->GetBrush().GetResourceObject() == Texture);
		});

		It("pushes the props at pre construct, so that the designer shows them", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			UTexture2D* Texture = NewObject<UTexture2D>(GetTransientPackage());
			Button->Label = FText::FromString(TEXT("DATA"));
			Button->IndexText = FText::FromString(TEXT("03"));
			Button->Icon = Texture;
			Button->RunPreConstruct();
			TestEqual(TEXT("label"), Button->Txt_Label->GetText().ToString(), FString(TEXT("DATA")));
			TestEqual(TEXT("index"), Button->Txt_Index->GetText().ToString(), FString(TEXT("03")));
			TestTrue(TEXT("icon"), Button->Img_Icon->GetBrush().GetResourceObject() == Texture);
		});

		It("leaves the image as authored when there is no icon", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			UTexture2D* Authored = NewObject<UTexture2D>(GetTransientPackage());
			Button->Img_Icon->SetBrushResourceObject(Authored);
			Button->SetIcon(nullptr);
			Button->RunPreConstruct();
			TestTrue(TEXT("icon"), Button->Img_Icon->GetBrush().GetResourceObject() == Authored);
		});

		It("gives the hit button a style that draws nothing in any state and has no padding", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			const FButtonStyle& Style = Button->Hit->GetStyle();
			TestTrue(TEXT("normal"), Style.Normal.DrawAs == ESlateBrushDrawType::NoDrawType);
			TestTrue(TEXT("hovered"), Style.Hovered.DrawAs == ESlateBrushDrawType::NoDrawType);
			TestTrue(TEXT("pressed"), Style.Pressed.DrawAs == ESlateBrushDrawType::NoDrawType);
			TestTrue(TEXT("disabled"), Style.Disabled.DrawAs == ESlateBrushDrawType::NoDrawType);
			TestEqual(TEXT("normal padding"), Style.NormalPadding, FMargin(0.f));
			TestEqual(TEXT("pressed padding"), Style.PressedPadding, FMargin(0.f));
		});
	});

	Describe("elevation", [this]()
	{
		It("starts at the token of the Default state and reaches the token of the new state after the transition", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			SetTestElevations(*Button);
			Button->RunConstruct();
			TestEqual(TEXT("at construct"), Button->GetShownElevation(), 0.f);

			Button->EnterFocusPath();
			TestEqual(TEXT("right after the change"), Button->GetShownElevation(), 0.f);
			Button->AdvanceElevation(1.f);
			TestEqual(TEXT("after the transition"), Button->GetShownElevation(), TopElevation);
		});

		It("blends with the duration of the token", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			SetTestElevations(*Button);
			Button->RunConstruct();
			const float TokenSeconds = MotionGuard->Profile->Duration.Fast;
			Button->EnterFocusPath();
			Button->AdvanceElevation(TokenSeconds * 0.5f);
			TestEqual(TEXT("halfway"), Button->GetShownElevation(), TopElevation * 0.5f, 1e-3f);
			Button->AdvanceElevation(TokenSeconds * 0.5f);
			TestEqual(TEXT("done"), Button->GetShownElevation(), TopElevation, 1e-3f);
		});

		It("lets an override of the seconds win over the token", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			SetTestElevations(*Button);
			Button->ElevationTransition.bOverrideSeconds = true;
			Button->ElevationTransition.OverrideSeconds = 2.f;
			Button->RunConstruct();
			const float TokenSeconds = MotionGuard->Profile->Duration.Fast;
			Button->EnterFocusPath();
			Button->AdvanceElevation(TokenSeconds);
			TestEqual(TEXT("after the duration of the token"), Button->GetShownElevation(), TopElevation * TokenSeconds / 2.f, 1e-3f);
		});

		It("continues from the shown value when the state changes halfway, with no jump", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			SetTestElevations(*Button);
			SetOneSecondTransition(*Button);
			Button->RunConstruct();
			Button->EnterFocusPath();
			Button->AdvanceElevation(0.5f);
			TestEqual(TEXT("halfway up"), Button->GetShownElevation(), TopElevation * 0.5f, 1e-3f);

			Button->LeaveFocusPath();
			TestEqual(TEXT("right after the interruption"), Button->GetShownElevation(), TopElevation * 0.5f, 1e-3f);
			Button->AdvanceElevation(0.5f);
			TestEqual(TEXT("halfway down from the shown value"), Button->GetShownElevation(), TopElevation * 0.25f, 1e-3f);
			Button->AdvanceElevation(0.5f);
			TestEqual(TEXT("back at None"), Button->GetShownElevation(), 0.f, 1e-3f);
		});

		It("does not restart the blend when the new state has the same elevation", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			SetTestElevations(*Button);
			SetOneSecondTransition(*Button);
			Button->RunConstruct();
			Button->EnterFocusPath();
			Button->AdvanceElevation(0.5f);
			Button->SetDisabled(false);
			Button->AdvanceElevation(0.5f);
			TestEqual(TEXT("done on time"), Button->GetShownElevation(), TopElevation, 1e-3f);
		});
	});

	Describe("tilt box", [this]()
	{
		It("is the parent of the button", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			UViewFlowTiltBox* Tilt = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Tilt->AddChild(Button);
			TestTrue(TEXT("tilt box"), Button->FindTiltBox() == Tilt);
		});

		It("is found through panels between the button and the tilt box", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			USKKBButtonWidgetTestDouble* Container = MakeButton();
			Container->Root->AddChild(Button);
			UViewFlowTiltBox* Tilt = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Tilt->AddChild(Container);
			TestTrue(TEXT("tilt box"), Button->FindTiltBox() == Tilt);
		});

		It("is found from the root of a widget tree through the user widget that owns the tree", [this]()
		{
			USKKBButtonWidgetTestDouble* Owner = NewObject<USKKBButtonWidgetTestDouble>(GetTransientPackage());
			Owner->WidgetTree = NewObject<UWidgetTree>(Owner, TEXT("WidgetTree"));
			USKKBButtonWidgetTestDouble* Button = NewObject<USKKBButtonWidgetTestDouble>(Owner->WidgetTree);
			Button->Assemble();
			Owner->WidgetTree->RootWidget = Button;
			UViewFlowTiltBox* Tilt = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Tilt->AddChild(Owner);
			TestTrue(TEXT("tilt box"), Button->FindTiltBox() == Tilt);
		});

		It("is none when the button sits in no tilt box", [this]()
		{
			USKKBButtonWidgetTestDouble* Button = MakeButton();
			TestNull(TEXT("tilt box"), Button->FindTiltBox());
		});
	});
}

#endif

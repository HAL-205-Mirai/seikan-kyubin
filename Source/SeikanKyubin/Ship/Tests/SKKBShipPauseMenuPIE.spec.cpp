#include "Misc/AutomationTest.h"

// The test plays the map in the editor (PIE), which only an editor build has; FEndPlayMapCommand lives in UnrealEd.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/UI/FlightText.h"
#include "Flight/UI/FlightWidgets.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "GameFramework/PlayerController.h"
#include "Ship/SKKBShipPawn.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "Widgets/SWidget.h"

namespace SKKBShipPauseMenuPIE
{
	/** The map the game starts on; the test plays it as it ships. */
	const TCHAR* const MapPath = TEXT("/Game/World/L_SolarSystem");

	/** Wall-clock bounds of the waits, in seconds. */
	constexpr double PieStartTimeoutSeconds = 60.0;
	constexpr double ShipTimeoutSeconds = 30.0;
	constexpr double PieEndTimeoutSeconds = 30.0;

	/** What the latent commands pass to each other; weak, because PIE tears its objects down. */
	struct FRun
	{
		TWeakObjectPtr<ASKKBPlayerController> Controller;
		TWeakObjectPtr<ASKKBShipPawn> Ship;
		TWeakObjectPtr<UPauseMenuWidget> Menu;

		/** Set when the wait gave up; the checks then have nothing to look at. */
		bool bGaveUp = false;
	};

	/** The first PIE world, or null while PIE has not created one. */
	UWorld* FindPieWorld()
	{
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** True when Widget and every widget above it is visible: a hidden row hides everything it holds. */
	bool IsShownInMenu(const UWidget* Widget)
	{
		for (const UWidget* Current = Widget; Current; Current = Current->GetParent())
		{
			if (!Current->IsVisible())
			{
				return false;
			}
		}
		return true;
	}

	/** Waits for the PIE world's first player controller to own a pawn, within a wall-clock bound. */
	class FWaitForShipCommand : public IAutomationLatentCommand
	{
	public:
		FWaitForShipCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
			: Test(InTest)
			, Run(InRun)
		{
		}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (StartSeconds < 0.0)
			{
				StartSeconds = Now;
			}

			if (UWorld* World = FindPieWorld())
			{
				if (PieSeenSeconds < 0.0)
				{
					PieSeenSeconds = Now;
				}
				APlayerController* Controller = World->GetFirstPlayerController();
				if (Controller && Controller->GetPawn())
				{
					Run->Controller = Cast<ASKKBPlayerController>(Controller);
					Run->Ship = Cast<ASKKBShipPawn>(Controller->GetPawn());
					return true;
				}
				if (Now - PieSeenSeconds > ShipTimeoutSeconds)
				{
					Test->AddError(FString::Printf(TEXT("the PIE world's first player controller had no pawn after %.0f s"), ShipTimeoutSeconds));
					Run->bGaveUp = true;
					return true;
				}
			}
			else if (Now - StartSeconds > PieStartTimeoutSeconds)
			{
				Test->AddError(FString::Printf(TEXT("no PIE world after %.0f s"), PieStartTimeoutSeconds));
				Run->bGaveUp = true;
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
		double StartSeconds = -1.0;
		double PieSeenSeconds = -1.0;
	};

	/** Waits until the PIE session has ended, so the next test does not start inside it. */
	class FWaitForPieEndCommand : public IAutomationLatentCommand
	{
	public:
		explicit FWaitForPieEndCommand(FAutomationTestBase* InTest)
			: Test(InTest)
		{
		}

		virtual bool Update() override
		{
			const double Now = FPlatformTime::Seconds();
			if (StartSeconds < 0.0)
			{
				StartSeconds = Now;
			}
			if (!FindPieWorld())
			{
				return true;
			}
			if (Now - StartSeconds > PieEndTimeoutSeconds)
			{
				Test->AddError(FString::Printf(TEXT("the PIE session had not ended after %.0f s"), PieEndTimeoutSeconds));
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase* Test;
		double StartSeconds = -1.0;
	};

	/** Opens the pause menu and lets one frame pass, so the controller's input mode has focused it. */
	class FOpenMenuCommand : public IAutomationLatentCommand
	{
	public:
		FOpenMenuCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
			: Test(InTest)
			, Run(InRun)
		{
		}

		virtual bool Update() override
		{
			if (bOpened)
			{
				return true;
			}
			bOpened = true;
			if (ASKKBPlayerController* const PC = Run->Controller.Get())
			{
				PC->OpenPauseMenu();
				Run->Menu = PC->GetPauseMenu();
			}
			return false; // the next tick: the input mode has applied the focus
		}

	private:
		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
		bool bOpened = false;
	};

	/** The plugin ship's menu: language, graphics and resume only, focus on the language row. */
	class FCheckPluginShipMenuCommand : public IAutomationLatentCommand
	{
	public:
		FCheckPluginShipMenuCommand(FAutomationTestBase* InTest, TSharedRef<FRun> InRun)
			: Test(InTest)
			, Run(InRun)
		{
		}

		virtual bool Update() override
		{
			if (!Run->bGaveUp)
			{
				Check();
			}
			return true;
		}

	private:
		void Check()
		{
			ASKKBPlayerController* const PC = Run->Controller.Get();
			ASKKBShipPawn* const Ship = Run->Ship.Get();
			UPauseMenuWidget* const Menu = Run->Menu.Get();
			if (!Test->TestNotNull(TEXT("the first player controller"), PC)
				|| !Test->TestNotNull(TEXT("the pause menu opened"), Menu)
				|| !Test->TestNotNull(TEXT("the pawn is an ASKKBShipPawn"), Ship))
			{
				return;
			}
			Test->TestTrue(TEXT("the session plays L_SolarSystem"), PC->GetWorld()->GetOutermost()->GetName().EndsWith(TEXT("L_SolarSystem")));

			// a. The menu opens on the language in play, and its d-pad steps go language, Auto, resume and back.
			const UFlightInputSettings* const Settings = PC->GetFlightInputSettings();
			if (!Test->TestNotNull(TEXT("the flight input settings"), Settings))
			{
				return;
			}
			const EFlightLanguage Language = Settings->GetLanguage();
			const bool bJapanese = Language == EFlightLanguage::Japanese;
			Test->TestEqualSensitive(TEXT("the menu opens on the language in play"), Menu->GetFocusedLabel(), FlightText::LanguageName(Language));
			const TArray<FString> GraphicsLabels = bJapanese
				? TArray<FString>{TEXT("自動"), TEXT("低"), TEXT("中"), TEXT("高")}
				: TArray<FString>{TEXT("Auto"), TEXT("Low"), TEXT("Medium"), TEXT("High")};
			Test->TestEqualSensitive(TEXT("down from the language reaches Auto"), Menu->NavigateFocus(EUINavigation::Down), GraphicsLabels[0]);
			Test->TestEqualSensitive(TEXT("down again reaches resume"), Menu->NavigateFocus(EUINavigation::Down),
				FlightText::Get(EFlightText::Resume, Language));
			Test->TestEqualSensitive(TEXT("up from resume reaches Auto"), Menu->NavigateFocus(EUINavigation::Up), GraphicsLabels[0]);
			Test->TestEqualSensitive(TEXT("up again reaches the language in play"), Menu->NavigateFocus(EUINavigation::Up),
				FlightText::LanguageName(Language));

			// The focus marker is the frame MakeButton wraps each button in: white on the focused row, transparent on
			// every other row, so it reads on the selected row's accent fill too.
			const FLinearColor FocusFrameColor(1.f, 1.f, 1.f, 0.85f);
			const FString FocusedLabel = Menu->GetFocusedLabel();
			const UBorder* FocusedFrame = nullptr;
			const UBorder* UnfocusedFrame = nullptr;
			int32 FocusFrameCount = 0;
			Menu->WidgetTree->ForEachWidget([&](UWidget* Widget)
			{
				const UButton* Button = Cast<UButton>(Widget);
				const UBorder* Frame = Button ? Cast<UBorder>(Button->GetParent()) : nullptr;
				if (!Frame)
				{
					return;
				}
				if (Frame->GetBrushColor().A > 0.f)
				{
					++FocusFrameCount;
					const UTextBlock* Label = Cast<UTextBlock>(Button->GetContent());
					if (Label && Label->GetText().ToString() == FocusedLabel)
					{
						FocusedFrame = Frame;
					}
				}
				else if (!UnfocusedFrame)
				{
					UnfocusedFrame = Frame;
				}
			});
			if (Test->TestNotNull(TEXT("the focused row's frame"), FocusedFrame)
				&& Test->TestNotNull(TEXT("another row's frame"), UnfocusedFrame))
			{
				Test->TestTrue(TEXT("the focused row's frame is the focus colour"),
					FocusedFrame->GetBrushColor().Equals(FocusFrameColor));
				Test->TestTrue(TEXT("an unfocused row's frame is transparent"),
					UnfocusedFrame->GetBrushColor().Equals(FLinearColor::Transparent));
			}
			Test->TestEqual(TEXT("exactly one row carries the focus frame"), FocusFrameCount, 1);

			// b. Every effectively visible widget, walked in layout order: a widget counts only when it and every
			// ancestor are visible, and its Slate widget is what actually takes focus. Exactly the two language
			// buttons, the four graphics buttons and Resume can take focus; the title is a text block that cannot.
			const FString Title = FlightText::Get(EFlightText::Paused, Language);
			TArray<FString> FocusableLabels;
			UWidget* TitleWidget = nullptr;
			int32 TitleCount = 0;
			bool bEveryShownWidgetBuilt = true;
			Menu->WidgetTree->ForEachWidget([&](UWidget* Widget)
			{
				if (!IsShownInMenu(Widget))
				{
					return;
				}
				const TSharedPtr<SWidget> SlateWidget = Widget->GetCachedWidget();
				if (!SlateWidget.IsValid())
				{
					bEveryShownWidgetBuilt = false;
					return;
				}
				if (SlateWidget->SupportsKeyboardFocus())
				{
					const UButton* Button = Cast<UButton>(Widget);
					const UTextBlock* Label = Button ? Cast<UTextBlock>(Button->GetContent()) : nullptr;
					FocusableLabels.Add(Label ? Label->GetText().ToString() : Widget->GetClass()->GetName());
				}
				if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
				{
					if (!Cast<UButton>(Text->GetParent()) && Text->GetText().ToString() == Title)
					{
						TitleWidget = Widget; // a button's own label is not a separate control
						++TitleCount;
					}
				}
			});
			Test->TestTrue(TEXT("every shown widget has a Slate widget"), bEveryShownWidgetBuilt);

			const TArray<FString> ExpectedFocusable = {
				FlightText::LanguageName(EFlightLanguage::English),
				FlightText::LanguageName(EFlightLanguage::Japanese),
				GraphicsLabels[0], GraphicsLabels[1], GraphicsLabels[2], GraphicsLabels[3],
				FlightText::Get(EFlightText::Resume, Language),
			};
			Test->TestEqual(TEXT("the focusable control count"), FocusableLabels.Num(), ExpectedFocusable.Num());
			for (int32 Index = 0; Index < FMath::Min(FocusableLabels.Num(), ExpectedFocusable.Num()); ++Index)
			{
				Test->TestEqualSensitive(*FString::Printf(TEXT("focusable control %d in layout order"), Index),
					FocusableLabels[Index], ExpectedFocusable[Index]);
			}

			Test->TestEqual(TEXT("the title shows once, as text"), TitleCount, 1);
			if (Test->TestNotNull(TEXT("the title is a shown text block"), TitleWidget))
			{
				const TSharedPtr<SWidget> TitleSlate = TitleWidget->GetCachedWidget();
				Test->TestTrue(TEXT("the title has a Slate widget"), TitleSlate.IsValid());
				Test->TestFalse(TEXT("the title cannot take focus"), TitleSlate.IsValid() && TitleSlate->SupportsKeyboardFocus());
			}
		}

		FAutomationTestBase* Test;
		TSharedRef<FRun> Run;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBShipPauseMenuInPIETest, "SKKB.Ship.PauseMenuPIE",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSKKBShipPauseMenuInPIETest::RunTest(const FString& Parameters)
{
	using namespace SKKBShipPauseMenuPIE;

	// In the editor AutomationOpenMap loads the map and starts a PIE session on it, then queues a wait for the match
	// to start. Starting PIE again here would end that session and leave a second one running after the test.
	if (!AutomationOpenMap(MapPath))
	{
		AddError(FString::Printf(TEXT("could not open %s"), MapPath));
		return false;
	}

	const TSharedRef<FRun> Run = MakeShared<FRun>();
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForShipCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FOpenMenuCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FCheckPluginShipMenuCommand(this, Run));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPieEndCommand(this));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
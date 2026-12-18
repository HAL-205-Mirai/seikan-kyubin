#include "Misc/AutomationTest.h"

#include "Blueprint/WidgetNavigation.h"
#include "Components/Button.h"
#include "Flight/Input/FlightInputSettings.h"
#include "Flight/Tests/UI/PauseMenuWidgetTestDouble.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Components/Tests/SKKBSettingOptionWidgetTestDouble.h"
#include "UI/Components/Tests/SKKBSettingRowWidgetTestDouble.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FPauseMenuWidgetSpec, "SKKB.Flight.UI.PauseMenuWidget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;

	UPauseMenuWidgetTestDouble* MakeMenu() const
	{
		UPauseMenuWidgetTestDouble* Menu = NewObject<UPauseMenuWidgetTestDouble>(GetTransientPackage());
		Menu->Assemble();
		return Menu;
	}
END_DEFINE_SPEC(FPauseMenuWidgetSpec)

void FPauseMenuWidgetSpec::Define()
{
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

	It("focuses the hit button of Resume when it opens", [this]()
	{
		UPauseMenuWidgetTestDouble* Menu = MakeMenu();
		TestTrue(TEXT("Resume's hit button"), Menu->GetInitialFocus() == Menu->Btn_Resume->GetHit());
	});

	Describe("rows", [this]()
	{
		It("show the stored values when the menu opens", [this]()
		{
			UPauseMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->OnOpened();
			TestEqual(TEXT("not inverted"), Menu->GetInvertRow()->SelectedIndex, UPauseMenuWidget::OffOptionIndex);
			TestEqual(TEXT("windowed"), Menu->GetFullscreenRow()->SelectedIndex, UPauseMenuWidget::OffOptionIndex);

			Menu->Settings->SetInvertPitch(true);
			Menu->bFullscreen = true;
			Menu->OnOpened();
			TestEqual(TEXT("inverted"), Menu->GetInvertRow()->SelectedIndex, UPauseMenuWidget::OnOptionIndex);
			TestEqual(TEXT("full screen"), Menu->GetFullscreenRow()->SelectedIndex, UPauseMenuWidget::OnOptionIndex);
		});

		It("write the Y inversion the player picks", [this]()
		{
			UPauseMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->GetInvertRow()->GetOption(UPauseMenuWidget::OnOptionIndex)->Btn_Hit->OnClicked.Broadcast();
			TestTrue(TEXT("inverted"), Menu->Settings->IsPitchInverted());
			Menu->GetInvertRow()->GetOption(UPauseMenuWidget::OffOptionIndex)->Btn_Hit->OnClicked.Broadcast();
			TestFalse(TEXT("normal"), Menu->Settings->IsPitchInverted());
		});

		It("write the full screen mode the player picks", [this]()
		{
			UPauseMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			Menu->GetFullscreenRow()->GetOption(UPauseMenuWidget::OnOptionIndex)->Btn_Hit->OnClicked.Broadcast();
			TestTrue(TEXT("full screen"), Menu->bFullscreen);
			Menu->GetFullscreenRow()->GetOption(UPauseMenuWidget::OffOptionIndex)->Btn_Hit->OnClicked.Broadcast();
			TestFalse(TEXT("windowed"), Menu->bFullscreen);
		});

		It("do not write a setting when they only show it", [this]()
		{
			UPauseMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->Settings->SetInvertPitch(true);
			Menu->bFullscreen = true;
			Menu->RunConstruct();
			Menu->OnOpened();
			TestTrue(TEXT("still inverted"), Menu->Settings->IsPitchInverted());
			TestTrue(TEXT("still full screen"), Menu->bFullscreen);
		});
	});

	It("fades in when it opens and out when it closes", [this]()
	{
		const float HalfFade = USKKBMotionProfile::Get().Duration.Medium / 2.f;
		UPauseMenuWidgetTestDouble* Menu = MakeMenu();
		Menu->OnOpened();
		TestEqual(TEXT("starts hidden"), Menu->GetRenderOpacity(), 0.f);
		Menu->AdvanceFade(HalfFade);
		TestTrue(TEXT("half way in"), Menu->GetRenderOpacity() > 0.f && Menu->GetRenderOpacity() < 1.f);
		Menu->AdvanceFade(HalfFade * 2.f);
		TestEqual(TEXT("fully shown"), Menu->GetRenderOpacity(), 1.f);

		Menu->OnClosed();
		TestTrue(TEXT("closing"), Menu->IsClosing());
		TestTrue(TEXT("takes no clicks"), Menu->GetVisibility() == ESlateVisibility::HitTestInvisible);
		Menu->AdvanceFade(HalfFade);
		TestTrue(TEXT("half way out"), Menu->GetRenderOpacity() > 0.f && Menu->GetRenderOpacity() < 1.f);
		Menu->AdvanceFade(HalfFade * 2.f);
		TestEqual(TEXT("gone"), Menu->GetRenderOpacity(), 0.f);

		Menu->OnOpened();
		TestFalse(TEXT("open again"), Menu->IsClosing());
		TestTrue(TEXT("takes clicks again"), Menu->GetVisibility() == ESlateVisibility::SelfHitTestInvisible);
	});

	Describe("navigation rules", [this]()
	{
		const auto TestRule = [this](const TCHAR* What, const FWidgetNavigationData& Data, EUINavigationRule Rule, const UWidget* Target)
		{
			TestTrue(What, Data.Rule == Rule && Data.Widget.Get() == Target);
		};

		It("links the rows and the buttons as the menu reads", [this, TestRule]()
		{
			UPauseMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			UButton* Invert = Menu->Row_InvertY->GetHit();
			UButton* Fullscreen = Menu->Row_Fullscreen->GetHit();
			UButton* Resume = Menu->Btn_Resume->GetHit();
			UButton* Quit = Menu->Btn_Quit->GetHit();
			TestRule(TEXT("Y up"), Invert->Navigation->Up, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Resume down"), Resume->Navigation->Down, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Resume left"), Resume->Navigation->Left, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Resume right"), Resume->Navigation->Right, EUINavigationRule::Explicit, Quit);
			TestRule(TEXT("Quit down"), Quit->Navigation->Down, EUINavigationRule::Stop, nullptr);
			TestRule(TEXT("Quit left"), Quit->Navigation->Left, EUINavigationRule::Explicit, Resume);
			TestRule(TEXT("Quit right"), Quit->Navigation->Right, EUINavigationRule::Stop, nullptr);

			const auto TestColumn = [this, Menu, Invert, Fullscreen](const TCHAR* What, UButton* Action, int32 Column)
			{
				TestTrue(FString::Printf(TEXT("%s up"), What), Action->Navigation->Up.CustomDelegate.Execute(EUINavigation::Up) == Fullscreen);
				Menu->GetFullscreenRow()->EnterFocusPath();
				TestEqual(FString::Printf(TEXT("%s: full screen option"), What), Menu->Row_Fullscreen->GetHighlightedIndex(), Column);
				TestTrue(FString::Printf(TEXT("%s up twice"), What), Fullscreen->Navigation->Up.CustomDelegate.Execute(EUINavigation::Up) == Invert);
				Menu->GetInvertRow()->EnterFocusPath();
				TestEqual(FString::Printf(TEXT("%s: Y option"), What), Menu->Row_InvertY->GetHighlightedIndex(), Column);
				TestTrue(FString::Printf(TEXT("%s: back down"), What), Invert->Navigation->Down.CustomDelegate.Execute(EUINavigation::Down) == Fullscreen);
				Menu->GetFullscreenRow()->EnterFocusPath();
				TestTrue(FString::Printf(TEXT("%s: back down twice"), What), Fullscreen->Navigation->Down.CustomDelegate.Execute(EUINavigation::Down) == Action);
			};
			TestColumn(TEXT("Resume"), Resume, UPauseMenuWidget::OnOptionIndex);
			TestColumn(TEXT("Quit"), Quit, UPauseMenuWidget::OffOptionIndex);
		});

		It("keeps the left and right steps of the rows", [this]()
		{
			UPauseMenuWidgetTestDouble* Menu = MakeMenu();
			Menu->RunConstruct();
			for (const UButton* Hit : { Menu->Row_InvertY->GetHit(), Menu->Row_Fullscreen->GetHit() })
			{
				TestTrue(TEXT("left"), Hit->Navigation->Left.Rule == EUINavigationRule::Custom);
				TestTrue(TEXT("right"), Hit->Navigation->Right.Rule == EUINavigationRule::Custom);
			}
		});
	});
}

#endif

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "MVVMSubsystem.h"
#include "UI/Hud/SKKBHudScoreViewModel.h"
#include "UI/Hud/SKKBHudScoreWidget.h"
#include "UI/Hud/SKKBHudWidget.h"
#include "View/MVVMView.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudScoreBindingSpec, "SKKB.Hud.Score.Binding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBHudScoreBindingSpec)

void FSKKBHudScoreBindingSpec::Define()
{
#if WITH_EDITOR
	It("hands WBP_Hud's score viewmodel to the SCORE widget, whose View Binding drives TargetScore", [this]()
	{
		// Without a local player, UMG skips NativeOnInitialized, which is where the MVVM view is created.
		UWidgetBlueprintGeneratedClass* HudGenerated = Cast<UWidgetBlueprintGeneratedClass>(LoadClass<USKKBHudWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_Hud.WBP_Hud_C")));
		UWidgetBlueprintGeneratedClass* ScoreGenerated = Cast<UWidgetBlueprintGeneratedClass>(LoadClass<USKKBHudScoreWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudScore.WBP_HudScore_C")));
		if (!TestTrue(TEXT("generated classes"), HudGenerated && ScoreGenerated))
		{
			return;
		}
		const bool bHudInitBefore = HudGenerated->bCanCallInitializedWithoutPlayerContext;
		const bool bScoreInitBefore = ScoreGenerated->bCanCallInitializedWithoutPlayerContext;
		HudGenerated->bCanCallInitializedWithoutPlayerContext = true;
		ScoreGenerated->bCanCallInitializedWithoutPlayerContext = true;
		ON_SCOPE_EXIT
		{
			HudGenerated->bCanCallInitializedWithoutPlayerContext = bHudInitBefore;
			ScoreGenerated->bCanCallInitializedWithoutPlayerContext = bScoreInitBefore;
		};

		USKKBHudWidget* Hud = CreateWidget<USKKBHudWidget>(GEditor->GetEditorWorldContext().World(), HudGenerated);
		const TSharedRef<SWidget> HudSlate = Hud->TakeWidget();
		USKKBHudScoreWidget* Score = Hud->WidgetTree->FindWidget<USKKBHudScoreWidget>(TEXT("Score"));
		UMVVMView* View = Score ? UMVVMSubsystem::GetViewFromUserWidget(Score) : nullptr;
		if (!TestNotNull(TEXT("SCORE view"), View))
		{
			return;
		}
		USKKBHudScoreViewModel* ViewModel = Cast<USKKBHudScoreViewModel>(View->GetViewModel(TEXT("Score")).GetObject());
		if (!TestNotNull(TEXT("viewmodel handed to SCORE by the hud"), ViewModel))
		{
			return;
		}

		ViewModel->SetScore(2400.0);
		View->ExecuteViewModelBindings(TEXT("Score"));
		TestEqual(TEXT("target score"), Score->TargetScore, 2400.0);
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS

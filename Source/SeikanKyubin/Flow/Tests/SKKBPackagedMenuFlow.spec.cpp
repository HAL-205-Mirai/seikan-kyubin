#include "Misc/AutomationTest.h"

// A packaged-game smoke test: an editor build has no cooked menu to prove, so the test exists only without WITH_EDITOR.
#if WITH_DEV_AUTOMATION_TESTS && !WITH_EDITOR

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "ViewFlowDirector.h"

namespace SKKBPackagedMenuFlow
{
	constexpr double SettleTimeoutS = 30.0;
	constexpr double PanelRevealS = 1.5;
	constexpr double HudSettleS = 5.0;
	constexpr uint32 ReturnKeyCode = 13;

	AViewFlowDirector* FindDirector()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::Game && Context.World())
			{
				for (TActorIterator<AViewFlowDirector> It(Context.World()); It; ++It)
				{
					return *It;
				}
			}
		}
		return nullptr;
	}

	void AddWaitForSettledView(FAutomationTestBase* Test, const FName View, const double TimeoutS = SettleTimeoutS)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Test, View, TimeoutS, StartS = TOptional<double>()]() mutable
		{
			const double NowS = FPlatformTime::Seconds();
			StartS = StartS.Get(NowS);
			const AViewFlowDirector* Director = FindDirector();
			if (Director && Director->GetCurrentView() == View && !Director->IsTransitioning())
			{
				return true;
			}
			if (NowS - StartS.GetValue() > TimeoutS)
			{
				Test->AddError(FString::Printf(TEXT("View '%s' not reached in %.0f s: current '%s', target '%s'"), *View.ToString(), TimeoutS,
					Director ? *Director->GetCurrentView().ToString() : TEXT("no director"),
					Director ? *Director->GetTargetView().ToString() : TEXT("no director")));
				return true;
			}
			return false;
		}));
	}

	void AddWait(const double DurationS)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([DurationS, StartS = TOptional<double>()]() mutable
		{
			const double NowS = FPlatformTime::Seconds();
			StartS = StartS.Get(NowS);
			return NowS - StartS.GetValue() >= DurationS;
		}));
	}

	void AddCaptureWithUI(const FString& Name)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Name]()
		{
			FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / Name + TEXT(".png"), true, false);
			return true;
		}));
		AddWait(0.5);
	}

	void AddPressEnter()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]()
		{
			FSlateApplication& Slate = FSlateApplication::Get();
			const FKeyEvent Enter(EKeys::Enter, FModifierKeysState(), Slate.GetUserIndexForKeyboard(), false, ReturnKeyCode, ReturnKeyCode);
			Slate.ProcessKeyDownEvent(Enter);
			Slate.ProcessKeyUpEvent(Enter);
			return true;
		}));
	}

	void AddViewStep(FAutomationTestBase* Test, const FName View, const double TimeoutS = SettleTimeoutS)
	{
		AddWaitForSettledView(Test, View, TimeoutS);
		AddWait(PanelRevealS);
		AddCaptureWithUI(TEXT("menu_") + View.ToString());
	}
}

// Run it with a short round, e.g. -ini:Game:[/Script/SeikanKyubin.SKKBGameRoundSettings]:RoundDurationS=15.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBPackagedMenuFlowTest, "SeikanKyubin.Packaged.MenuFlow",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FSKKBPackagedMenuFlowTest::RunTest(const FString& Parameters)
{
	using namespace SKKBPackagedMenuFlow;
	AddViewStep(this, TEXT("Main"));
	AddPressEnter();
	AddViewStep(this, TEXT("pregame"));
	AddPressEnter();
	AddViewStep(this, TEXT("gameplay"));
	AddWait(HudSettleS);
	AddCaptureWithUI(TEXT("menu_gameplay_hud"));
	AddViewStep(this, TEXT("Ending"), GetDefault<USKKBGameRoundSettings>()->RoundDurationS + SettleTimeoutS);
	AddPressEnter();
	AddViewStep(this, TEXT("Main"));
	return true;
}

#endif

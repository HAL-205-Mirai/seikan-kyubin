#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "UI/ViewFlowStageWidget.h"
#include "UI/ViewFlowUISubsystem.h"
#include "ViewFlowDirector.h"

#if !UE_BUILD_SHIPPING

namespace
{
	/** The first director in the world, or null with the refusal in Out. */
	AViewFlowDirector* FindDirector(UWorld* World, FOutputDevice& Out, const TCHAR* Command)
	{
		if (!World || !World->IsGameWorld())
		{
			Out.Logf(TEXT("%s: PIE or a game world only"), Command);
			return nullptr;
		}
		for (TActorIterator<AViewFlowDirector> It(World); It; ++It)
		{
			return *It;
		}
		Out.Logf(TEXT("%s: no ViewFlow director in this world"), Command);
		return nullptr;
	}

	void NextCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (AViewFlowDirector* Director = FindDirector(World, Out, TEXT("viewflow.Next")))
		{
			Director->Next();
		}
	}

	void GoCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (Args.Num() != 1)
		{
			Out.Logf(TEXT("Usage: viewflow.Go <View>"));
			return;
		}
		if (AViewFlowDirector* Director = FindDirector(World, Out, TEXT("viewflow.Go")))
		{
			Director->GoTo(FName(*Args[0]));
		}
	}

	void SnapCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (Args.Num() != 1)
		{
			Out.Logf(TEXT("Usage: viewflow.Snap <View>"));
			return;
		}
		if (AViewFlowDirector* Director = FindDirector(World, Out, TEXT("viewflow.Snap")))
		{
			Director->Snap(FName(*Args[0]));
		}
	}

	void ListCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		const AViewFlowDirector* Director = FindDirector(World, Out, TEXT("viewflow.List"));
		if (!Director)
		{
			return;
		}
		if (!Director->Flow)
		{
			Out.Logf(TEXT("viewflow.List: the director has no Flow asset"));
			return;
		}
		for (const FViewFlowView& View : Director->Flow->Views)
		{
			Out.Logf(TEXT("view %s: next %s, cover %.2f%s"), *View.Id.ToString(), *View.NextView.ToString(), View.Cover,
				View.SubjectPose.bControlled ? TEXT(", controls subject") : TEXT(""));
		}
		Out.Logf(TEXT("current %s, target %s, transitioning %s, u %.3f, cover %.3f"), *Director->GetCurrentView().ToString(),
			*Director->GetTargetView().ToString(), Director->IsTransitioning() ? TEXT("yes") : TEXT("no"),
			Director->GetTransitionU(), Director->GetCover());
	}

	void StageOutlineCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (Args.Num() != 1)
		{
			Out.Logf(TEXT("Usage: viewflow.StageOutline 0|1"));
			return;
		}
		if (!FindDirector(World, Out, TEXT("viewflow.StageOutline")))
		{
			return;
		}
		const ULocalPlayer* LocalPlayer = World->GetFirstLocalPlayerFromController();
		UViewFlowUISubsystem* UI = LocalPlayer ? LocalPlayer->GetSubsystem<UViewFlowUISubsystem>() : nullptr;
		if (UViewFlowStageWidget* Stage = UI ? UI->GetOrCreateStage() : nullptr)
		{
			Stage->SetDebugOutline(FCString::Atoi(*Args[0]) != 0);
		}
		else
		{
			Out.Logf(TEXT("viewflow.StageOutline: no stage"));
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice NextConsoleCommand(
		TEXT("viewflow.Next"),
		TEXT("viewflow.Next: a timed transition to the current view's Next View."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&NextCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice GoConsoleCommand(
		TEXT("viewflow.Go"),
		TEXT("viewflow.Go <View>: a timed transition to the view."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&GoCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SnapConsoleCommand(
		TEXT("viewflow.Snap"),
		TEXT("viewflow.Snap <View>: goes to the view at once and runs no events."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SnapCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ListConsoleCommand(
		TEXT("viewflow.List"),
		TEXT("viewflow.List: the views, the current view, the transition progress and the cover."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ListCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice StageOutlineConsoleCommand(
		TEXT("viewflow.StageOutline"),
		TEXT("viewflow.StageOutline 0|1: shows or hides the outline of the stage's design-size frame."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&StageOutlineCommand));
}

#endif // !UE_BUILD_SHIPPING

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ViewFlowActions.h"
#include "ViewFlowAsset.h"
#include "ViewFlowInterfaces.h"
#include "ViewFlowDirector.h"
#include "ViewFlowRevealPanel.h"
#include "ViewFlowTestDoubles.generated.h"

/** Appends its label to a shared list when it runs, so a spec reads the order events ran in. */
UCLASS()
class UViewFlowRecordingAction : public UViewFlowAction
{
	GENERATED_BODY()

public:
	FString Label;
	TArray<FString>* Log = nullptr;

	virtual void Execute_Implementation(const FViewFlowActionContext& Context) override
	{
		if (Log)
		{
			Log->Add(Label);
		}
	}
};

/** A subject that remembers each SetFlowControlled and SetFlowSpeedScale call. */
UCLASS()
class AViewFlowTestPawn : public APawn, public IViewFlowControllable
{
	GENERATED_BODY()

public:
	TArray<bool> ControlCalls;
	TArray<float> SpeedScales;

	virtual void SetFlowControlled_Implementation(bool bControlled) override
	{
		ControlCalls.Add(bControlled);
	}

	virtual void SetFlowSpeedScale_Implementation(float Scale) override
	{
		SpeedScales.Add(Scale);
	}
};

/** A panel that remembers each SetFlowReveal call. */
UCLASS()
class UViewFlowTestPanel : public UViewFlowRevealPanel
{
	GENERATED_BODY()

public:
	struct FRevealCall
	{
		float Progress = 0.f;
		bool bInteractive = false;
	};

	TArray<FRevealCall> RevealCalls;

	virtual void SetFlowReveal(const float Progress, const bool bInteractive) override
	{
		RevealCalls.Add({Progress, bInteractive});
		Super::SetFlowReveal(Progress, bInteractive);
	}
};

/** A second panel class, so a spec can tell the panels of two views apart. */
UCLASS()
class UViewFlowTestPanelOther : public UViewFlowTestPanel
{
	GENERATED_BODY()
};

/** A director whose subject a spec supplies. */
UCLASS()
class AViewFlowTestDirector : public AViewFlowDirector
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<APawn> TestSubject;
	TArray<TWeakObjectPtr<AActor>> TestMenuActors;
	int32 CameraCuts = 0;
	int32 PanelCreations = 0;
	TMap<FName, UViewFlowTestPanel*> CreatedPanels;
	TArray<bool> LookContextCalls;
	FVector2D TestLook = FVector2D::ZeroVector;

	const FTickFunction& GetAdvanceTick() const
	{
		return AdvanceTick;
	}

	void EndPlayForTest()
	{
		EndPlay(EEndPlayReason::Destroyed);
	}

	/** The panel created for the view, or null when none was. */
	UViewFlowTestPanel* FindCreatedPanel(const FName View) const
	{
		UViewFlowTestPanel* const* Found = CreatedPanels.Find(View);
		return Found ? *Found : nullptr;
	}

protected:
	virtual UViewFlowRevealPanel* CreatePanel(const TSubclassOf<UViewFlowRevealPanel> PanelClass) override
	{
		++PanelCreations;
		UViewFlowRevealPanel* Panel = CreateWidget<UViewFlowRevealPanel>(GetWorld(), PanelClass);
		// A spec gives each view with a panel its own panel class, so the class names the view.
		const FViewFlowView* OwningView = Flow->Views.FindByPredicate([&](const FViewFlowView& View) { return View.Panel == PanelClass; });
		CreatedPanels.Add(OwningView ? OwningView->Id : NAME_None, Cast<UViewFlowTestPanel>(Panel));
		return Panel;
	}

	virtual APawn* GetSubject() const override
	{
		return TestSubject.Get();
	}

	virtual void CollectMenuActors(TArray<AActor*>& OutActors) const override
	{
		for (const TWeakObjectPtr<AActor>& Actor : TestMenuActors)
		{
			OutActors.Add(Actor.Get());
		}
	}

	virtual void CutCamera() override
	{
		++CameraCuts;
	}

	virtual void SetLookContextAdded(const bool bAdded) override
	{
		LookContextCalls.Add(bAdded);
	}

	virtual FVector2D ReadLook() const override
	{
		return TestLook;
	}
};

namespace ViewFlowTest
{
	/** One frame as the tick manager runs it: the advance tick, then the primary tick. */
	inline void StepFrame(AViewFlowDirector& Director, const float DeltaSec)
	{
		Director.TickAdvance(DeltaSec);
		Director.Tick(DeltaSec);
	}

	inline FViewFlowView MakeView(const TCHAR* Id, const TCHAR* NextView, const float Cover, const bool bControlled = false)
	{
		FViewFlowView View;
		View.Id = FName(Id);
		View.NextView = FName(NextView);
		View.Cover = Cover;
		View.SubjectPose.bControlled = bControlled;
		return View;
	}
}

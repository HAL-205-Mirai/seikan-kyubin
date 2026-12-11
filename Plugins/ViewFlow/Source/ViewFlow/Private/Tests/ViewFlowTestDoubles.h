#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/Pawn.h"
#include "ViewFlowActions.h"
#include "ViewFlowAsset.h"
#include "ViewFlowInterfaces.h"
#include "ViewFlowDirector.h"
#include "UI/ViewFlowRevealPanel.h"
#include "ViewFlowSettings.h"
#include "UI/ViewFlowStageWidget.h"
#include "UI/ViewFlowUISubsystem.h"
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

	struct FFillCall
	{
		FName Target;
		float Progress = 0.f;
	};

	TArray<FRevealCall> RevealCalls;

	TArray<FFillCall> FillCalls;

	TArray<bool> IrisActiveCalls;

	/** What the panel reports as its default focus and as having focus, whether a focus attempt is taken, and each widget it was told to focus. */
	UWidget* TestDefaultFocus = nullptr;
	bool bTestHasFocus = false;
	bool bTestFocusTaken = true;
	TArray<UWidget*> FocusedWidgets;

	void SetLastFocusedForTest(UWidget* Widget)
	{
		LastFocusedWidget = Widget;
	}

	void TickForTest()
	{
		NativeTick(FGeometry(), 0.f);
	}

	virtual void SetFlowReveal_Implementation(const float Progress, const bool bInteractive) override
	{
		RevealCalls.Add({Progress, bInteractive});
		Super::SetFlowReveal_Implementation(Progress, bInteractive);
	}

	virtual UWidget* GetFlowDefaultFocus_Implementation() override
	{
		return TestDefaultFocus;
	}

protected:
	virtual bool HasFlowFocus() const override
	{
		return bTestHasFocus;
	}

	virtual bool FocusFlowWidget(UWidget* Widget) override
	{
		if (!Widget)
		{
			return false;
		}
		FocusedWidgets.Add(Widget);
		return bTestFocusTaken;
	}

public:

	virtual void SetFlowFill_Implementation(const FName Target, const float Progress) override
	{
		FillCalls.Add({Target, Progress});
	}

	virtual void SetFlowIrisActive_Implementation(const bool bActive) override
	{
		IrisActiveCalls.Add(bActive);
	}
};

/** A second panel class, so a spec can tell the panels of two views apart. */
UCLASS()
class UViewFlowTestPanelOther : public UViewFlowTestPanel
{
	GENERATED_BODY()
};

/** A third panel class, for a view that shows the world. */
UCLASS()
class UViewFlowTestPanelWorld : public UViewFlowTestPanel
{
	GENERATED_BODY()
};

/** The production panel, for a spec that must reach the implementations the test panel overrides. */
UCLASS()
class UViewFlowTestPlainPanel : public UViewFlowRevealPanel
{
	GENERATED_BODY()

public:
	void SetDefaultFocusForTest(UWidget* Widget)
	{
		DefaultFocus = Widget;
	}
};

/** A widget that implements the interface itself, as a Blueprint widget does, and remembers each call. */
UCLASS()
class UViewFlowTestRevealable : public UUserWidget, public IViewFlowRevealable
{
	GENERATED_BODY()

public:
	struct FRevealCall
	{
		float Progress = 0.f;
		bool bInteractive = false;
	};

	struct FFillCall
	{
		FName Target;
		float Progress = 0.f;
	};

	TArray<FRevealCall> RevealCalls;
	TArray<FFillCall> FillCalls;
	TArray<bool> IrisActiveCalls;

	virtual void SetFlowIrisActive_Implementation(const bool bActive) override
	{
		IrisActiveCalls.Add(bActive);
	}

	virtual void SetFlowReveal_Implementation(const float Progress, const bool bInteractive) override
	{
		RevealCalls.Add({Progress, bInteractive});
	}

	virtual void SetFlowFill_Implementation(const FName Target, const float Progress) override
	{
		FillCalls.Add({Target, Progress});
	}
};

/** A UI subsystem without a local player: it creates the stage in a world and adds nothing to a screen. */
UCLASS()
class UViewFlowTestUISubsystem : public UViewFlowUISubsystem
{
	GENERATED_BODY()

public:
	UWorld* TestWorld = nullptr;
	int32 StageCreations = 0;
	bool bUseProjectStageCreation = false;

	/** Keeps the engine from creating this class beside the real subsystem for every local player. */
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override
	{
		return false;
	}

protected:
	virtual UViewFlowStageWidget* CreateStage() override
	{
		++StageCreations;
		if (bUseProjectStageCreation)
		{
			return Super::CreateStage();
		}
		const TSubclassOf<UViewFlowStageWidget> StageClass = GetDefault<UViewFlowSettings>()->StageClass.LoadSynchronous();
		return CreateWidget<UViewFlowStageWidget>(TestWorld, StageClass);
	}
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

protected:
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

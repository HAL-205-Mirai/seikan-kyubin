#include "ViewFlowDirector.h"

#include "Blueprint/UserWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InputComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "ViewFlowActions.h"
#include "ViewFlowInterfaces.h"
#include "ViewFlowLog.h"
#include "ViewFlowMath.h"
#include "ViewFlowRevealPanel.h"

namespace
{
	TAutoConsoleVariable<int32> CVarBootToStart(
		TEXT("viewflow.BootToStart"),
		0,
		TEXT("Read when the director begins play. 1 runs the flow and enters the Start View; 0 leaves the director inert."),
		ECVF_Default);

#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<int32> CVarLogFrames(
		TEXT("viewflow.LogFrames"),
		0,
		TEXT("1 logs one line per frame after the frame's camera and menu scene are final: the flow's progress, the subject, its model's tilt, and the camera and the menu scene relative to the subject's yaw-only anchor."),
		ECVF_Default);
#endif

	constexpr int32 PanelViewportZOrder = 10;

	FTransform YawOnlyAnchorOf(const AActor& Actor)
	{
		return ViewFlowMath::YawOnlyAnchor(Actor.GetActorLocation(), Actor.GetActorRotation());
	}
}

void FViewFlowAdvanceTickFunction::ExecuteTick(const float DeltaTime, const ELevelTick TickType, const ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent)
{
	if (IsValid(Target) && TickType != LEVELTICK_ViewportsOnly)
	{
		Target->TickAdvance(DeltaTime * Target->CustomTimeDilation);
	}
}

FString FViewFlowAdvanceTickFunction::DiagnosticMessage()
{
	return IsValid(Target) ? Target->GetFullName() + TEXT("[AViewFlowDirector::TickAdvance]") : FString(TEXT("AViewFlowDirector::TickAdvance"));
}

AViewFlowDirector::AViewFlowDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;

	AdvanceTick.bCanEverTick = true;
	AdvanceTick.TickGroup = TG_PrePhysics;
}

void AViewFlowDirector::RegisterActorTickFunctions(const bool bRegister)
{
	Super::RegisterActorTickFunctions(bRegister);

	if (bRegister)
	{
		if (AdvanceTick.bCanEverTick)
		{
			AdvanceTick.Target = this;
			AdvanceTick.SetTickFunctionEnable(AdvanceTick.bStartWithTickEnabled || AdvanceTick.IsTickFunctionEnabled());
			AdvanceTick.RegisterTickFunction(GetLevel());
		}
	}
	else if (AdvanceTick.IsTickFunctionRegistered())
	{
		AdvanceTick.UnRegisterTickFunction();
	}
}

void AViewFlowDirector::BeginPlay()
{
	Super::BeginPlay();

	if (!ShouldRun())
	{
		UE_LOG(LogViewFlow, Log, TEXT("Inert: viewflow.BootToStart is 0."));
		BecomeInert();
		return;
	}
	if (!Flow)
	{
		UE_LOG(LogViewFlow, Warning, TEXT("%s has no Flow asset; nothing to run."), *GetName());
		BecomeInert();
		return;
	}
	Run.Phase = EViewFlowPhase::Starting;
}

void AViewFlowDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bLookContextAdded)
	{
		SetLookContextAdded(false);
		bLookContextAdded = false;
	}
	RemoveCameraModifier();
	for (const TPair<FName, TObjectPtr<UViewFlowRevealPanel>>& Entry : Panels)
	{
		if (Entry.Value)
		{
			Entry.Value->RemoveFromParent();
		}
	}
	Panels.Empty();
	Super::EndPlay(EndPlayReason);
}

void AViewFlowDirector::BecomeInert()
{
	Run.Phase = EViewFlowPhase::Inert;
	SetActorTickEnabled(false);
	AdvanceTick.SetTickFunctionEnable(false);
}

bool AViewFlowDirector::ShouldRun() const
{
	return CVarBootToStart.GetValueOnGameThread() != 0;
}

void AViewFlowDirector::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Run.Phase != EViewFlowPhase::Starting)
	{
		Apply();
	}
}

void AViewFlowDirector::TickAdvance(const float DeltaSeconds)
{
	if (Run.Phase == EViewFlowPhase::Starting)
	{
		if (!GetSubject())
		{
			return;
		}
		LoadMenuLevel();
		AddCameraModifier();
#if !UE_BUILD_SHIPPING
		BindDebugKeys();
#endif
		Snap(Flow->StartView);
		Run.Phase = EViewFlowPhase::InView;
	}
	else
	{
		Advance(DeltaSeconds);
	}
}

void AViewFlowDirector::Snap(const FName View)
{
	const FViewFlowView* Target = Flow ? Flow->FindView(View) : nullptr;
	if (!Target)
	{
		UE_LOG(LogViewFlow, Warning, TEXT("Snap: unknown view '%s'."), *View.ToString());
		return;
	}
	SettleOn(View, *Target);
	UpdateMenuVisibility();
}

void AViewFlowDirector::SettleOn(const FName View, const FViewFlowView& Target)
{
	Run.Active.Reset();
	CameraRun = FViewFlowCameraRun();
	bRampingSubjectSpeed = false;
	Run.CurrentView = View;
	Run.PendingView = View;
	Run.FromSceneTint = Target.SceneTint;
	Run.ToSceneTint = Target.SceneTint;
	Frame.From = View;
	Frame.To = View;
	Frame.Cover = Target.Cover;
	Frame.SceneTint = Target.SceneTint;
	if (Run.Phase == EViewFlowPhase::Transitioning)
	{
		Run.Phase = EViewFlowPhase::InView;
	}
	if (Target.SubjectPose.bControlled)
	{
		if (TakeControlOfSubject())
		{
			StartMenuFollow();
		}
	}
	else
	{
		ReleaseSubject();
	}
	UpdateSubjectSpeed();
}

bool AViewFlowDirector::GoTo(const FName View)
{
	if (Run.Active.IsSet())
	{
		UE_LOG(LogViewFlow, Log, TEXT("GoTo '%s' ignored: the transition to '%s' is still running."), *View.ToString(), *Run.PendingView.ToString());
		return false;
	}
	const FViewFlowView* Target = Flow ? Flow->FindView(View) : nullptr;
	if (!Target)
	{
		UE_LOG(LogViewFlow, Warning, TEXT("GoTo: unknown view '%s'."), *View.ToString());
		return false;
	}
	if (!Flow->FindView(Run.CurrentView))
	{
		UE_LOG(LogViewFlow, Warning, TEXT("GoTo '%s' ignored: there is no current view; Snap to one first."), *View.ToString());
		return false;
	}

	BeginTransition(View, *Target);
	if (Target->SubjectPose.bControlled && TakeControlOfSubject())
	{
		StartMenuFollow();
		bRampingSubjectSpeed = true;
	}
	UpdateSubjectSpeed();
	RunEvents(EViewFlowMoment::Start, Run.Active->Events);
	return true;
}

void AViewFlowDirector::BeginTransition(const FName View, const FViewFlowView& Target)
{
	Run.Active = Flow->ResolveTransition(Run.CurrentView, View);
	Run.PendingView = View;
	Run.FromCover = Frame.Cover;
	Run.ToCover = Target.Cover;
	Run.FromSceneTint = Frame.SceneTint;
	Run.ToSceneTint = Target.SceneTint;
	Run.ElapsedSec = 0.f;
	CameraRun = FViewFlowCameraRun();
	Frame.From = Run.CurrentView;
	Frame.To = View;
	Frame.U = 0.f;
	Frame.Eased = 0.f;
	if (Run.Phase == EViewFlowPhase::InView)
	{
		Run.Phase = EViewFlowPhase::Transitioning;
	}
}

void AViewFlowDirector::Next()
{
	const FViewFlowView* Current = Flow ? Flow->FindView(Run.CurrentView) : nullptr;
	if (!Current || Current->NextView.IsNone())
	{
		UE_LOG(LogViewFlow, Log, TEXT("Next ignored: view '%s' has no Next View."), *Run.CurrentView.ToString());
		return;
	}
	GoTo(Current->NextView);
}

void AViewFlowDirector::Advance(const float DeltaSeconds)
{
	AdvanceTransition(DeltaSeconds);
	UpdateParallax(DeltaSeconds);
}

void AViewFlowDirector::AdvanceTransition(const float DeltaSeconds)
{
	if (!Run.Active.IsSet())
	{
		return;
	}

	Run.ElapsedSec += DeltaSeconds;
	Frame.U = Run.Active->DurationSec > 0.f ? FMath::Clamp(Run.ElapsedSec / Run.Active->DurationSec, 0.f, 1.f) : 1.f;
	Frame.Eased = ViewFlowMath::Ease(Run.Active->Ease, Frame.U);

	Run.PreviousCover = Frame.Cover;
	Frame.Cover = ViewFlowMath::CoverAt(Run.FromCover, Run.ToCover, Frame.U, Run.Active->CoverWindow);
	Frame.SceneTint = FMath::Lerp(Run.FromSceneTint, Run.ToSceneTint, Frame.Eased);
	if ((Run.PreviousCover >= 1.f) != (Frame.Cover >= 1.f))
	{
		RunEvents(EViewFlowMoment::CoverBoundary, Run.Active->Events);
	}

	// A CoverBoundary action may have snapped, which ends the transition.
	if (!Run.Active.IsSet())
	{
		return;
	}
	if (Frame.U < 1.f)
	{
		UpdateSubjectSpeed();
		return;
	}
	TArray<FViewFlowEvent> ArrivalEvents = MoveTemp(Run.Active->Events);
	SettleOn(Run.PendingView, *Flow->FindView(Run.PendingView));
	RunEvents(EViewFlowMoment::Arrival, MoveTemp(ArrivalEvents));
}

void AViewFlowDirector::UpdateParallax(const float DeltaSeconds)
{
	if (const bool bShouldAdd = ShouldAddLookContext(); bShouldAdd != bLookContextAdded)
	{
		SetLookContextAdded(bShouldAdd);
		bLookContextAdded = bShouldAdd;
	}

	const FVector2D Look = bLookContextAdded ? ReadLook() : FVector2D::ZeroVector;
	const float Smoothing = Flow ? Flow->Parallax.Smoothing : FViewFlowParallaxSettings().Smoothing;
	Parallax = ViewFlowMath::SmoothParallax(Parallax, ViewFlowMath::ParallaxTarget(Look, bLookContextAdded), Smoothing, DeltaSeconds);
}

bool AViewFlowDirector::ShouldAddLookContext() const
{
	return Flow && Flow->Parallax.LookAction && Flow->Parallax.LookContext && Frame.Cover > 0.f && bParallaxActive;
}

namespace
{
	UEnhancedInputLocalPlayerSubsystem* FirstPlayerInputSubsystem(const UWorld* World)
	{
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		return Controller ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Controller->GetLocalPlayer()) : nullptr;
	}
}

void AViewFlowDirector::SetLookContextAdded(const bool bAdded)
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = FirstPlayerInputSubsystem(GetWorld());
	if (!Subsystem || !Flow)
	{
		return;
	}
	if (bAdded)
	{
		Subsystem->AddMappingContext(Flow->Parallax.LookContext, Flow->Parallax.ContextPriority);
	}
	else
	{
		Subsystem->RemoveMappingContext(Flow->Parallax.LookContext);
	}
}

FVector2D AViewFlowDirector::ReadLook() const
{
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = FirstPlayerInputSubsystem(GetWorld());
	const UEnhancedPlayerInput* PlayerInput = Subsystem ? Subsystem->GetPlayerInput() : nullptr;
	return PlayerInput && Flow ? PlayerInput->GetActionValue(Flow->Parallax.LookAction).Get<FVector2D>() : FVector2D::ZeroVector;
}

void AViewFlowDirector::Apply()
{
	FollowSubject();
	UpdateMenuVisibility();
	WriteMenuParameters();
	UpdatePanels();
#if !UE_BUILD_SHIPPING
	LogFrame();
#endif
}

void AViewFlowDirector::UpdatePanels()
{
	if (!Flow)
	{
		return;
	}
	const bool bTransitioning = Run.Active.IsSet();
	for (const FViewFlowView& View : Flow->Views)
	{
		if (!View.Panel)
		{
			continue;
		}
		const float Progress = ViewFlowMath::PanelReveal(View.Id, Run.CurrentView, bTransitioning, Frame.From, Frame.To, Frame.Eased);
		TObjectPtr<UViewFlowRevealPanel>* Existing = Panels.Find(View.Id);
		if (!Existing && Progress <= 0.f)
		{
			continue;
		}
		if (!Existing)
		{
			UViewFlowRevealPanel* Created = CreatePanel(View.Panel);
			if (!Created)
			{
				continue;
			}
			Existing = &Panels.Add(View.Id, Created);
		}
		(*Existing)->SetFlowReveal(Progress, !bTransitioning && View.Id == Run.CurrentView);
	}
}

UViewFlowRevealPanel* AViewFlowDirector::CreatePanel(const TSubclassOf<UViewFlowRevealPanel> PanelClass)
{
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!Controller)
	{
		return nullptr;
	}
	UViewFlowRevealPanel* Panel = CreateWidget<UViewFlowRevealPanel>(Controller, PanelClass);
	// Above the HUD root at 5, below the pause menu at 100.
	Panel->AddToPlayerScreen(PanelViewportZOrder);
	return Panel;
}

APawn* AViewFlowDirector::GetSubject() const
{
	const APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	return Controller ? Controller->GetPawn() : nullptr;
}

void AViewFlowDirector::RunEvents(const EViewFlowMoment When, TArray<FViewFlowEvent> Events)
{
	for (const FViewFlowEvent& Event : Events)
	{
		if (Event.When == When && Event.Action)
		{
			FViewFlowActionContext Context;
			Context.Director = this;
			Context.Subject = GetSubject();
			Event.Action->Execute(Context);
		}
	}
}

bool AViewFlowDirector::TakeControlOfSubject()
{
	if (ControlledSubject.IsValid())
	{
		return false;
	}
	APawn* Subject = GetSubject();
	if (!Subject || !Subject->Implements<UViewFlowControllable>())
	{
		return false;
	}
	IViewFlowControllable::Execute_SetFlowControlled(Subject, true);
	ControlledSubject = Subject;
	return true;
}

void AViewFlowDirector::ReleaseSubject()
{
	if (!ControlledSubject.IsValid())
	{
		return;
	}
	IViewFlowControllable::Execute_SetFlowControlled(ControlledSubject.Get(), false);
	ControlledSubject.Reset();
}

void AViewFlowDirector::UpdateSubjectSpeed()
{
	if (APawn* Subject = ControlledSubject.Get())
	{
		IViewFlowControllable::Execute_SetFlowSpeedScale(Subject, bRampingSubjectSpeed ? 1.f - Frame.Eased : 0.f);
	}
}

void AViewFlowDirector::StartMenuFollow()
{
	TArray<AActor*> MenuActors;
	CollectMenuActors(MenuActors);
	if (MenuScene.StartFollowing(MenuActors, YawOnlyAnchorOf(*ControlledSubject)))
	{
		CutCamera();
	}
}

void AViewFlowDirector::CutCamera()
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (Controller && Controller->PlayerCameraManager)
	{
		Controller->PlayerCameraManager->SetGameCameraCutThisFrame();
	}
}

void AViewFlowDirector::FollowSubject()
{
	if (const APawn* Subject = ControlledSubject.Get())
	{
		TArray<AActor*> MenuActors;
		CollectMenuActors(MenuActors);
		MenuScene.Follow(MenuActors, YawOnlyAnchorOf(*Subject));
	}
}

void AViewFlowDirector::CollectMenuActors(TArray<AActor*>& OutActors) const
{
	MenuScene.CollectActors(OutActors);
}

FTransform AViewFlowDirector::GetHome() const
{
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	if (const AActor* Start = GameMode ? GameMode->FindPlayerStart(Controller) : nullptr)
	{
		return YawOnlyAnchorOf(*Start);
	}
	UE_LOG(LogViewFlow, Warning, TEXT("No player start found; the menu scene loads at the origin."));
	return FTransform::Identity;
}

void AViewFlowDirector::LoadMenuLevel()
{
	if (Flow->MenuScene.Level.IsNull())
	{
		return;
	}
	MenuScene.Load(this, Flow->MenuScene, GetHome());
}

void AViewFlowDirector::UpdateMenuVisibility()
{
	TArray<AActor*> MenuActors;
	CollectMenuActors(MenuActors);
	MenuScene.CheckMaterialsOnce(MenuActors);
	MenuScene.SetShown(MenuActors, Frame.Cover > 0.f);
}

void AViewFlowDirector::WriteMenuParameters()
{
	UMaterialParameterCollection* Collection = Flow ? Flow->Cover.Collection.Get() : nullptr;
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!Collection || !Controller)
	{
		return;
	}

	int32 ViewWidth = 0;
	int32 ViewHeight = 0;
	Controller->GetViewportSize(ViewWidth, ViewHeight);
	const FVector2D ViewSizePx(ViewWidth, ViewHeight);

	FVector2D CenterPx = ViewSizePx * 0.5;
	if (const APawn* Subject = GetSubject())
	{
		Controller->ProjectWorldLocationToScreen(Subject->GetActorLocation(), CenterPx, false);
	}

	Frame.IrisCenterPx = CenterPx;
	Frame.IrisRadiusPx = ViewFlowMath::IrisRadius(CenterPx, ViewSizePx, Frame.Cover);

	UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, Flow->Cover.CoverParam, Frame.Cover);
	UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, Flow->Cover.IrisRadiusParam, Frame.IrisRadiusPx);
	UKismetMaterialLibrary::SetVectorParameterValue(this, Collection, Flow->Cover.IrisCenterParam, FLinearColor(Frame.IrisCenterPx.X, Frame.IrisCenterPx.Y, 0.0, 0.0));
	UKismetMaterialLibrary::SetVectorParameterValue(this, Collection, Flow->Cover.SceneTintParam, Frame.SceneTint);
	UKismetMaterialLibrary::SetVectorParameterValue(this, Collection, Flow->Cover.ViewSizeParam, FLinearColor(ViewSizePx.X, ViewSizePx.Y, 0.0, 0.0));
}

#if !UE_BUILD_SHIPPING
void AViewFlowDirector::BindDebugKeys()
{
	EnableInput(GetWorld()->GetFirstPlayerController());
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::Zero, IE_Pressed, this, &AViewFlowDirector::Next);
	}
}

void AViewFlowDirector::LogFrame() const
{
	const APawn* Subject = GetSubject();
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (CVarLogFrames.GetValueOnGameThread() == 0 || !Subject || !Controller || !Controller->PlayerCameraManager)
	{
		return;
	}
	const FTransform Anchor = YawOnlyAnchorOf(*Subject);
	const FMinimalViewInfo& View = Controller->PlayerCameraManager->GetCameraCacheView();
	const FVector CameraLocal = Anchor.InverseTransformPosition(View.Location);
	const FRotator CameraLocalRotation = Anchor.InverseTransformRotation(View.Rotation.Quaternion()).Rotator();
	const FTransform MenuLocal = MenuScene.Anchor.GetRelativeTransform(Anchor);

	// Debug only: the flight ship tilts its model on a root child named VisualRoot.
	FRotator ModelRotation = FRotator::ZeroRotator;
	for (const USceneComponent* Child : Subject->GetRootComponent()->GetAttachChildren())
	{
		if (Child && Child->GetFName() == TEXT("VisualRoot"))
		{
			ModelRotation = Child->GetRelativeRotation();
		}
	}

	UE_LOG(LogViewFlow, Log,
		TEXT("Frame %llu dt=%.4f %s>%s U=%.4f E=%.4f | subject loc=(%.1f %.1f %.1f) rot=(P%.2f Y%.2f R%.2f) speed=%.2f model=(P%.2f Y%.2f R%.2f) | camera local=(%.1f %.1f %.1f) rot=(P%.2f Y%.2f R%.2f) fov=%.2f off=(%.4f %.4f) | menu local=(%.1f %.1f %.1f) yaw=%.2f"),
		static_cast<unsigned long long>(GFrameCounter), GetWorld()->GetDeltaSeconds(), *Frame.From.ToString(), *Frame.To.ToString(), Frame.U, Frame.Eased,
		Subject->GetActorLocation().X, Subject->GetActorLocation().Y, Subject->GetActorLocation().Z,
		Subject->GetActorRotation().Pitch, Subject->GetActorRotation().Yaw, Subject->GetActorRotation().Roll,
		Subject->GetVelocity().Size() / 100.0,
		ModelRotation.Pitch, ModelRotation.Yaw, ModelRotation.Roll,
		CameraLocal.X, CameraLocal.Y, CameraLocal.Z,
		CameraLocalRotation.Pitch, CameraLocalRotation.Yaw, CameraLocalRotation.Roll,
		View.FOV, View.OffCenterProjectionOffset.X, View.OffCenterProjectionOffset.Y,
		MenuLocal.GetLocation().X, MenuLocal.GetLocation().Y, MenuLocal.GetLocation().Z, MenuLocal.Rotator().Yaw);
}
#endif

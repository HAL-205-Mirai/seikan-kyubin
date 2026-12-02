#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ViewFlowAsset.h"
#include "ViewFlowDirector.generated.h"

class ULevelStreamingDynamic;
class UViewFlowCameraModifier;
class ULightComponent;
struct FMinimalViewInfo;

UENUM(BlueprintType)
enum class EViewFlowPhase : uint8
{
	Inert,
	Starting,
	InView,
	Transitioning,
};

/** Not a UPROPERTY: the actions in Active.Events are owned by the Flow asset. */
struct FViewFlowRunState
{
	EViewFlowPhase Phase = EViewFlowPhase::Inert;
	FName CurrentView;
	FName PendingView;
	TOptional<FViewFlowResolvedTransition> Active;
	float ElapsedSec = 0.f;
	float PreviousCover = 0.f;
	float FromCover = 0.f;
	float ToCover = 0.f;
	FLinearColor FromSceneTint = FLinearColor::White;
	FLinearColor ToSceneTint = FLinearColor::White;
};

/** What one frame computed: Advance writes the transition values, Apply writes the iris. */
struct FViewFlowFrameState
{
	FName From;
	FName To;
	float U = 0.f;
	float Eased = 0.f;
	float Cover = 0.f;
	FLinearColor SceneTint = FLinearColor::White;
	FVector2D IrisCenterPx = FVector2D::ZeroVector;
	float IrisRadiusPx = 0.f;
};

/** A live camera: where it is, its horizontal FOV and its off-centre projection offset. */
struct FViewFlowLiveCamera
{
	FTransform Transform = FTransform::Identity;
	float FovDeg = 90.f;
	FVector2D OffCenter = FVector2D::ZeroVector;
};

/** The camera state of the running transition; cleared whenever a transition begins or a view settles. */
struct FViewFlowCameraRun
{
	/** The live camera captured on the first frame, relative to the start anchor. */
	TOptional<FViewFlowLiveCamera> CapturedStart;
	TOptional<FViewFlowAzimuthTrack> AzimuthTrack;
	/** The tracked rotation arc between the ends of a Live blend. */
	TOptional<FQuat> RotationArc;
};

/** The streamed-in menu level: where it loads, which actors it has, where they stand, and whether they show. */
USTRUCT()
struct VIEWFLOW_API FViewFlowMenuSceneInstance
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<ULevelStreamingDynamic> Streaming;

	FTransform Anchor = FTransform::Identity;

	/** Loads the level and blocks until it is visible, so the first frame already shows it. */
	bool Load(UObject* WorldContextOwner, const FViewFlowMenuScene& Settings, const FTransform& Home);

	/** The actors of the loaded level; empty until it has loaded. */
	void CollectActors(TArray<AActor*>& OutActors) const;

	/** Moves the actors to Target. Returns true when they moved, so the caller can cut the camera. */
	bool StartFollowing(TConstArrayView<AActor*> Actors, const FTransform& Target);

	void Follow(TConstArrayView<AActor*> Actors, const FTransform& Target);

	void SetShown(TConstArrayView<AActor*> Actors, bool bShown);

	/** Logs an Error for every material whose parent is not an allowed menu material. Checks once, on the first non-empty set of actors. Returns the number of problems. */
	int32 CheckMaterialsOnce(TConstArrayView<AActor*> Actors);

	bool bMaterialsChecked = false;

	/** Sets every light of the actors to its authored intensity times Weight. A light's authored intensity is recorded the first time it is seen. */
	void FadeLights(TConstArrayView<AActor*> Actors, float Weight);

	TMap<TWeakObjectPtr<ULightComponent>, float> AuthoredLightIntensities;

private:
	bool MoveActorsTo(TConstArrayView<AActor*> Actors, const FTransform& Target);
};

class AViewFlowDirector;

/** Runs the director's Advance step in TG_PrePhysics, before the camera updates; its order against the pawn's own PrePhysics tick is not set. */
USTRUCT()
struct VIEWFLOW_API FViewFlowAdvanceTickFunction : public FTickFunction
{
	GENERATED_BODY()

	AViewFlowDirector* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override;
};

template<>
struct TStructOpsTypeTraits<FViewFlowAdvanceTickFunction> : public TStructOpsTypeTraitsBase2<FViewFlowAdvanceTickFunction>
{
	enum
	{
		WithCopy = false
	};
};

DECLARE_MULTICAST_DELEGATE(FViewFlowFrameAppliedDelegate);

/**
 * Runs a UViewFlowAsset: the current view, the timed transition to the next one, its events and the cover.
 * With viewflow.BootToStart 0 (the editor's default; a packaged game defaults to 1) it does nothing.
 */
UCLASS()
class VIEWFLOW_API AViewFlowDirector : public AActor
{
	GENERATED_BODY()

public:
	AViewFlowDirector();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Flow")
	TObjectPtr<UViewFlowAsset> Flow;

	/** Broadcast at the end of Apply, once the frame's menu parameters are written. Listeners read the frame from the director. */
	FViewFlowFrameAppliedDelegate OnFrameApplied;

	/** The primary tick (TG_PostUpdateWork): runs Apply once the flow has started. */
	virtual void Tick(float DeltaSeconds) override;

	/** The advance tick (TG_PrePhysics): starts the flow when the subject exists, otherwise runs Advance. */
	void TickAdvance(float DeltaSeconds);

	/** Starts a timed transition and runs its events. Ignored while another transition is running. */
	bool GoTo(FName View);

	/** Goes to the view at once and runs no events. */
	void Snap(FName View);

	/** GoTo for the current view's Next View. */
	void Next();

	/** Moves the running transition forward and runs the events that fall due. Does not touch the menu scene or the material parameters. */
	void Advance(float DeltaSeconds);

	/** Updates the menu scene and the material parameters from Frame. Tick calls it. */
	void Apply();

	/** Writes the flow's camera into POV for this frame; the camera modifier calls it. Leaves POV alone when the flow wants the live camera. */
	void EvaluateCamera(FMinimalViewInfo& InOutPOV, const FVector2D& ViewSizePx);

	/** Whether BeginPlay will start the flow: viewflow.BootToStart is on and Flow is set. Valid before BeginPlay. */
	bool WillRun() const;

	EViewFlowPhase GetPhase() const { return Run.Phase; }
	FName GetCurrentView() const { return Run.CurrentView; }
	FName GetTargetView() const { return Run.PendingView; }
	bool IsTransitioning() const { return Run.Active.IsSet(); }
	/** The running transition; null when none runs. */
	const FViewFlowResolvedTransition* GetActiveTransition() const { return Run.Active.GetPtrOrNull(); }
	/** Seconds since the running transition began. */
	float GetTransitionElapsedSec() const { return Run.ElapsedSec; }
	float GetTransitionU() const { return Frame.U; }
	float GetCover() const { return Frame.Cover; }
	const FLinearColor& GetSceneTint() const { return Frame.SceneTint; }
	const FViewFlowFrameState& GetFrameState() const { return Frame; }

	/** The smoothed look of the menu's stick, each axis -1 to 1: X right, Y up, the same as the stick. */
	const FVector2D& GetParallax() const { return Parallax; }

	/** Whether the parallax may follow the stick. The tilt box reports it; the last value is kept while no box ticks. */
	void SetParallaxActive(bool bActive) { bParallaxActive = bActive; }
	bool IsParallaxActive() const { return bParallaxActive; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	virtual void RegisterActorTickFunctions(bool bRegister) override;

	FViewFlowAdvanceTickFunction AdvanceTick;

	/** The pawn the flow takes over: the first local player's. */
	virtual APawn* GetSubject() const;

	/** The actors of the loaded menu level; empty until it has loaded. */
	virtual void CollectMenuActors(TArray<AActor*>& OutActors) const;

	/** Tells the player camera not to blend from its old place to the new one. */
	virtual void CutCamera();

	/** Adds the parallax's look context to the first player, or removes it. */
	virtual void SetLookContextAdded(bool bAdded);

	/** The value of the parallax's look action for the first player. */
	virtual FVector2D ReadLook() const;

private:
	// Flow
	bool ShouldRun() const;
	void BecomeInert();
	void BeginTransition(FName View, const FViewFlowView& Target);
	void SettleOn(FName View, const FViewFlowView& Target);
	/** Takes the events by value: an action may start or cancel a transition while they run. */
	void RunEvents(EViewFlowMoment When, TArray<FViewFlowEvent> Events);

	/** The running transition's step; Advance adds the parallax's. */
	void AdvanceTransition(float DeltaSeconds);

	/** Runs the GoTo that waited for the subject once it is ready, or drops it when the view or the subject is gone. */

	// Parallax
	void UpdateParallax(float DeltaSeconds);
	bool ShouldAddLookContext() const;

	// Subject
	bool TakeControlOfSubject();
	void ReleaseSubject();
	/** Sends the controlled subject its speed scale: 1 - Eased while the transition that took it over runs, else 0. */
	void UpdateSubjectSpeed();

	// Menu scene and material parameters
	void StartMenuFollow();
	FTransform GetHome() const;
	void LoadMenuLevel();
	void FollowSubject();
	void UpdateMenuVisibility();
	/** The share of the menu lights' authored intensity at this frame's cover. */
	float GetMenuLightWeight() const;
	void WriteMenuParameters();

	// Camera (ViewFlowDirectorCamera.cpp)
	void AddCameraModifier();
	void RemoveCameraModifier();
	/** The anchor a view's camera is placed in: the subject, or the menu scene's anchor for MenuScene or when there is no subject. */
	FTransform GetViewAnchor(const FViewFlowView& View) const;
	/** Captures Live relative to StartAnchor on the first call of a transition; returns the capture carried with StartAnchor. */
	FViewFlowLiveCamera CaptureStartCamera(const FViewFlowLiveCamera& Live, const FTransform& StartAnchor);
	/** Decides the azimuth delta on the first call of a transition, then tracks the two end azimuths frame by frame. */
	float AdvanceAzimuthDelta(float FromAzimuthDeg, float ToAzimuthDeg, const FViewFlowCameraPath& Path);

#if !UE_BUILD_SHIPPING
	// Debug keys
	/** '0' runs Next, like viewflow.Next. */
	void BindDebugKeys();
	/** viewflow.LogFrames: one line per frame from Apply, once the frame's camera and menu scene are final. */
	void LogFrame() const;
#endif

	FViewFlowRunState Run;
	FViewFlowFrameState Frame;
	TWeakObjectPtr<APawn> ControlledSubject;
	/** The running transition took the subject over, so its speed ramps down with the transition. */
	bool bRampingSubjectSpeed = false;
	FVector2D Parallax = FVector2D::ZeroVector;
	bool bParallaxActive = true;
	bool bLookContextAdded = false;
	FDelegateHandle MenuLoadHandle;
	UPROPERTY(Transient)
	FViewFlowMenuSceneInstance MenuScene;
	FViewFlowCameraRun CameraRun;
	TWeakObjectPtr<UViewFlowCameraModifier> CameraModifier;
};

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/PropertyText.h"
#include "ViewFlowMath.h"
#include "ViewFlowAsset.generated.h"

class UInputAction;
class UInputMappingContext;
class UMaterialParameterCollection;
class UStaticMesh;
class UViewFlowAction;
class UUserWidget;
class UWorld;

UENUM(BlueprintType)
enum class EViewFlowMoment : uint8
{
	/** The frame the transition begins, at u = 0. */
	Start,
	/** The cover reaches 1, or leaves 1. */
	CoverBoundary,
	/** The transition completes. */
	Arrival
};

UENUM(BlueprintType)
enum class EViewFlowAnchor : uint8
{
	/** The subject's place in the menu level. */
	MenuScene,
	/** The subject pawn, wherever it is. */
	Subject
};

UENUM(BlueprintType)
enum class EViewFlowAnchorRotation : uint8
{
	/** The anchor turns the camera with the full rotation of the subject. */
	Full,
	/** The anchor turns the camera with the yaw of the subject only. */
	YawOnly
};

UENUM(BlueprintType)
enum class EViewFlowCameraSource : uint8
{
	/** The camera orbits the anchor with the values of the view. */
	Orbit,
	/** The camera is the live gameplay camera. */
	Live
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowCamera
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	EViewFlowCameraSource Source = EViewFlowCameraSource::Live;

	/** The angle around the anchor in degrees; 0 is the anchor's forward (+X), positive turns towards +Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit"))
	float AzimuthDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit"))
	float ElevationDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit", ClampMin="1"))
	float DistanceCm = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit", ClampMin="1", ClampMax="170"))
	float StageVerticalFovDeg = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit"))
	float RollDeg = 0.f;

	/** In widths and heights of the 16:9 stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit"))
	FVector2D ScreenOffset = FVector2D::ZeroVector;

	/** In anchor space, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(EditCondition="Source == EViewFlowCameraSource::Orbit"))
	FVector TargetOffsetCm = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowCameraPath
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera Path", meta=(InlineEditConditionToggle))
	bool bOverride_AzimuthDeltaDeg = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera Path", meta=(EditCondition="bOverride_AzimuthDeltaDeg"))
	float AzimuthDeltaDeg = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera Path")
	float ArcDistanceCm = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera Path")
	float ArcElevationDeg = 0.f;

	/** The start end of a Live view uses the camera captured on the first frame, carried with the start anchor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera Path")
	bool bCaptureLiveAtStart = false;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowTransitionDefaults
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(ClampMin="0"))
	float DurationSec = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	EViewFlowEase Ease = EViewFlowEase::CubicInOut;

	/** The share of the transition, as start and end, in which the cover changes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	FVector2D CoverWindow = FVector2D(0.2, 0.8);

	/** The share of the transition, as start and end, in which the panel of the end view fades in; used where a transition has no cue for it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	FVector2D PanelInWindow = FVector2D(0.0, 1.0);

	/** The share of the transition, as start and end, in which the panel of the start view fades out; used where a transition has no cue for it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	FVector2D PanelOutWindow = FVector2D(0.0, 1.0);
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowSubjectPose
{
	GENERATED_BODY()

	/** The flow takes the subject pawn over from the start of a transition into this view until it arrives in a view without it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Subject Pose", meta=(DisplayName="Controlled"))
	bool bControlled = false;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowView
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	FName Id;

	/** The view that Next goes to; none means the view is a dead end. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View", meta=(GetOptions="GetViewOptions"))
	FName NextView;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	EViewFlowAnchor Anchor = EViewFlowAnchor::Subject;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View", meta=(EditCondition="Anchor == EViewFlowAnchor::Subject"))
	EViewFlowAnchorRotation AnchorRotation = EViewFlowAnchorRotation::Full;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	FViewFlowCamera Camera;

	/** 1 shows the menu scene fully, 0 hides it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View", meta=(ClampMin="0", ClampMax="1"))
	float Cover = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	FViewFlowSubjectPose SubjectPose;

	/** Multiplies the colour of the menu scene while this view shows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	FLinearColor SceneTint = FLinearColor::White;

	/** The panel shown in this view; none shows no panel. The class implements View Flow Revealable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	TSoftClassPtr<UUserWidget> Panel;

	/** A widget created elsewhere, such as the HUD, that the flow drives like a panel. The class implements View Flow Revealable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="View")
	TSoftClassPtr<UUserWidget> ExistingWidget;
};

UENUM(BlueprintType)
enum class EViewFlowCueType : uint8
{
	/** The panel shows: progress 0 to 1 over the cue. */
	RevealIn,
	/** The panel hides: progress 1 to 0 over the cue. */
	RevealOut,
	/** The panel fills the Target it names: progress 0 to 1 over the cue. */
	Fill
};

UENUM(BlueprintType)
enum class EViewFlowCueSide : uint8
{
	/** The panel of the view the transition starts from. */
	FromPanel,
	/** The panel of the view the transition goes to. */
	ToPanel
};

/** One timed step of a panel during a transition. */
USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowPanelCue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue")
	EViewFlowCueType Type = EViewFlowCueType::RevealIn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue")
	EViewFlowCueSide Side = EViewFlowCueSide::ToPanel;

	/** What a Fill cue fills; the panel decides what the name means. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue", meta=(EditCondition="Type == EViewFlowCueType::Fill"))
	FName Target;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue", meta=(ClampMin="0"))
	float StartSec = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Cue", meta=(ClampMin="0"))
	float DurationSec = 0.2f;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Event")
	EViewFlowMoment When = EViewFlowMoment::Start;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Instanced, Category="Event")
	TObjectPtr<UViewFlowAction> Action;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowTransition
{
	GENERATED_BODY()

	/** A view Id, or Any. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(GetOptions="GetViewOrAnyOptions"))
	FName From;

	/** A view Id, or Any. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(GetOptions="GetViewOrAnyOptions"))
	FName To;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(InlineEditConditionToggle))
	bool bOverride_DurationSec = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(EditCondition="bOverride_DurationSec", ClampMin="0"))
	float DurationSec = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(InlineEditConditionToggle))
	bool bOverride_Ease = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(EditCondition="bOverride_Ease"))
	EViewFlowEase Ease = EViewFlowEase::CubicInOut;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(InlineEditConditionToggle))
	bool bOverride_CoverWindow = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition", meta=(EditCondition="bOverride_CoverWindow"))
	FVector2D CoverWindow = FVector2D(0.2, 0.8);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	FViewFlowCameraPath CameraPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	TArray<FViewFlowEvent> Events;

	/** Where a side has no reveal cue, the panel windows of the defaults decide. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
	TArray<FViewFlowPanelCue> PanelCues;
};

/** What a transition runs with: the ends, the parameters after overrides, and the events of the rule that matched. */
struct VIEWFLOW_API FViewFlowResolvedTransition
{
	FName From;
	FName To;
	float DurationSec = 0.f;
	EViewFlowEase Ease = EViewFlowEase::Linear;
	FVector2D CoverWindow = FVector2D::ZeroVector;
	FViewFlowCameraPath CameraPath;
	TArray<FViewFlowEvent> Events;
	TArray<FViewFlowPanelCue> PanelCues;

	/** The first RevealIn or RevealOut cue of the side; null when there is none. */
	const FViewFlowPanelCue* FindRevealCue(EViewFlowCueSide Side) const;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowMenuScene
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene")
	TSoftObjectPtr<UWorld> Level;

	/** Where the subject's origin sits in the menu level, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene")
	FVector SubjectLocation = FVector::ZeroVector;

	/** The yaw of the subject in the menu level, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene")
	float SubjectYaw = 0.f;

	/** The mesh that stands in for the subject in the menu level, in the editor and when the level runs alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene")
	TSoftObjectPtr<UStaticMesh> SubjectPreviewMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));

	/** The full size of the preview mesh's bounds, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene", meta=(ClampMin="1"))
	FVector SubjectPreviewSize = FVector(1200.0, 800.0, 300.0);

	/** The cover at which the menu lights start to fade in; they are off below it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene|Light Fade", meta=(DisplayName="Cover Start", ClampMin="0", ClampMax="1"))
	float LightFadeCoverStart = 0.2f;

	/** The cover at which the menu lights reach their authored intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene|Light Fade", meta=(DisplayName="Cover End", ClampMin="0", ClampMax="1"))
	float LightFadeCoverEnd = 0.9f;

	/** The subject's place in the menu level: SubjectLocation and SubjectYaw. */
	FTransform GetSubjectAnchor() const;
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowCoverSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	TObjectPtr<UMaterialParameterCollection> Collection;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName CoverParam = TEXT("Cover");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName IrisCenterParam = TEXT("IrisCenterPx");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName IrisRadiusParam = TEXT("IrisRadiusPx");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName IrisShapeExponentParam = TEXT("IrisShapeExponent");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName ViewSizeParam = TEXT("ViewSizePx");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName SceneTintParam = TEXT("SceneTint");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName MenuLightWeightParam = TEXT("MenuLightWeight");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName IrisSelRadiusParam = TEXT("IrisSelRadiusPx");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName IrisPopRadiusParam = TEXT("IrisPopRadiusPx");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover")
	FName IrisAccentRadiusParam = TEXT("IrisAccentRadiusPx");

	/** The shape of the iris: 2 is a circle, 2/3 an astroid, 1 a diamond. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ClampMin="0.1"))
	float IrisShapeExponent = 2.f;

	/** The progress (1 - Cover) over which each stage opens from the centre to the farthest corner. Sel leads, the scene comes last. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover|Iris Stages", meta=(ClampMin="0", ClampMax="1"))
	FVector2D SelWindow = FVector2D(0.0, 0.35);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover|Iris Stages", meta=(ClampMin="0", ClampMax="1"))
	FVector2D PopWindow = FVector2D(0.2, 0.55);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover|Iris Stages", meta=(ClampMin="0", ClampMax="1"))
	FVector2D AccentWindow = FVector2D(0.4, 0.75);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover|Iris Stages", meta=(ClampMin="0", ClampMax="1"))
	FVector2D SceneWindow = FVector2D(0.6, 1.0);
};

USTRUCT(BlueprintType)
struct VIEWFLOW_API FViewFlowParallaxSettings
{
	GENERATED_BODY()

	/** The 2D action the parallax reads; none keeps the parallax at 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax")
	TObjectPtr<UInputAction> LookAction;

	/** Added to the player while the menu scene shows and the parallax is active, removed after; none keeps the parallax at 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax")
	TObjectPtr<UInputMappingContext> LookContext;

	/** Above the flight context (0) and the ship modules (1), so the menu takes the stick first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax")
	int32 ContextPriority = 2;

	/** The share of the way to the target covered per 1/60 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax", meta=(ClampMin="0.001", ClampMax="1"))
	float Smoothing = 0.08f;

	/** Degrees the camera looks away at a parallax of (1, 1): X turns right, Y turns down; scaled by the cover. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax")
	FVector2D Camera = FVector2D(2.0, 1.2);
};

UCLASS(BlueprintType)
class VIEWFLOW_API UViewFlowAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Flow", meta=(GetOptions="GetViewOptions"))
	FName StartView;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Scene", meta=(ShowOnlyInnerProperties))
	FViewFlowMenuScene MenuScene;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cover", meta=(ShowOnlyInnerProperties))
	FViewFlowCoverSettings Cover;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax", meta=(ShowOnlyInnerProperties))
	FViewFlowParallaxSettings Parallax;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Defaults", meta=(ShowOnlyInnerProperties))
	FViewFlowTransitionDefaults Defaults;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Views")
	TArray<FViewFlowView> Views;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Transitions")
	TArray<FViewFlowTransition> Transitions;

	const FViewFlowView* FindView(FName Id) const;

	/** Exact From and To match first, then a rule with Any on one side, then Any on both; the first rule wins a tie. */
	FViewFlowResolvedTransition ResolveTransition(FName From, FName To) const;

	UFUNCTION() TArray<FPropertyTextFName> GetViewOptions() const;
	UFUNCTION() TArray<FPropertyTextFName> GetViewOrAnyOptions() const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

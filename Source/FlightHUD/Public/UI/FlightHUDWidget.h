#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "UI/HudState.h"
#include "UI/HudTypes.h"
#include "FlightHUDWidget.generated.h"

class UHudAnimationConfig;

class UFont;
class UHudDataSource;
class UHudScoreWidget;
class UTextBlock;

/** What drives the HUD in the UMG designer and in a Widget Preview. Ignored in PIE and in the game. */
UENUM()
enum class EHudPreviewSource : uint8
{
	/** The 18 s demo loop: flight, combo, settle, interrupt, full cargo, aiming, free cam. */
	Cycle,
	/** The values in Preview Frame, held still. */
	Fixed,
};

/** What the radius column reads when the data source feeds the HUD. */
UENUM(BlueprintType)
enum class EHudHeightMode : uint8
{
	/** The ship's world Z plus HeightOffsetM. */
	Offset,
	/** The distance to the solar system's centre, in DistanceUnitM. */
	SystemCentreDistance,
};

/** Values the HUD shows while Preview Source is Fixed. */
USTRUCT()
struct FLIGHTHUD_API FHudPreviewFrame
{
	GENERATED_BODY()

	/** Aiming shows the crosshair. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	EHudMode Mode = EHudMode::Aiming;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float HeadingDeg = 26.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Speed = 50.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Distance = 180.f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0, ClampMax = 1, UIMin = 0, UIMax = 1))
	float Energy01 = 0.6f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0))
	int32 CargoCount = 3;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0))
	int32 CargoMax = 5;

	UPROPERTY(EditAnywhere, Category = "HUD")
	bool bCargoFull = false;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Score = 12000.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	bool bComboActive = true;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0))
	int32 Pool = 300;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 1, ClampMax = 5))
	float Mult = 1.5f;

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0, ClampMax = 3))
	float ComboTimeLeft = 2.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FString Status = TEXT("PREVIEW");

	UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0))
	float RoundTimeLeftS = 134.221f;

	/** Shows the speed requirement bar at Speed against RequirementThreshold. */
	UPROPERTY(EditAnywhere, Category = "HUD|Requirement")
	bool bSpeedRequirement = true;

	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement"))
	float RequirementThreshold = 75.f;

	/** Shows the warning: the bar blinks red and the countdown shows this many seconds. */
	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement"))
	bool bRequirementWarning = true;

	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement && bRequirementWarning", ClampMin = 0))
	float RequirementGraceLeftS = 3.2f;

	/** Shows the intro text before the judging starts, in place of the bar. */
	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement"))
	bool bRequirementArming = false;

	/** Shows the failure text in place of the bar. */
	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement"))
	bool bRequirementFailed = false;

	/** Shows the bar as a time limit countdown instead of a speed requirement. */
	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement"))
	bool bRequirementTimeLimit = false;

	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement && bRequirementTimeLimit", ClampMin = 1))
	float RequirementTimeLimitS = 30.f;

	/** The share of the time limit left. */
	UPROPERTY(EditAnywhere, Category = "HUD|Requirement", meta = (EditCondition = "bSpeedRequirement && bRequirementTimeLimit", ClampMin = 0, ClampMax = 1))
	float RequirementTimeLeftFraction = 1.f;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnHudSoundRequested, EHudSound);

/**
 * The delivery HUD root. It owns the frame data, the animation state and the font every element shares.
 * The elements are UHudElementWidget instances placed in this widget's tree; they paint and read, this widget ticks.
 */
UCLASS()
class FLIGHTHUD_API UFlightHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Broadcast on the HUD tick in which a HUD animation starts or lands. */
	FOnHudSoundRequested OnSoundRequested;

	/** Back to the pristine HUD: zero total, combo, events, ghost and readouts. */
	UFUNCTION(BlueprintCallable, Category = "Flight|HUD")
	void ResetHud();

	/** Where the frame data comes from; without one the HUD shows its stub values. */
	UFUNCTION(BlueprintCallable, Category = "Flight|HUD")
	void SetDataSource(UHudDataSource* InDataSource);

	// Widget Preview shows these as buttons and runs them on its live instance; events enter through the frame input like game events.
	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewEventSharpTurn();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewEventDelivery();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewEventNearMiss();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewSettle();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewInterrupt();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewReset();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewBannerPickup();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewBannerDelivery();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewBannerPerfectDelivery();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewBannerRulePickup();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewBannerRuleFailedDelivery();

	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewBannerTimeLimitPickup();

	/** Plays a 5 s round opening and the HUD's reveal after it, with Preview Frame's round time as the time limit. */
	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewRoundIntro();

	/** Plays the round's closing: the HUD fading out, the closing title and message, and the HUD coming back. */
	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewRoundEnd();

	/** Turns on or off a 6 s sweep: heading through 360, each column's value across its scale and 10 % past both ends. */
	UFUNCTION(CallInEditor, Category = "HUD|Preview")
	void PreviewSweepReadouts();

	/** 0 to 1 and back while the preview sweep runs; unset otherwise and always in PIE and the game. */
	TOptional<float> GetPreviewSweep() const;

	const FHudFrameInput& GetFrame() const { return Frame; }
	const FHudComboState& GetCombo() const { return Combo; }
	const FHudInstrumentState& GetInstrument() const { return Instrument; }
	const FHudBannerState& GetBanner() const { return Banner; }
	const FHudSpeedRequirementState& GetSpeedRequirement() const { return SpeedRequirement; }
	const FHudRoundIntroState& GetRoundIntro() const { return RoundIntro; }
	const FHudRoundEndState& GetRoundEnd() const { return RoundEnd; }

	/** The opacity of every element that follows the round: the opening's reveal times the closing's visibility. */
	float GetHudReveal() const { return RoundIntro.HudReveal() * RoundEnd.HudVisibility(); }
	const FHudMetrics& GetMetrics() const { return Metrics; }
	const UHudScoreWidget* GetScoreWidget() const { return Score; }

	/** FontInfo with the HUD font as its family; the engine font when Font is not set. */
	FSlateFontInfo WithHudFace(FSlateFontInfo FontInfo) const;

	/**
	 * FontInfo with the family and typeface that a style gives Role; size, letter spacing and outline stay. This HUD has
	 * no styles: every role, and no role, gives the HUD font.
	 */
	virtual FSlateFontInfo WithRoleFace(FSlateFontInfo FontInfo, FName Role) const;

	/** The UMG designer never ticks a widget (Widget.h:1032), so the elements call this from their paint; it runs once a frame. */
	void TickInDesigner();

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void TickHud(const FGeometry& Geometry, float DeltaTime);
	void ApplyFontToTextBlocks();
	void UpdateTextBlocks();

	/** The designer's Fixed preview holds three event rows still under the combo row. */
	void ShowStillDesignerEvents();

	/** The UMG designer or a Widget Preview, never PIE or the game. */
	bool IsPreview() const;
	bool UsesDemoCycle() const;

	/** This frame's values: the preview or the demo cycle, else the data source, else the stub. */
	FHudFrameInput GatherFrameInput(float DeltaTime);
	FHudFrameInput GatherDemoInput() const;
	FHudFrameInput GatherFixedPreviewInput() const;

	void QueuePreviewEvent(const FHudEventLine& Line);
	void QueuePreviewSettle(bool bInterrupt);

	UPROPERTY(EditAnywhere, Category = "HUD|Theme")
	TObjectPtr<UFont> Font;

	UPROPERTY(EditAnywhere, Category = "HUD|Theme", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName ModeTextFontRole = TEXT("Hint");

	UPROPERTY(EditAnywhere, Category = "HUD|Theme", meta = (GetOptions = "SeikanKyubin.SKKBFlightHUDWidget.GetFontRoleNames"))
	FName StatusTextFontRole = TEXT("Hint");

	UPROPERTY(EditAnywhere, Category = "HUD|Height")
	EHudHeightMode HeightMode = EHudHeightMode::Offset;

	UPROPERTY(EditAnywhere, Category = "HUD|Height", meta = (EditCondition = "HeightMode == EHudHeightMode::Offset", Units = "m"))
	float HeightOffsetM = 500.f;

	/** Metres per displayed unit in SystemCentreDistance mode. */
	UPROPERTY(EditAnywhere, Category = "HUD|Height", meta = (EditCondition = "HeightMode == EHudHeightMode::SystemCentreDistance", ClampMin = "0.001"))
	float DistanceUnitM = 1.f;

	/** Read every frame, so edits to the asset show at once; empty uses the built-in timing. */
	UPROPERTY(EditAnywhere, Category = "HUD|Animation")
	TObjectPtr<UHudAnimationConfig> AnimationConfig;

	UPROPERTY(EditAnywhere, Category = "HUD|Preview")
	EHudPreviewSource PreviewSource = EHudPreviewSource::Fixed;

	/** Read from the class defaults every frame, so a Widget Preview follows edits made in the designer without a compile. */
	UPROPERTY(EditAnywhere, Category = "HUD|Preview", meta = (EditCondition = "PreviewSource == EHudPreviewSource::Fixed"))
	FHudPreviewFrame PreviewFrame;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UHudScoreWidget> Score;

	/** Size and colour are set on the text block; its family is replaced with the family of Mode Text Font Role. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ModeText;

	/** Size and colour are set on the text block; its family is replaced with the family of Status Text Font Role. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	/** The carried order's special objective, first line; the blueprint owns its place, size and colour. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ObjectiveTitleText;

	/** The carried order's special objective, second line. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ObjectiveDetailText;

	UPROPERTY(Transient)
	TObjectPtr<UHudDataSource> DataSource;

	FHudMetrics Metrics;
	FHudFrameInput Frame;

	FHudInstrumentState Instrument;
	FHudComboState Combo;
	FHudBannerState Banner;
	FHudSpeedRequirementState SpeedRequirement;
	FHudRoundIntroState RoundIntro;
	FHudRoundEndState RoundEnd;

	float DemoTime = 0.f;
	float LastDemoTime = 0.f;
	uint64 LastDesignerTickFrame = 0;

	/** Preview button state: a small combo of its own, added on top of Preview Frame. */
	TArray<FHudEventLine> PendingPreviewEvents;
	TOptional<FHudSettle> PendingPreviewSettle;
	TArray<FHudBannerRequest> PendingPreviewBanners;
	float PreviewPool = 0.f;
	float PreviewMult = 1.f;
	float PreviewComboTimeLeft = 0.f;
	float PreviewBankedScore = 0.f;
	bool bPreviewSweep = false;
	float PreviewSweepTime = 0.f;
	TOptional<float> PreviewRoundIntroAge;
	TOptional<float> PreviewRoundEndAge;
};

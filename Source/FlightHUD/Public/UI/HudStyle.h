#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HudStyle.generated.h"

class UFontFace;

/** A string role; each gets its own cached FSlateFontInfo. */
enum class EHudFont : uint8
{
	Heading,
	Readout,
	Compass,
	TickLabel,
	Caption,
	ScoreLabel,
	ScoreValue,
	Combo,
	Settle,
	Event,
	TrackLabel,
	CargoValue,
	CargoLabel,
	Mode,
	Status,
	Count,
};

/** Size and spacing of one string role. Design pixels unless bScreenPx. */
USTRUCT(BlueprintType)
struct FHudFontSpec
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Size = 10.f;

	/** em. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float Tracking = 0.f;

	/** Outline weight in the role's own unit; 0 draws no outline. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float Outline = 0.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	bool bScreenPx = false;
};

USTRUCT(BlueprintType)
struct FHudColors
{
	GENERATED_BODY()

	FHudColors();

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Ink;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Hot;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Muted;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Line;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Background;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Blue;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor BluePale;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor RingAcquiring;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor RingLocked;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor Interrupt;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor BarTrack;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor BarDesired;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor FullLoad;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor CargoBoxFill;
};

USTRUCT(BlueprintType)
struct FHudTypography
{
	GENERATED_BODY()

	/** Unset or unloadable falls back to the engine default font. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	TSoftObjectPtr<UFontFace> Font;

	/** One spec per EHudFont role; the names are the roles. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Heading;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Readout;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Compass;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec TickLabel;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Caption;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec ScoreLabel;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec ScoreValue;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Combo;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Settle;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Event;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec TrackLabel;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec CargoValue;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec CargoLabel;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Mode;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FHudFontSpec Status;
};

/** Stroke weights. Design units unless the name says screen pixels. */
USTRUCT(BlueprintType)
struct FHudLines
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Frame = 1.2f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Tick = 1.1f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Heading = 1.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float Caret = 1.5f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float ValueBox = 1.5f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float TrackFramePx = 1.2f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float RingPx = 1.2f;

	/** The design grid is the debug overlay; one pixel reads as a hairline at every viewport. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float GridPx = 1.f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	float CargoEdgePx = 1.f;

	/** Glow outline of the full-load cargo box. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float CargoGlowPx = 2.f;
};

USTRUCT(BlueprintType)
struct FHudBehaviour
{
	GENERATED_BODY()

	/** Draws the design-space guides and the s / offset readout, to check the letterbox maths. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	bool bShowDesignGrid = false;
};

/**
 * Everything the HUD may be re-skinned with. The HUD widget's StyleAsset names it; without one the HUD reads the
 * class defaults, so it always has a style to read.
 */
UCLASS()
class FLIGHTHUD_API UHudStyle : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UHudStyle();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FHudColors Colors;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FHudTypography Typography;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FHudLines Lines;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HUD")
	FHudBehaviour Behaviour;

	/** The one place a font role becomes a spec; EHudFont::Count is not a role and gets the heading's. */
	const FHudFontSpec& GetFontSpec(EHudFont Id) const;
};

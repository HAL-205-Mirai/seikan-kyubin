#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Fonts/SlateFontInfo.h"
#include "SKKBStyleProfile.generated.h"

class UThemePaletteAsset;

UENUM(BlueprintType)
enum class ESKKBCornerSize : uint8
{
	None,
	Small,
	Medium,
	Large,
	/** A corner as round as the plate allows. */
	Pill
};

UENUM(BlueprintType)
enum class ESKKBLineWeight : uint8
{
	Thin,
	Regular,
	Strong
};

UENUM(BlueprintType)
enum class ESKKBLift : uint8
{
	None,
	Pressed,
	LockedSelected,
	Panel,
	Selected
};

UENUM(BlueprintType)
enum class ESKKBPlateSelectionShape : uint8
{
	/** A circle that grows from the selection origin. */
	Circle,
	/** A straight edge that crosses the plate. */
	Wipe
};

UENUM(BlueprintType)
enum class ESKKBTextRole : uint8
{
	Display,
	Subtitle,
	ActionLarge,
	Action,
	NumberLarge,
	Number,
	Tag,
	Key,
	Hint,
	Headline
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleCorner
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corner", meta=(ClampMin="0")) float Small = 16.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corner", meta=(ClampMin="0")) float Medium = 17.28f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corner", meta=(ClampMin="0")) float Large = 20.f;

	float Get(ESKKBCornerSize Size) const;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin="0")) float Thin = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin="0")) float Regular = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Line", meta=(ClampMin="0")) float Strong = 3.f;

	float Get(ESKKBLineWeight Weight) const;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleStripes
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stripes", meta=(ClampMin="1")) float Spacing = 8.64f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stripes", meta=(ClampMin="0")) float Thickness = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stripes") float AngleDeg = -45.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleUnderline
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline", meta=(ClampMin="0")) float Height = 5.f;

	/** The share of the plate's width left free at each end of the bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline", meta=(ClampMin="0", ClampMax="0.5")) float Inset = 0.12f;
};

/** Lengths are in stage units. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleShape
{
	GENERATED_BODY()

	/** The angle of every slanted plate: a positive angle moves the top edge to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ClampMin="-45", ClampMax="45")) float SlantDeg = 10.f;

	/** How far the offset layer sits from its plate: X to the right, Y down. The Bleed of a plate style must cover it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") FVector2f Offset = FVector2f(6.f, 6.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") FSKKBStyleCorner Corner;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") FSKKBStyleLine Line;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") FSKKBStyleStripes Stripes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") FSKKBStyleUnderline Underline;
};

/** How far a widget moves towards the viewer inside a ViewFlow Tilt Box, in stage units. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleLift
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lift", meta=(ClampMin="0")) float Pressed = 11.52f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lift", meta=(ClampMin="0")) float LockedSelected = 15.36f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lift", meta=(ClampMin="0")) float Panel = 19.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Lift", meta=(ClampMin="0")) float Selected = 38.4f;

	float Get(ESKKBLift Lift) const;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleMotion
{
	GENERATED_BODY()

	/** The time a flow button takes to change from the look of one state to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(ClampMin="0")) float TransitionSec = 0.12f;

	/** The time the selection fill of a plate takes to grow or shrink. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(ClampMin="0")) float SelectionFillSec = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion") ESKKBPlateSelectionShape SelectionShape = ESKKBPlateSelectionShape::Wipe;

	/** Measured on the slanted plate: 0 is an edge parallel to the slanted sides that moves from left to right, 90 a horizontal edge from top to bottom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(EditCondition="SelectionShape == ESKKBPlateSelectionShape::Wipe", EditConditionHides))
	float WipeAngleDeg = 0.f;

	/** The width of the band that runs ahead of the selection fill, along the fill's travel, in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(ClampMin="0")) float SelectionLeadWidth = 34.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion") FSKKBStyleLift Lift;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBStyleType
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Display;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Headline;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Subtitle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo ActionLarge;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Action;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo NumberLarge;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Number;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Tag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Key;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type") FSlateFontInfo Hint;

	const FSlateFontInfo& Get(ESKKBTextRole Role) const;
};

/**
 * The values every UI style shares: the palette, the shapes, the motion and the fonts.
 * A plate style, a button style and a role text name a value here; they do not hold a number of their own.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBStyleProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Loaded by every game instance at start, and used without one (UMG designer, editor preview). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Palette") TObjectPtr<UThemePaletteAsset> DefaultPalette;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ShowOnlyInnerProperties)) FSKKBStyleShape Shape;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion", meta=(ShowOnlyInnerProperties)) FSKKBStyleMotion Motion;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Type", meta=(ShowOnlyInnerProperties)) FSKKBStyleType Type;

	/** The profile of the project settings; without one, the defaults of this class. */
	static const USKKBStyleProfile& Get();

	UFUNCTION(BlueprintPure, Category="Style") static float GetLift(ESKKBLift Lift);
};

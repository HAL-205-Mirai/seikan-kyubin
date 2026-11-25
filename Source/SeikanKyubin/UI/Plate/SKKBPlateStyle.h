#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "Engine/DataAsset.h"
#include "SKKBPlateStyle.generated.h"

UENUM(BlueprintType)
enum class ESKKBPlateCornerShape : uint8
{
	/** A straight cut across the corner. */
	Bevel,
	/** A quarter circle. */
	Round
};

UENUM(BlueprintType)
enum class ESKKBPlateSelectionShape : uint8
{
	/** A circle that grows from the selection origin. */
	Circle,
	/** A straight edge that crosses the plate. */
	Wipe
};

/** What every layer of a plate has: a switch, a theme palette name for its colour, and a strength. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(DisplayName="Enabled"))
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(GetOptions="GetThemeTokenOptions", EditCondition="bEnabled", EditConditionHides))
	FName Token;

	/** Multiplied into the alpha of the token's colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", ClampMax="1", EditCondition="bEnabled", EditConditionHides))
	float Opacity = 1.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateSelectionFill : public FSKKBPlateLayer
{
	GENERATED_BODY()

	/** How far the fill has grown: 0 shows nothing, 1 covers the plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", ClampMax="1", EditCondition="bEnabled", EditConditionHides))
	float Radius = 1.f;

	/** The styles a plate blends between must share the shape and the angle, else the blend shows a mix of both shapes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(EditCondition="bEnabled", EditConditionHides))
	ESKKBPlateSelectionShape Shape = ESKKBPlateSelectionShape::Circle;

	/** The direction the edge moves in: 0 is a vertical edge from left to right, 90 a horizontal edge from top to bottom. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(EditCondition="bEnabled && Shape == ESKKBPlateSelectionShape::Wipe", EditConditionHides))
	float WipeAngleDeg = 20.f;
};

/** A band that runs ahead of the edge of the selection fill while the fill moves. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateSelectionLead : public FSKKBPlateLayer
{
	GENERATED_BODY()

	/** The width of the band along the fill's travel. The styles a plate blends between must share it, else the width changes on the way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Width = 34.f;
};

/** A copy of the plate's shape in one colour, moved by Offset and drawn under the plate. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateOffset : public FSKKBPlateLayer
{
	GENERATED_BODY()

	/** X to the right, Y down. Bleed must cover it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(EditCondition="bEnabled", EditConditionHides))
	FVector2f Offset = FVector2f(6.f, 6.f);
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateStripes : public FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="1", EditCondition="bEnabled", EditConditionHides))
	float Spacing = 8.64f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Thickness = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(EditCondition="bEnabled", EditConditionHides))
	float AngleDeg = -45.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateBorder : public FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Thickness = 1.5f;

	/** 0 draws a solid line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float DashLength = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float DashGap = 0.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateGlow : public FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Radius = 11.52f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateUnderline : public FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Height = 5.f;

	/** The share of the plate's width left free at each end of the bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", ClampMax="0.5", EditCondition="bEnabled", EditConditionHides))
	float Inset = 0.12f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateBrackets : public FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float ArmLength = 17.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Thickness = 2.f;

	/** How far outside the plate the brackets sit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(EditCondition="bEnabled", EditConditionHides))
	float Offset = 5.76f;

	/** Scales the bracket frame about the plate's centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(ClampMin="0", EditCondition="bEnabled", EditConditionHides))
	float Scale = 1.f;
};

/** How one kind of plate looks: a shape and eight layers, each with its own switch. Lengths are in stage units. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBPlateStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	ESKKBPlateCornerShape CornerShape = ESKKBPlateCornerShape::Bevel;

	/** The cut of each corner: X top left, Y top right, Z bottom right, W bottom left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	FVector4f CornerCut = FVector4f(0.f, 0.f, 0.f, 0.f);

	/** Makes the plate a parallelogram about its centre: a positive angle moves the top edge to the right. Every layer follows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ClampMin="-45", ClampMax="45"))
	float SlantDeg = 0.f;

	/** How far outside its layout box the plate may draw; covers the slant, the offset, the outer glow and the brackets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ClampMin="0"))
	float Bleed = 32.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Offset", meta=(ShowOnlyInnerProperties)) FSKKBPlateOffset Offset;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(ShowOnlyInnerProperties)) FSKKBPlateLayer Fill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection Fill", meta=(ShowOnlyInnerProperties)) FSKKBPlateSelectionFill SelectionFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection Lead", meta=(ShowOnlyInnerProperties)) FSKKBPlateSelectionLead SelectionLead;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stripes", meta=(ShowOnlyInnerProperties)) FSKKBPlateStripes Stripes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Border", meta=(ShowOnlyInnerProperties)) FSKKBPlateBorder Border;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Outer Glow", meta=(ShowOnlyInnerProperties)) FSKKBPlateGlow OuterGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inner Glow", meta=(ShowOnlyInnerProperties)) FSKKBPlateGlow InnerGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline", meta=(ShowOnlyInnerProperties)) FSKKBPlateUnderline Underline;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Brackets", meta=(ShowOnlyInnerProperties)) FSKKBPlateBrackets Brackets;

	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;
};

enum class ESKKBPlateColor : uint8
{
	Fill,
	SelectionFill,
	Stripes,
	Border,
	OuterGlow,
	InnerGlow,
	Underline,
	Brackets,
	Offset,
	SelectionLead,
	Count
};

enum class ESKKBPlateScalar : uint8
{
	Roundness,
	Bleed,
	SelectionRadius,
	StripesSpacing,
	StripesThickness,
	StripesAngleDeg,
	BorderThickness,
	BorderDashLength,
	BorderDashGap,
	OuterGlowRadius,
	InnerGlowRadius,
	UnderlineHeight,
	UnderlineInset,
	BracketsArmLength,
	BracketsThickness,
	BracketsOffset,
	BracketsScale,
	SelectionWipe,
	SelectionWipeAngleDeg,
	SlantDeg,
	OffsetX,
	OffsetY,
	SelectionLeadWidth,
	Count
};

/** A plate style after the palette lookup: what the plate material takes. A layer that is off has alpha 0. */
struct SEIKANKYUBIN_API FSKKBPlateParams
{
	TStaticArray<FLinearColor, static_cast<int32>(ESKKBPlateColor::Count)> Colors{InPlace, FLinearColor::Transparent};
	TStaticArray<float, static_cast<int32>(ESKKBPlateScalar::Count)> Scalars{InPlace, 0.f};
	FVector4f CornerCut = FVector4f(0.f, 0.f, 0.f, 0.f);

	FLinearColor& Color(ESKKBPlateColor Layer) { return Colors[static_cast<int32>(Layer)]; }
	const FLinearColor& Color(ESKKBPlateColor Layer) const { return Colors[static_cast<int32>(Layer)]; }
	float& Scalar(ESKKBPlateScalar Value) { return Scalars[static_cast<int32>(Value)]; }
	float Scalar(ESKKBPlateScalar Value) const { return Scalars[static_cast<int32>(Value)]; }
};

namespace SKKBPlate
{
	/** The material parameter each colour and scalar is written to. */
	SEIKANKYUBIN_API FName GetParameterName(ESKKBPlateColor Layer);
	SEIKANKYUBIN_API FName GetParameterName(ESKKBPlateScalar Value);

	/** A null style resolves to a plate that draws nothing. */
	SEIKANKYUBIN_API FSKKBPlateParams Resolve(const USKKBPlateStyle* Style, TFunctionRef<FLinearColor(FName)> GetThemeColor);

	/**
	 * Every value moves by Alpha, except the selection radius, which moves by SelectionAlpha.
	 * When only one side shows the selection fill or its lead, the result has that side's colour unchanged.
	 */
	SEIKANKYUBIN_API FSKKBPlateParams Lerp(const FSKKBPlateParams& From, const FSKKBPlateParams& To, float Alpha, float SelectionAlpha);
}

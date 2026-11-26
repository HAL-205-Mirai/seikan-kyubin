#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "Engine/DataAsset.h"
#include "UI/Style/SKKBStyleProfile.h"
#include "SKKBPlateStyle.generated.h"

UENUM(BlueprintType)
enum class ESKKBPlateCornerShape : uint8
{
	/** A straight cut across the corner. */
	Bevel,
	/** A quarter circle. */
	Round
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
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateBorder : public FSKKBPlateLayer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layer", meta=(EditCondition="bEnabled", EditConditionHides))
	ESKKBLineWeight Weight = ESKKBLineWeight::Regular;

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

/** The corners of a plate that take the corner size; the others stay square. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBPlateCorners
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners", meta=(DisplayName="Top Left")) bool bTopLeft = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners", meta=(DisplayName="Top Right")) bool bTopRight = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners", meta=(DisplayName="Bottom Right")) bool bBottomRight = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Corners", meta=(DisplayName="Bottom Left")) bool bBottomLeft = true;
};

/**
 * How one kind of plate looks: a shape and its layers, each with its own switch.
 * The lengths, the angles and the selection motion come from the style profile.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBPlateStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	ESKKBPlateCornerShape CornerShape = ESKKBPlateCornerShape::Bevel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape")
	ESKKBCornerSize CornerSize = ESKKBCornerSize::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(EditCondition="CornerSize != ESKKBCornerSize::None", EditConditionHides))
	FSKKBPlateCorners Corners;

	/** Makes the plate a parallelogram about its centre, at the slant of the style profile. Every layer follows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(DisplayName="Slanted"))
	bool bSlanted = false;

	/** How far outside its layout box the plate may draw; covers the slant, the offset, the outer glow and the brackets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(ClampMin="0"))
	float Bleed = 32.f;

	/** A copy of the plate's shape in one colour, moved by the offset of the style profile and drawn under the plate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Offset", meta=(ShowOnlyInnerProperties)) FSKKBPlateLayer Offset;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(ShowOnlyInnerProperties)) FSKKBPlateLayer Fill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection Fill", meta=(ShowOnlyInnerProperties)) FSKKBPlateSelectionFill SelectionFill;
	/** A band that runs ahead of the edge of the selection fill while the fill moves. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Selection Lead", meta=(ShowOnlyInnerProperties)) FSKKBPlateLayer SelectionLead;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Stripes", meta=(ShowOnlyInnerProperties)) FSKKBPlateLayer Stripes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Border", meta=(ShowOnlyInnerProperties)) FSKKBPlateBorder Border;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Outer Glow", meta=(ShowOnlyInnerProperties)) FSKKBPlateGlow OuterGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Inner Glow", meta=(ShowOnlyInnerProperties)) FSKKBPlateGlow InnerGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Underline", meta=(ShowOnlyInnerProperties)) FSKKBPlateLayer Underline;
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
	SEIKANKYUBIN_API FSKKBPlateParams Resolve(const USKKBPlateStyle* Style, const USKKBStyleProfile& Profile, TFunctionRef<FLinearColor(FName)> GetThemeColor);

	/** The Render Shear X that makes a widget lean with a plate of this style. */
	SEIKANKYUBIN_API float GetContentShearDeg(const USKKBPlateStyle* Style, const USKKBStyleProfile& Profile);

	/**
	 * Every value moves by Alpha, except the selection radius, which moves by SelectionAlpha.
	 * When only one side shows the selection fill or its lead, the result has that side's colour unchanged.
	 */
	SEIKANKYUBIN_API FSKKBPlateParams Lerp(const FSKKBPlateParams& From, const FSKKBPlateParams& To, float Alpha, float SelectionAlpha);
}

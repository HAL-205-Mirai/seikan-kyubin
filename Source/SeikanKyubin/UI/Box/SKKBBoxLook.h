#pragma once

#include "CoreMinimal.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "SKKBBoxLook.generated.h"

UENUM(BlueprintType)
enum class ESKKBUIState : uint8
{
	Default,
	Focus,
	Active,
	/** A UI state only: the widget stays in the focus order. */
	Disabled,
	DisabledFocus
};

/** How a Box looks in its Default state: a shape and its plate layers, the colour of its content and whether it shows. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBBoxLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") ESKKBPlateCornerShape CornerShape = ESKKBPlateCornerShape::Bevel;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape") ESKKBCornerSize CornerSize = ESKKBCornerSize::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(InlineEditConditionToggle)) bool bOverrideCornerRadius = false;
	/** Replaces the radius of the corner size, for this box only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(EditCondition="bOverrideCornerRadius", ClampMin="0")) float CornerRadius = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(EditCondition="bOverrideCornerRadius || CornerSize != ESKKBCornerSize::None", EditConditionHides))
	FSKKBPlateCorners Corners;

	/** Makes the plate a parallelogram about its centre, at the slant of the style profile. Every layer follows it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(DisplayName="Slanted")) bool bSlanted = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(InlineEditConditionToggle)) bool bOverrideSlantDeg = false;
	/** Replaces the slant of the style profile, for this box only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(EditCondition="bOverrideSlantDeg", ClampMin="-45", ClampMax="45")) float SlantDeg = 10.f;

	/** The slant in degrees every reader of this look uses: 0 when not slanted. */
	float GetEffectiveSlantDeg(float ProfileSlantDeg) const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(InlineEditConditionToggle)) bool bOverrideOffsetDistance = false;
	/** Replaces how far the style profile puts the offset layer from the plate, for this box only: X to the right, Y down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shape", meta=(EditCondition="bOverrideOffsetDistance")) FVector2f OffsetDistance = FVector2f(6.f, 6.f);

	FVector2f GetEffectiveOffsetDistance(const FVector2f& ProfileOffset) const { return bOverrideOffsetDistance ? OffsetDistance : ProfileOffset; }

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateLayer Offset;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateLayer Fill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateSelectionFill SelectionFill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateLayer SelectionLead;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateLayer Stripes;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateBorder Border;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateGlow OuterGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateGlow InnerGlow;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateLayer Underline;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layers") FSKKBPlateBrackets Brackets;

	/** The theme palette name of the colour multiplied into the child; none leaves the child as it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Content", meta=(GetOptions="GetThemeTokenOptions")) FName Content;

	/** A Box that does not show collapses. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Content", meta=(DisplayName="Visible")) bool bVisible = true;
};

/** What one state changes in the look: each ticked value replaces the whole value of the level before. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBBoxStateOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Offset = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Offset")) FSKKBPlateLayer Offset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Fill = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Fill")) FSKKBPlateLayer Fill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_SelectionFill = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_SelectionFill")) FSKKBPlateSelectionFill SelectionFill;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_SelectionLead = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_SelectionLead")) FSKKBPlateLayer SelectionLead;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Stripes = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Stripes")) FSKKBPlateLayer Stripes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Border = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Border")) FSKKBPlateBorder Border;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_OuterGlow = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_OuterGlow")) FSKKBPlateGlow OuterGlow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_InnerGlow = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_InnerGlow")) FSKKBPlateGlow InnerGlow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Underline = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Underline")) FSKKBPlateLayer Underline;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Brackets = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Brackets")) FSKKBPlateBrackets Brackets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Content = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Content", GetOptions="GetThemeTokenOptions")) FName Content;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(InlineEditConditionToggle)) bool bOverride_Visible = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Override", meta=(EditCondition="bOverride_Visible", DisplayName="Visible")) bool bVisible = true;

	void ApplyTo(FSKKBBoxLook& Look) const;
};

/** Default <- Focus, Default <- Active, Default <- Disabled <- DisabledFocus. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBBoxStates
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="States") FSKKBBoxStateOverride Focus;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="States") FSKKBBoxStateOverride Active;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="States") FSKKBBoxStateOverride Disabled;
	/** On top of Disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="States") FSKKBBoxStateOverride DisabledFocus;
};

namespace SKKBBox
{
	/** The look a state shows: the Default look with the overrides of the state's cascade applied in order. */
	SEIKANKYUBIN_API FSKKBBoxLook ResolveLook(const FSKKBBoxLook& DefaultLook, const FSKKBBoxStates& States, ESKKBUIState State);

#if WITH_EDITOR
	/**
	 * Gives the value of a ticked override the value of the level before, so the user edits from what the box shows.
	 * OverrideFlag names a bOverride_ member. A value that differs from the C++ default is one the user entered: it stays.
	 */
	SEIKANKYUBIN_API void SeedOverride(const FSKKBBoxLook& DefaultLook, FSKKBBoxStates& States, ESKKBUIState State, FName OverrideFlag);
#endif
}

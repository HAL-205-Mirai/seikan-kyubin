#include "UI/Plate/SKKBPlateStyle.h"

#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Plate/SKKBButtonStyle.h"

namespace
{
	TArray<FName> GetDefaultPaletteNames()
	{
		const UThemePaletteAsset* DefaultPalette = USKKBStyleProfile::Get().DefaultPalette;
		return DefaultPalette ? DefaultPalette->GetTokenNameOptions() : TArray<FName>();
	}
}

TArray<FName> USKKBPlateStyle::GetThemeTokenOptions() const
{
	return GetDefaultPaletteNames();
}

TArray<FName> USKKBButtonStyle::GetThemeTokenOptions() const
{
	return GetDefaultPaletteNames();
}

const FSKKBFlowButtonLook& USKKBButtonStyle::GetLook(ESKKBFlowButtonState State) const
{
	switch (State)
	{
	case ESKKBFlowButtonState::Selected: return Selected;
	case ESKKBFlowButtonState::Pressed: return Pressed;
	case ESKKBFlowButtonState::Locked: return Locked;
	case ESKKBFlowButtonState::LockedSelected: return LockedSelected;
	default: return Normal;
	}
}

FName SKKBPlate::GetParameterName(ESKKBPlateColor Layer)
{
	static const FName Names[] = {
		TEXT("FillColor"), TEXT("SelectionFillColor"), TEXT("StripesColor"), TEXT("BorderColor"),
		TEXT("OuterGlowColor"), TEXT("InnerGlowColor"), TEXT("UnderlineColor"), TEXT("BracketsColor"),
		TEXT("OffsetColor"), TEXT("SelectionLeadColor")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ESKKBPlateColor::Count));
	return Names[static_cast<int32>(Layer)];
}

FName SKKBPlate::GetParameterName(ESKKBPlateScalar Value)
{
	static const FName Names[] = {
		TEXT("Roundness"), TEXT("Bleed"), TEXT("SelectionRadius"),
		TEXT("StripesSpacing"), TEXT("StripesThickness"), TEXT("StripesAngleDeg"),
		TEXT("BorderThickness"), TEXT("BorderDashLength"), TEXT("BorderDashGap"),
		TEXT("OuterGlowRadius"), TEXT("InnerGlowRadius"),
		TEXT("UnderlineHeight"), TEXT("UnderlineInset"),
		TEXT("BracketsArmLength"), TEXT("BracketsThickness"), TEXT("BracketsOffset"), TEXT("BracketsScale"),
		TEXT("SelectionWipe"), TEXT("SelectionWipeAngleDeg"),
		TEXT("SlantDeg"), TEXT("OffsetX"), TEXT("OffsetY"), TEXT("SelectionLeadWidth")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(ESKKBPlateScalar::Count));
	return Names[static_cast<int32>(Value)];
}

FSKKBPlateParams SKKBPlate::Resolve(const USKKBPlateStyle* Style, const USKKBStyleProfile& Profile, TFunctionRef<FLinearColor(FName)> GetThemeColor)
{
	FSKKBPlateParams Params;
	if (!Style)
	{
		return Params;
	}

	const auto ResolveLayer = [&Params, &GetThemeColor](ESKKBPlateColor Layer, const FSKKBPlateLayer& Source)
	{
		FLinearColor Color = Source.Token.IsNone() ? FLinearColor::Transparent : GetThemeColor(Source.Token);
		Color.A *= Source.bEnabled ? Source.Opacity : 0.f;
		Params.Color(Layer) = Color;
	};
	ResolveLayer(ESKKBPlateColor::Fill, Style->Fill);
	ResolveLayer(ESKKBPlateColor::SelectionFill, Style->SelectionFill);
	ResolveLayer(ESKKBPlateColor::Stripes, Style->Stripes);
	ResolveLayer(ESKKBPlateColor::Border, Style->Border);
	ResolveLayer(ESKKBPlateColor::OuterGlow, Style->OuterGlow);
	ResolveLayer(ESKKBPlateColor::InnerGlow, Style->InnerGlow);
	ResolveLayer(ESKKBPlateColor::Underline, Style->Underline);
	ResolveLayer(ESKKBPlateColor::Brackets, Style->Brackets);
	ResolveLayer(ESKKBPlateColor::Offset, Style->Offset);
	ResolveLayer(ESKKBPlateColor::SelectionLead, Style->SelectionLead);

	const FSKKBStyleShape& Shape = Profile.Shape;
	const FSKKBStyleMotion& Motion = Profile.Motion;
	const float Corner = Shape.Corner.Get(Style->CornerSize);
	Params.CornerCut = FVector4f(
		Style->Corners.bTopLeft ? Corner : 0.f, Style->Corners.bTopRight ? Corner : 0.f,
		Style->Corners.bBottomRight ? Corner : 0.f, Style->Corners.bBottomLeft ? Corner : 0.f);
	Params.Scalar(ESKKBPlateScalar::Roundness) = Style->CornerShape == ESKKBPlateCornerShape::Round ? 1.f : 0.f;
	Params.Scalar(ESKKBPlateScalar::Bleed) = Style->Bleed;
	Params.Scalar(ESKKBPlateScalar::SelectionRadius) = Style->SelectionFill.Radius;
	Params.Scalar(ESKKBPlateScalar::StripesSpacing) = Shape.Stripes.Spacing;
	Params.Scalar(ESKKBPlateScalar::StripesThickness) = Shape.Stripes.Thickness;
	Params.Scalar(ESKKBPlateScalar::StripesAngleDeg) = Shape.Stripes.AngleDeg;
	Params.Scalar(ESKKBPlateScalar::BorderThickness) = Shape.Line.Get(Style->Border.Weight);
	Params.Scalar(ESKKBPlateScalar::BorderDashLength) = Style->Border.DashLength;
	Params.Scalar(ESKKBPlateScalar::BorderDashGap) = Style->Border.DashGap;
	Params.Scalar(ESKKBPlateScalar::OuterGlowRadius) = Style->OuterGlow.Radius;
	Params.Scalar(ESKKBPlateScalar::InnerGlowRadius) = Style->InnerGlow.Radius;
	Params.Scalar(ESKKBPlateScalar::BracketsArmLength) = Style->Brackets.ArmLength;
	Params.Scalar(ESKKBPlateScalar::BracketsThickness) = Style->Brackets.Thickness;
	Params.Scalar(ESKKBPlateScalar::BracketsOffset) = Style->Brackets.Offset;
	Params.Scalar(ESKKBPlateScalar::BracketsScale) = Style->Brackets.Scale;
	Params.Scalar(ESKKBPlateScalar::UnderlineHeight) = Shape.Underline.Height;
	Params.Scalar(ESKKBPlateScalar::UnderlineInset) = Shape.Underline.Inset;
	Params.Scalar(ESKKBPlateScalar::SelectionWipe) = Motion.SelectionShape == ESKKBPlateSelectionShape::Wipe ? 1.f : 0.f;
	Params.Scalar(ESKKBPlateScalar::SelectionWipeAngleDeg) = Motion.WipeAngleDeg;
	Params.Scalar(ESKKBPlateScalar::SlantDeg) = Style->bSlanted ? Shape.SlantDeg : 0.f;
	Params.Scalar(ESKKBPlateScalar::OffsetX) = Shape.Offset.X;
	Params.Scalar(ESKKBPlateScalar::OffsetY) = Shape.Offset.Y;
	Params.Scalar(ESKKBPlateScalar::SelectionLeadWidth) = Motion.SelectionLeadWidth;
	return Params;
}

float SKKBPlate::GetContentShearDeg(const USKKBPlateStyle* Style, const USKKBStyleProfile& Profile)
{
	return Style && Style->bSlanted ? -Profile.Shape.SlantDeg : 0.f;
}

FSKKBPlateParams SKKBPlate::Lerp(const FSKKBPlateParams& From, const FSKKBPlateParams& To, float Alpha, float SelectionAlpha)
{
	FSKKBPlateParams Params;
	for (int32 Index = 0; Index < Params.Colors.Num(); ++Index)
	{
		Params.Colors[Index] = FMath::Lerp(From.Colors[Index], To.Colors[Index], Alpha);
	}
	for (int32 Index = 0; Index < Params.Scalars.Num(); ++Index)
	{
		Params.Scalars[Index] = FMath::Lerp(From.Scalars[Index], To.Scalars[Index], Alpha);
	}
	// The radius alone shows and hides the selection fill and its lead: fading their colour at the same time would mix it with the plate under it.
	for (const ESKKBPlateColor Layer : {ESKKBPlateColor::SelectionFill, ESKKBPlateColor::SelectionLead})
	{
		const FLinearColor& FromColor = From.Color(Layer);
		const FLinearColor& ToColor = To.Color(Layer);
		if (FromColor.A <= 0.f || ToColor.A <= 0.f)
		{
			Params.Color(Layer) = FromColor.A > 0.f ? FromColor : ToColor;
		}
	}
	Params.CornerCut = FMath::Lerp(From.CornerCut, To.CornerCut, Alpha);
	Params.Scalar(ESKKBPlateScalar::SelectionRadius) =
		FMath::Lerp(From.Scalar(ESKKBPlateScalar::SelectionRadius), To.Scalar(ESKKBPlateScalar::SelectionRadius), SelectionAlpha);
	return Params;
}

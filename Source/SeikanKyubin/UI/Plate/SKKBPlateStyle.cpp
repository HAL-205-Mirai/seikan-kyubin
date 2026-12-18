#include "UI/Plate/SKKBPlateStyle.h"

#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Box/SKKBBoxLook.h"
#include "UI/Palette/ThemePaletteAsset.h"

TArray<FName> SKKBPlate::GetDefaultPaletteTokenNames()
{
	const UThemePaletteAsset* DefaultPalette = USKKBStyleProfile::Get().DefaultPalette;
	return DefaultPalette ? DefaultPalette->GetTokenNameOptions() : TArray<FName>();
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

namespace
{
	/** Everything but the bleed and the selection shape: a plate style and a Box look hold the same shape and layers under the same names. */
	template <typename LookType>
	FSKKBPlateParams ResolveShapeAndLayers(const LookType& Look, const USKKBStyleProfile& Profile, TFunctionRef<FLinearColor(FName)> GetThemeColor)
	{
		FSKKBPlateParams Params;
		const auto ResolveLayer = [&Params, &GetThemeColor](ESKKBPlateColor Layer, const FSKKBPlateLayer& Source)
		{
			FLinearColor Color = Source.Token.IsNone() ? FLinearColor::Transparent : GetThemeColor(Source.Token);
			Color.A *= Source.bEnabled ? Source.Opacity : 0.f;
			Params.Color(Layer) = Color;
		};
		ResolveLayer(ESKKBPlateColor::Fill, Look.Fill);
		ResolveLayer(ESKKBPlateColor::SelectionFill, Look.SelectionFill);
		ResolveLayer(ESKKBPlateColor::Stripes, Look.Stripes);
		ResolveLayer(ESKKBPlateColor::Border, Look.Border);
		ResolveLayer(ESKKBPlateColor::OuterGlow, Look.OuterGlow);
		ResolveLayer(ESKKBPlateColor::InnerGlow, Look.InnerGlow);
		ResolveLayer(ESKKBPlateColor::Underline, Look.Underline);
		ResolveLayer(ESKKBPlateColor::Brackets, Look.Brackets);
		ResolveLayer(ESKKBPlateColor::Offset, Look.Offset);
		ResolveLayer(ESKKBPlateColor::SelectionLead, Look.SelectionLead);

		const FSKKBStyleShape& Shape = Profile.Shape;
		const float Corner = Look.bOverrideCornerRadius ? Look.CornerRadius : Shape.Corner.Get(Look.CornerSize);
		Params.CornerCut = FVector4f(
			Look.Corners.bTopLeft ? Corner : 0.f, Look.Corners.bTopRight ? Corner : 0.f,
			Look.Corners.bBottomRight ? Corner : 0.f, Look.Corners.bBottomLeft ? Corner : 0.f);
		Params.Scalar(ESKKBPlateScalar::Roundness) = Look.CornerShape == ESKKBPlateCornerShape::Round ? 1.f : 0.f;
		Params.Scalar(ESKKBPlateScalar::SelectionRadius) = Look.SelectionFill.Radius;
		Params.Scalar(ESKKBPlateScalar::StripesSpacing) = Shape.Stripes.Spacing;
		Params.Scalar(ESKKBPlateScalar::StripesThickness) = Shape.Stripes.Thickness;
		Params.Scalar(ESKKBPlateScalar::StripesAngleDeg) = Shape.Stripes.AngleDeg;
		Params.Scalar(ESKKBPlateScalar::BorderThickness) = Look.Border.bOverrideThickness ? Look.Border.Thickness : Shape.Line.Get(Look.Border.Weight);
		Params.Scalar(ESKKBPlateScalar::BorderDashLength) = Look.Border.DashLength;
		Params.Scalar(ESKKBPlateScalar::BorderDashGap) = Look.Border.DashGap;
		Params.Scalar(ESKKBPlateScalar::OuterGlowRadius) = Look.OuterGlow.Radius;
		Params.Scalar(ESKKBPlateScalar::InnerGlowRadius) = Look.InnerGlow.Radius;
		Params.Scalar(ESKKBPlateScalar::BracketsArmLength) = Look.Brackets.ArmLength;
		Params.Scalar(ESKKBPlateScalar::BracketsThickness) = Look.Brackets.Thickness;
		Params.Scalar(ESKKBPlateScalar::BracketsOffset) = Look.Brackets.Offset;
		Params.Scalar(ESKKBPlateScalar::BracketsScale) = Look.Brackets.Scale;
		Params.Scalar(ESKKBPlateScalar::UnderlineHeight) = Shape.Underline.Height;
		Params.Scalar(ESKKBPlateScalar::UnderlineInset) = Shape.Underline.Inset;
		Params.Scalar(ESKKBPlateScalar::SlantDeg) = Look.GetEffectiveSlantDeg(Shape.SlantDeg);
		const FVector2f Offset = Look.GetEffectiveOffsetDistance(Shape.Offset);
		Params.Scalar(ESKKBPlateScalar::OffsetX) = Offset.X;
		Params.Scalar(ESKKBPlateScalar::OffsetY) = Offset.Y;
		return Params;
	}
}

FSKKBPlateParams SKKBPlate::Resolve(const FSKKBBoxLook& Look, const USKKBStyleProfile& Profile, const FVector2D& PlateSize, TFunctionRef<FLinearColor(FName)> GetThemeColor)
{
	FSKKBPlateParams Params = ResolveShapeAndLayers(Look, Profile, GetThemeColor);
	const FSKKBStyleSelection& Selection = Profile.Shape.Selection;
	Params.Scalar(ESKKBPlateScalar::Bleed) = ComputeBleed(Look, Profile, PlateSize);
	Params.Scalar(ESKKBPlateScalar::SelectionRadius) = Look.SelectionFill.bEnabled ? Look.SelectionFill.Radius : 0.f;
	Params.Scalar(ESKKBPlateScalar::SelectionWipe) = Selection.Shape == ESKKBPlateSelectionShape::Wipe ? 1.f : 0.f;
	Params.Scalar(ESKKBPlateScalar::SelectionWipeAngleDeg) = Selection.WipeAngleDeg;
	Params.Scalar(ESKKBPlateScalar::SelectionLeadWidth) = Selection.LeadWidth;
	return Params;
}

float SKKBPlate::ComputeBleed(const FSKKBBoxLook& Look, const USKKBStyleProfile& Profile, const FVector2D& PlateSize)
{
	const float SlantOverhang = FMath::Tan(FMath::DegreesToRadians(FMath::Abs(Look.GetEffectiveSlantDeg(Profile.Shape.SlantDeg)))) * static_cast<float>(PlateSize.Y) * 0.5f;

	float LayerExtent = 0.f;
	if (Look.Offset.bEnabled)
	{
		const FVector2f Offset = Look.GetEffectiveOffsetDistance(Profile.Shape.Offset);
		LayerExtent = FMath::Max(LayerExtent, FMath::Max(FMath::Abs(Offset.X), FMath::Abs(Offset.Y)));
	}
	if (Look.OuterGlow.bEnabled)
	{
		LayerExtent = FMath::Max(LayerExtent, Look.OuterGlow.Radius);
	}
	if (Look.Brackets.bEnabled)
	{
		const float ScaleGrowth = FMath::Max(Look.Brackets.Scale - 1.f, 0.f) * 0.5f * static_cast<float>(FMath::Max(PlateSize.X, PlateSize.Y));
		LayerExtent = FMath::Max(LayerExtent, Look.Brackets.Offset + Look.Brackets.Thickness + Look.Brackets.ArmLength + ScaleGrowth);
	}
	return SlantOverhang + LayerExtent;
}

void SKKBPlate::WriteMaterial(UMaterialInstanceDynamic& Material, const FSKKBPlateParams& Params, const FVector2D& PlateSize, const FVector2D& SelectionOrigin)
{
	for (int32 Index = 0; Index < Params.Colors.Num(); ++Index)
	{
		Material.SetVectorParameterValue(GetParameterName(static_cast<ESKKBPlateColor>(Index)), Params.Colors[Index]);
	}
	for (int32 Index = 0; Index < Params.Scalars.Num(); ++Index)
	{
		Material.SetScalarParameterValue(GetParameterName(static_cast<ESKKBPlateScalar>(Index)), Params.Scalars[Index]);
	}
	Material.SetVectorParameterValue(TEXT("CornerCut"), FLinearColor(Params.CornerCut.X, Params.CornerCut.Y, Params.CornerCut.Z, Params.CornerCut.W));
	Material.SetVectorParameterValue(TEXT("PlateSize"), FLinearColor(PlateSize.X, PlateSize.Y, 0.f, 0.f));
	Material.SetVectorParameterValue(TEXT("SelectionOrigin"), FLinearColor(SelectionOrigin.X, SelectionOrigin.Y, 0.f, 0.f));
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

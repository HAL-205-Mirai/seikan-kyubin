#include "ViewFlowTiltBox.h"

#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ViewFlowLibrary.h"

namespace
{
	// The scalar parameter names of M_ViewFlowTiltWarp.
	namespace WarpParameter
	{
		const FName RotationY(TEXT("RotationY"));
		const FName RotationX(TEXT("RotationX"));
		const FName Perspective(TEXT("Perspective"));
		const FName PerspectiveOriginX(TEXT("PerspectiveOriginX"));
		const FName PerspectiveOriginY(TEXT("PerspectiveOriginY"));
		const FName TransformOriginX(TEXT("TransformOriginX"));
		const FName TransformOriginY(TEXT("TransformOriginY"));
		const FName RetainerWidth(TEXT("RetainerWidth"));
		const FName RetainerHeight(TEXT("RetainerHeight"));
		const FName TexelScaleX(TEXT("TexelScaleX"));
		const FName TexelScaleY(TEXT("TexelScaleY"));
	}

	FVector2f PanelSizeInBox(const FViewFlowTiltSettings& Settings, const FVector2f& BoxSize)
	{
		return FVector2f(FMath::Max(BoxSize.X - 2.f * Settings.ContentMargin, 0.f), FMath::Max(BoxSize.Y - 2.f * Settings.ContentMargin, 0.f));
	}

	FVector2f PointInPanel(const FViewFlowTiltSettings& Settings, const FVector2f& BoxSize, const FVector2f& PanelRatio)
	{
		return FVector2f(Settings.ContentMargin, Settings.ContentMargin) + PanelSizeInBox(Settings, BoxSize) * PanelRatio;
	}

	// SRetainerWidget rounds the render target size (SRetainerWidget.cpp, RenderTargetWidth), and the brush squeezes it back.
	FVector2f RoundedRenderTargetSize(const FVector2f& PixelSize)
	{
		return FVector2f(FMath::Max(FMath::RoundToFloat(PixelSize.X), 1.f), FMath::Max(FMath::RoundToFloat(PixelSize.Y), 1.f));
	}
}

FVector2f ViewFlowTilt::PerspectiveOriginInBox(const FViewFlowTiltSettings& Settings, const FVector2f& BoxSize)
{
	return PointInPanel(Settings, BoxSize, Settings.PerspectiveOrigin);
}

FViewFlowTiltWarpParameters ViewFlowTilt::ComputeWarpParameters(const FViewFlowTiltSettings& Settings, const FVector2f& BoxSize, const FVector2f& PixelSize)
{
	FViewFlowTiltWarpParameters Parameters;
	Parameters.RotationYDegrees = Settings.RotationYDegrees + Settings.Parallax.X * Settings.ParallaxRotationDegrees.X;
	Parameters.RotationXDegrees = Settings.RotationXDegrees + Settings.Parallax.Y * Settings.ParallaxRotationDegrees.Y;
	Parameters.Perspective = Settings.Perspective;
	Parameters.PerspectiveOrigin = PerspectiveOriginInBox(Settings, BoxSize);
	Parameters.TransformOrigin = PointInPanel(Settings, BoxSize, Settings.TransformOrigin);
	Parameters.RetainerSize = BoxSize;
	Parameters.TexelScale = PixelSize / RoundedRenderTargetSize(PixelSize);
	return Parameters;
}

FVector2f ViewFlowTilt::ComputeParallaxTranslation(const FViewFlowTiltSettings& Settings)
{
	return Settings.Parallax * Settings.ParallaxOffset;
}

FWidgetTransform ViewFlowTilt::ComputeLiftTransform(const float Perspective, const float Lift, const FVector2f& PerspectiveOrigin, const FVector2f& PivotPoint)
{
	const float DistanceToEye = Perspective - Lift;
	if (Lift == 0.f || DistanceToEye <= KINDA_SMALL_NUMBER)
	{
		return FWidgetTransform();
	}

	const float Scale = Perspective / DistanceToEye;
	const FVector2f Translation = (PerspectiveOrigin - PivotPoint) * (1.f - Scale);
	return FWidgetTransform(FVector2D(Translation), FVector2D(Scale, Scale), FVector2D::ZeroVector, 0.f);
}

UViewFlowTiltBox::UViewFlowTiltBox(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	TiltWarpMaterial = FSoftObjectPath(TEXT("/ViewFlow/M_ViewFlowTiltWarp.M_ViewFlowTiltWarp"));
#if WITH_EDITORONLY_DATA
	// Flat in the designer, so the content lines up with the layout guides; Effect > Show Effects In Designer shows the tilt.
	bShowEffectsInDesigner = false;
#endif
}

void UViewFlowTiltBox::SetTiltEnabled(const bool bEnabled)
{
	bTiltEnabled = bEnabled;
	ApplyEnabledState();
}

void UViewFlowTiltBox::SetParallaxEnabled(const bool bEnabled)
{
	bParallaxEnabled = bEnabled;
	ReportParallaxActive();
}

void UViewFlowTiltBox::SetParallax(const FVector2D& InParallax)
{
	ParallaxValue = InParallax;
}

bool UViewFlowTiltBox::IsParallaxEffective() const
{
	return bTiltEnabled && bParallaxEnabled;
}

void UViewFlowTiltBox::RefreshTilt()
{
	ApplyParallaxTranslation();

	UMaterialInstanceDynamic* Material = GetEffectMaterial();
	const FGeometry& Geometry = GetCachedGeometry();
	const FVector2f BoxSize = Geometry.GetLocalSize();
	if (!bTiltEnabled || !Material || BoxSize.IsNearlyZero())
	{
		return;
	}

	const FVector2f PixelSize = BoxSize * Geometry.GetAccumulatedRenderTransform().GetMatrix().GetScale().GetVector();
	const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(GetSettings(), BoxSize, PixelSize);

	Material->SetScalarParameterValue(WarpParameter::RotationY, Parameters.RotationYDegrees);
	Material->SetScalarParameterValue(WarpParameter::RotationX, Parameters.RotationXDegrees);
	Material->SetScalarParameterValue(WarpParameter::Perspective, Parameters.Perspective);
	Material->SetScalarParameterValue(WarpParameter::PerspectiveOriginX, Parameters.PerspectiveOrigin.X);
	Material->SetScalarParameterValue(WarpParameter::PerspectiveOriginY, Parameters.PerspectiveOrigin.Y);
	Material->SetScalarParameterValue(WarpParameter::TransformOriginX, Parameters.TransformOrigin.X);
	Material->SetScalarParameterValue(WarpParameter::TransformOriginY, Parameters.TransformOrigin.Y);
	Material->SetScalarParameterValue(WarpParameter::RetainerWidth, Parameters.RetainerSize.X);
	Material->SetScalarParameterValue(WarpParameter::RetainerHeight, Parameters.RetainerSize.Y);
	Material->SetScalarParameterValue(WarpParameter::TexelScaleX, Parameters.TexelScale.X);
	Material->SetScalarParameterValue(WarpParameter::TexelScaleY, Parameters.TexelScale.Y);
}

void UViewFlowTiltBox::ApplyParallaxTranslation()
{
	const FVector2D Translation(ViewFlowTilt::ComputeParallaxTranslation(GetSettings()));
	if (GetRenderTransform().Translation != Translation)
	{
		SetRenderTranslation(Translation);
	}
}

void UViewFlowTiltBox::ApplyLift(UWidget* Widget, const float Lift)
{
	if (!Widget)
	{
		return;
	}

	FWidgetTransform Transform;
	const FGeometry& BoxGeometry = GetCachedGeometry();
	const FGeometry& WidgetGeometry = Widget->GetCachedGeometry();
	const bool bCanLift = bTiltEnabled && Lift != 0.f && !BoxGeometry.GetLocalSize().IsNearlyZero() && !WidgetGeometry.GetLocalSize().IsNearlyZero();
	if (bCanLift)
	{
		// Layout positions, not the render-space ones: those include this widget's own lift.
		const FVector2f BoxTopLeft = BoxGeometry.GetAccumulatedLayoutTransform().GetTranslation();
		const FVector2f WidgetTopLeft = WidgetGeometry.GetAccumulatedLayoutTransform().GetTranslation();
		const FVector2f WidgetSize = WidgetGeometry.GetLocalSize() * WidgetGeometry.Scale;
		const FVector2f PivotInAbsolute = WidgetTopLeft + WidgetSize * FVector2f(Widget->GetRenderTransformPivot());
		const FVector2f PivotPoint = (PivotInAbsolute - BoxTopLeft) / BoxGeometry.Scale;
		const FVector2f EyeOrigin = ViewFlowTilt::PerspectiveOriginInBox(GetSettings(), BoxGeometry.GetLocalSize());
		Transform = ViewFlowTilt::ComputeLiftTransform(Perspective, Lift, EyeOrigin, PivotPoint);
	}

	if (Widget->GetRenderTransform() != Transform)
	{
		Widget->SetRenderTransform(Transform);
	}
}

FViewFlowTiltSettings UViewFlowTiltBox::GetSettings() const
{
	FViewFlowTiltSettings Settings;
	Settings.RotationYDegrees = RotationY;
	Settings.RotationXDegrees = RotationX;
	Settings.Perspective = Perspective;
	Settings.TransformOrigin = FVector2f(TransformOrigin);
	Settings.PerspectiveOrigin = FVector2f(PerspectiveOrigin);
	Settings.ContentMargin = ContentMargin;
	Settings.ParallaxRotationDegrees = FVector2f(ParallaxRotation);
	Settings.ParallaxOffset = FVector2f(ParallaxOffset);
	Settings.Parallax = IsParallaxEffective() ? FVector2f(ParallaxValue) : FVector2f::ZeroVector;
	return Settings;
}

void UViewFlowTiltBox::SynchronizeProperties()
{
	ApplyEnabledState();
	Super::SynchronizeProperties();
}

void UViewFlowTiltBox::ApplyEnabledState()
{
	SetRetainRendering(bTiltEnabled);
	SetEffectMaterial(bTiltEnabled ? TiltWarpMaterial.LoadSynchronous() : nullptr);
	ReportParallaxActive();
}

void UViewFlowTiltBox::ReportParallaxActive() const
{
	const UWorld* World = GetWorld();
	if (bReportParallaxToDirector && World && World->IsGameWorld())
	{
		UViewFlowLibrary::SetParallaxActive(this, IsParallaxEffective());
	}
}

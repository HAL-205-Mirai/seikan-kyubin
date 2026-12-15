#pragma once

#include "CoreMinimal.h"
#include "Components/RetainerBox.h"
#include "Slate/WidgetTransform.h"
#include "ViewFlowTiltBox.generated.h"

/** The tilt settings of a UViewFlowTiltBox. Origins are ratios of the panel rectangle (the box minus the content margin). */
struct FViewFlowTiltSettings
{
	float RotationYDegrees = 14.f;
	float RotationXDegrees = 0.f;
	float Perspective = 1344.f;
	FVector2f TransformOrigin = FVector2f(0.f, 0.5f);
	FVector2f PerspectiveOrigin = FVector2f(0.5f, 0.5f);
	float ContentMargin = 24.f;
	/** The extra degrees at a parallax of (1, 1): X turns about the vertical axis, Y about the horizontal one. */
	FVector2f ParallaxRotationDegrees = FVector2f(4.f, -2.5f);
	FVector2f Parallax = FVector2f::ZeroVector;
	/** The panel's translation in stage units at a parallax of (1, 1). */
	FVector2f ParallaxOffset = FVector2f(-11.52f, -11.52f);
};

/** What the warp material needs: lengths in the box's local units, texel scale unitless. */
struct FViewFlowTiltWarpParameters
{
	float RotationYDegrees = 0.f;
	float RotationXDegrees = 0.f;
	float Perspective = 0.f;
	FVector2f PerspectiveOrigin = FVector2f::ZeroVector;
	FVector2f TransformOrigin = FVector2f::ZeroVector;
	FVector2f RetainerSize = FVector2f::ZeroVector;
	/** Pixel size over rounded render target size: samples the render target 1:1 (SRetainerWidget rounds it). */
	FVector2f TexelScale = FVector2f(1.f, 1.f);
};

namespace ViewFlowTilt
{
	/** The perspective origin in the box's local units. */
	VIEWFLOW_API FVector2f PerspectiveOriginInBox(const FViewFlowTiltSettings& Settings, const FVector2f& BoxSize);

	/** PixelSize is the box's size in render target pixels. */
	VIEWFLOW_API FViewFlowTiltWarpParameters ComputeWarpParameters(const FViewFlowTiltSettings& Settings, const FVector2f& BoxSize, const FVector2f& PixelSize);

	/** The box's own render translation: Parallax times ParallaxOffset. */
	VIEWFLOW_API FVector2f ComputeParallaxTranslation(const FViewFlowTiltSettings& Settings);

	/**
	 * The 2D approximation of translating a widget towards the viewer by Lift: a scale of P / (P - Lift) about the perspective origin.
	 * PivotPoint is where the widget's render transform pivot lies, in the same space as PerspectiveOrigin. Lift 0 is the identity.
	 */
	VIEWFLOW_API FWidgetTransform ComputeLiftTransform(float Perspective, float Lift, const FVector2f& PerspectiveOrigin, const FVector2f& PivotPoint);
}

/**
 * A retainer box that tilts its content in 3D: it draws the content to a render target and shows it through a perspective
 * warp material. Switched off it draws the content directly, with no render target and no material.
 */
UCLASS()
class VIEWFLOW_API UViewFlowTiltBox : public URetainerBox
{
	GENERATED_BODY()

public:
	UViewFlowTiltBox(const FObjectInitializer& ObjectInitializer);

	/** Off draws the content flat, without the render target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt", meta=(DisplayName="Enabled"))
	bool bTiltEnabled = true;

	/** Degrees about the vertical axis; positive turns the right edge away from the viewer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt")
	float RotationY = 14.f;

	/** Degrees about the horizontal axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt")
	float RotationX = 0.f;

	/** Distance from the eye to the panel, in widget units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt", meta=(ClampMin="1"))
	float Perspective = 1344.f;

	/** The rotation pivot as a ratio of the panel rectangle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt")
	FVector2D TransformOrigin = FVector2D(0.0, 0.5);

	/** The eye position as a ratio of the panel rectangle. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt")
	FVector2D PerspectiveOrigin = FVector2D(0.5, 0.5);

	/** Distance from the panel edges to the box edges: room for what lifts or tilts outside the panel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="3D Tilt", meta=(ClampMin="0"))
	float ContentMargin = 24.f;

	/** The parallax moves the panel's angles. It needs the 3D tilt on as well, and it also switches the ship's parallax. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax", meta=(DisplayName="Enabled", EditCondition="bTiltEnabled"))
	bool bParallaxEnabled = true;

	/** Degrees added at a parallax of (1, 1): X to the rotation about the vertical axis, Y to the one about the horizontal axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax")
	FVector2D ParallaxRotation = FVector2D(4.0, -2.5);

	/** Translation in stage units added at a parallax of (1, 1); the default moves the panel against the parallax. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax")
	FVector2D ParallaxOffset = FVector2D(-11.52, -11.52);

	/** Off for a box outside the menu (a HUD instrument): its switches then leave the director's parallax alone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Parallax", meta=(DisplayName="Report To Director"))
	bool bReportParallaxToDirector = true;

	UFUNCTION(BlueprintCallable, Category="3D Tilt")
	void SetTiltEnabled(bool bEnabled);

	UFUNCTION(BlueprintCallable, Category="Parallax")
	void SetParallaxEnabled(bool bEnabled);

	/** The parallax to apply at the next RefreshTilt; the owning panel passes the director's. */
	void SetParallax(const FVector2D& InParallax);

	/** Both switches are on. */
	bool IsParallaxEffective() const;

	/** Writes the warp parameters for the box's current size. The owning panel calls it every frame: a retainer box has no tick of its own. */
	void RefreshTilt();

	/** Sets the box's render translation to the parallax offset, and back to zero while the parallax is not effective. */
	void ApplyParallaxTranslation();

	/** Moves a widget inside the box towards the viewer by Lift (widget units). Lift 0, or a disabled box, restores the widget's transform. */
	UFUNCTION(BlueprintCallable, Category="3D Tilt")
	void ApplyLift(UWidget* Widget, float Lift);

	/** The settings with the parallax added only while it is effective. */
	FViewFlowTiltSettings GetSettings() const;

protected:
	virtual void SynchronizeProperties() override;

private:
	void ApplyEnabledState();

	/** Tells the director whether the parallax may follow the stick; only in a running game, not in the designer. */
	void ReportParallaxActive() const;

	FVector2D ParallaxValue = FVector2D::ZeroVector;

	/** Loaded on first use: a hard reference in the constructor loads it too early, and the editor then asserts when the material's graph is edited. */
	UPROPERTY()
	TSoftObjectPtr<UMaterialInterface> TiltWarpMaterial;
};

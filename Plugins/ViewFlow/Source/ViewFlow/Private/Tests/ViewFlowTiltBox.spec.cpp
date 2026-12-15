#include "Misc/AutomationTest.h"

#include "Components/Image.h"
#include "Engine/World.h"
#include "ViewFlowDirector.h"
#include "ViewFlowTiltBox.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// The main menu panel (460.8 x 697.27) plus the 24 unit margin, at 1280x720 (2/3 of the 1920x1080 stage).
	const FVector2f TiltBoxSize(508.8f, 745.27f);
	const FVector2f TiltPixelSize(339.2f, 496.8467f);
	constexpr float TiltTolerance = 0.001f;
}

BEGIN_DEFINE_SPEC(FViewFlowTiltBoxSpec, "ViewFlow.TiltBox",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FViewFlowTiltSettings Settings;

	/** The warp angles a box with both switches as given draws at a parallax of (1, 1). */
	FViewFlowTiltWarpParameters WarpOf(const bool bTiltEnabled, const bool bParallaxEnabled) const
	{
		UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
		Box->SetTiltEnabled(bTiltEnabled);
		Box->SetParallaxEnabled(bParallaxEnabled);
		Box->SetParallax(FVector2D(1.0, 1.0));
		return ViewFlowTilt::ComputeWarpParameters(Box->GetSettings(), TiltBoxSize, TiltPixelSize);
	}

	void TestVector(const TCHAR* What, const FVector2f& Actual, const FVector2f& Expected, const float VectorTolerance = TiltTolerance)
	{
		TestEqual(*FString::Printf(TEXT("%s X"), What), Actual.X, Expected.X, VectorTolerance);
		TestEqual(*FString::Printf(TEXT("%s Y"), What), Actual.Y, Expected.Y, VectorTolerance);
	}

END_DEFINE_SPEC(FViewFlowTiltBoxSpec)

void FViewFlowTiltBoxSpec::Define()
{
	BeforeEach([this]()
	{
		Settings = FViewFlowTiltSettings();
	});

	Describe("warp parameters", [this]()
	{
		It("passes the angles and the perspective through", [this]()
		{
			Settings.RotationYDegrees = 20.f;
			Settings.RotationXDegrees = -2.5f;
			Settings.Perspective = 1000.f;
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestEqual(TEXT("rotation Y"), Parameters.RotationYDegrees, 20.f);
			TestEqual(TEXT("rotation X"), Parameters.RotationXDegrees, -2.5f);
			TestEqual(TEXT("perspective"), Parameters.Perspective, 1000.f);
		});

		It("passes the box size as the retainer size", [this]()
		{
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestVector(TEXT("retainer size"), Parameters.RetainerSize, TiltBoxSize);
		});

		It("places the origins inside the content margin", [this]()
		{
			Settings.ContentMargin = 50.f;
			Settings.TransformOrigin = FVector2f(0.f, 0.f);
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestVector(TEXT("transform origin"), Parameters.TransformOrigin, FVector2f(50.f, 50.f));
			TestVector(TEXT("perspective origin"), Parameters.PerspectiveOrigin, FVector2f(50.f + 0.5f * (508.8f - 100.f), 50.f + 0.5f * (745.27f - 100.f)));
		});

		It("places the origins as ratios of the panel", [this]()
		{
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestVector(TEXT("transform origin"), Parameters.TransformOrigin, FVector2f(24.f, 24.f + 348.635f));
			TestVector(TEXT("perspective origin"), Parameters.PerspectiveOrigin, FVector2f(24.f + 230.4f, 24.f + 348.635f));
			TestVector(TEXT("perspective origin in box"), ViewFlowTilt::PerspectiveOriginInBox(Settings, TiltBoxSize), Parameters.PerspectiveOrigin);
		});

		It("scales the texel lookup by pixel size over rounded render target size", [this]()
		{
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestVector(TEXT("texel scale"), Parameters.TexelScale, FVector2f(339.2f / 339.f, 496.8467f / 497.f), 0.00001f);
		});

		It("has a texel scale of 1 when the pixel size is whole", [this]()
		{
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, FVector2f(509.f, 745.f));
			TestVector(TEXT("texel scale"), Parameters.TexelScale, FVector2f(1.f, 1.f));
		});
	});

	Describe("parallax", [this]()
	{
		It("adds the parallax times the rotation to the angles", [this]()
		{
			Settings.Parallax = FVector2f(0.5f, -1.f);
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestEqual(TEXT("rotation Y"), Parameters.RotationYDegrees, 14.f + 0.5f * 4.f, TiltTolerance);
			TestEqual(TEXT("rotation X"), Parameters.RotationXDegrees, 0.f + -1.f * -2.5f, TiltTolerance);
		});

		It("tilts and moves the panel up the screen for a parallax pushed up", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Box->SetParallax(FVector2D(0.0, 1.0));
			Box->ApplyParallaxTranslation();
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Box->GetSettings(), TiltBoxSize, TiltPixelSize);
			TestEqual(TEXT("rotation X"), Parameters.RotationXDegrees, 0.f - 2.5f, TiltTolerance);
			TestEqual(TEXT("translation Y"), Box->GetRenderTransform().Translation.Y, -11.52, 1e-3);
		});

		It("leaves the angles at a parallax of 0", [this]()
		{
			const FViewFlowTiltWarpParameters Parameters = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestEqual(TEXT("rotation Y"), Parameters.RotationYDegrees, 14.f);
			TestEqual(TEXT("rotation X"), Parameters.RotationXDegrees, 0.f);
		});

		It("starts enabled with the prototype's rotation", [this]()
		{
			const UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			TestTrue(TEXT("enabled"), Box->bParallaxEnabled);
			TestEqual(TEXT("rotation"), Box->ParallaxRotation, FVector2D(4.0, -2.5));
			TestTrue(TEXT("effective"), Box->IsParallaxEffective());
		});

		It("moves the angles only while the 3D tilt and the parallax are both on", [this]()
		{
			const FViewFlowTiltWarpParameters BothOn = WarpOf(true, true);
			TestEqual(TEXT("both on: rotation Y"), BothOn.RotationYDegrees, 18.f, TiltTolerance);
			TestEqual(TEXT("both on: rotation X"), BothOn.RotationXDegrees, -2.5f, TiltTolerance);

			for (const TPair<bool, bool>& Switches : { TPair<bool, bool>(true, false), TPair<bool, bool>(false, true), TPair<bool, bool>(false, false) })
			{
				const FViewFlowTiltWarpParameters Parameters = WarpOf(Switches.Key, Switches.Value);
				const FString Case = FString::Printf(TEXT("tilt %d, parallax %d"), Switches.Key, Switches.Value);
				TestEqual(*(Case + TEXT(": rotation Y")), Parameters.RotationYDegrees, 14.f, TiltTolerance);
				TestEqual(*(Case + TEXT(": rotation X")), Parameters.RotationXDegrees, 0.f, TiltTolerance);
			}
		});

		It("is effective only while both switches are on", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Box->SetParallaxEnabled(false);
			TestFalse(TEXT("parallax off"), Box->IsParallaxEffective());
			Box->SetParallaxEnabled(true);
			Box->SetTiltEnabled(false);
			TestFalse(TEXT("tilt off"), Box->IsParallaxEffective());
		});

		It("tells the director when a switch changes in a game world", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			World->InitializeActorsForPlay(FURL());
			AViewFlowDirector* Director = World->SpawnActor<AViewFlowDirector>();
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(World);

			Box->SetParallaxEnabled(false);
			TestFalse(TEXT("parallax switch off"), Director->IsParallaxActive());
			Box->SetParallaxEnabled(true);
			TestTrue(TEXT("parallax switch on"), Director->IsParallaxActive());
			Box->SetTiltEnabled(false);
			TestFalse(TEXT("tilt switch off"), Director->IsParallaxActive());
			Box->SetTiltEnabled(true);
			TestTrue(TEXT("tilt switch on"), Director->IsParallaxActive());

			World->DestroyWorld(false);
		});

		It("leaves the director alone while its report is off", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			World->InitializeActorsForPlay(FURL());
			AViewFlowDirector* Director = World->SpawnActor<AViewFlowDirector>();
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(World);
			TestTrue(TEXT("reports by default"), Box->bReportParallaxToDirector);

			Box->bReportParallaxToDirector = false;
			Box->SetParallaxEnabled(false);
			TestTrue(TEXT("parallax switch off"), Director->IsParallaxActive());
			Box->SetTiltEnabled(false);
			TestTrue(TEXT("tilt switch off"), Director->IsParallaxActive());

			World->DestroyWorld(false);
		});
	});

	Describe("parallax offset", [this]()
	{
		It("starts against the parallax, at the prototype near-layer distance", [this]()
		{
			const UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			TestEqual(TEXT("offset"), Box->ParallaxOffset, FVector2D(-11.52, -11.52));
		});

		It("is the parallax times the offset", [this]()
		{
			Settings.Parallax = FVector2f(0.5f, -1.f);
			Settings.ParallaxOffset = FVector2f(-10.f, 4.f);
			TestVector(TEXT("translation"), ViewFlowTilt::ComputeParallaxTranslation(Settings), FVector2f(-5.f, -4.f));
		});

		It("is zero at a parallax of 0", [this]()
		{
			TestVector(TEXT("translation"), ViewFlowTilt::ComputeParallaxTranslation(Settings), FVector2f::ZeroVector);
		});

		It("moves the box only while the 3D tilt and the parallax are both on", [this]()
		{
			for (const TPair<bool, bool>& Switches : { TPair<bool, bool>(true, true), TPair<bool, bool>(true, false), TPair<bool, bool>(false, true), TPair<bool, bool>(false, false) })
			{
				UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
				Box->SetTiltEnabled(Switches.Key);
				Box->SetParallaxEnabled(Switches.Value);
				Box->SetParallax(FVector2D(1.0, 1.0));
				Box->ApplyParallaxTranslation();

				const FVector2D Expected = Switches.Key && Switches.Value ? FVector2D(-11.52, -11.52) : FVector2D::ZeroVector;
				const FString Case = FString::Printf(TEXT("tilt %d, parallax %d"), Switches.Key, Switches.Value);
				TestTrue(*(Case + TEXT(": translation")), Box->GetRenderTransform().Translation.Equals(Expected, TiltTolerance));
			}
		});

		It("restores the translation when a switch turns off", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Box->SetParallax(FVector2D(1.0, 0.5));
			Box->ApplyParallaxTranslation();
			TestTrue(TEXT("on"), Box->GetRenderTransform().Translation.Equals(FVector2D(-11.52, -5.76), TiltTolerance));
			Box->SetParallaxEnabled(false);
			Box->ApplyParallaxTranslation();
			TestTrue(TEXT("off"), Box->GetRenderTransform().Translation.IsZero());
		});

		It("leaves the warp parameters alone", [this]()
		{
			Settings.Parallax = FVector2f(1.f, 1.f);
			const FViewFlowTiltWarpParameters Reference = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			Settings.ParallaxOffset = FVector2f(50.f, -30.f);
			const FViewFlowTiltWarpParameters Moved = ViewFlowTilt::ComputeWarpParameters(Settings, TiltBoxSize, TiltPixelSize);
			TestVector(TEXT("transform origin"), Moved.TransformOrigin, Reference.TransformOrigin);
			TestVector(TEXT("perspective origin"), Moved.PerspectiveOrigin, Reference.PerspectiveOrigin);
			TestVector(TEXT("texel scale"), Moved.TexelScale, Reference.TexelScale);
		});
	});

	Describe("lift transform", [this]()
	{
		const FVector2f Origin(254.4f, 372.6f);

		It("scales by P / (P - Lift)", [this, Origin]()
		{
			const FWidgetTransform Transform = ViewFlowTilt::ComputeLiftTransform(1344.f, 38.4f, Origin, Origin);
			const float ExpectedScale = 1344.f / (1344.f - 38.4f);
			TestEqual(TEXT("scale X"), static_cast<float>(Transform.Scale.X), ExpectedScale, TiltTolerance);
			TestEqual(TEXT("scale Y"), static_cast<float>(Transform.Scale.Y), ExpectedScale, TiltTolerance);
		});

		It("does not move a widget whose pivot is the perspective origin", [this, Origin]()
		{
			const FWidgetTransform Transform = ViewFlowTilt::ComputeLiftTransform(1344.f, 38.4f, Origin, Origin);
			TestEqual(TEXT("translation X"), static_cast<float>(Transform.Translation.X), 0.f, TiltTolerance);
			TestEqual(TEXT("translation Y"), static_cast<float>(Transform.Translation.Y), 0.f, TiltTolerance);
		});

		It("scales about the perspective origin when the pivot lies elsewhere", [this, Origin]()
		{
			const FVector2f Pivot(100.f, 200.f);
			const FWidgetTransform Transform = ViewFlowTilt::ComputeLiftTransform(1344.f, 38.4f, Origin, Pivot);
			const float Scale = static_cast<float>(Transform.Scale.X);
			const FVector2f PivotAfter = FVector2f(Pivot.X + static_cast<float>(Transform.Translation.X), Pivot.Y + static_cast<float>(Transform.Translation.Y));
			TestVector(TEXT("pivot after lift"), PivotAfter, Origin + (Pivot - Origin) * Scale);
		});

		It("is the identity at Lift 0", [this, Origin]()
		{
			const FWidgetTransform Transform = ViewFlowTilt::ComputeLiftTransform(1344.f, 0.f, Origin, FVector2f(100.f, 200.f));
			TestTrue(TEXT("identity"), Transform.IsIdentity());
		});

		It("is the identity when the lift reaches the eye", [this, Origin]()
		{
			const FWidgetTransform Transform = ViewFlowTilt::ComputeLiftTransform(1344.f, 1344.f, Origin, FVector2f(100.f, 200.f));
			TestTrue(TEXT("identity"), Transform.IsIdentity());
		});
	});

	Describe("tilt box", [this]()
	{
		It("starts enabled with the prototype's values", [this]()
		{
			const UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			TestTrue(TEXT("enabled"), Box->bTiltEnabled);
			TestEqual(TEXT("rotation Y"), Box->RotationY, 14.f);
			TestEqual(TEXT("rotation X"), Box->RotationX, 0.f);
			TestEqual(TEXT("perspective"), Box->Perspective, 1344.f);
			TestEqual(TEXT("transform origin"), Box->TransformOrigin, FVector2D(0.0, 0.5));
			TestEqual(TEXT("perspective origin"), Box->PerspectiveOrigin, FVector2D(0.5, 0.5));
			TestEqual(TEXT("content margin"), Box->ContentMargin, 24.f);
		});

		It("starts flat in the designer", [this]()
		{
			const UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			const FBoolProperty* ShowInDesigner = FindFProperty<FBoolProperty>(URetainerBox::StaticClass(), TEXT("bShowEffectsInDesigner"));
			if (TestNotNull(TEXT("the engine's designer switch"), ShowInDesigner))
			{
				TestFalse(TEXT("show effects in designer"), ShowInDesigner->GetPropertyValue_InContainer(Box));
			}
		});

		It("retains the render and uses the warp material while enabled", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Box->SetTiltEnabled(true);
			TestTrue(TEXT("retains rendering"), Box->IsRetainRendering());
			TestNotNull(TEXT("effect material"), Box->GetEffectMaterialInterface());
			TestEqual(TEXT("texture parameter"), Box->GetTextureParameter(), FName(TEXT("Texture")));
		});

		It("draws flat, with no render target and no material, while disabled", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Box->SetTiltEnabled(false);
			TestFalse(TEXT("enabled"), Box->bTiltEnabled);
			TestFalse(TEXT("retains rendering"), Box->IsRetainRendering());
			TestNull(TEXT("effect material"), Box->GetEffectMaterialInterface());
		});

		It("restores the retained render and the material when enabled again", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			Box->SetTiltEnabled(false);
			Box->SetTiltEnabled(true);
			TestTrue(TEXT("retains rendering"), Box->IsRetainRendering());
			TestNotNull(TEXT("effect material"), Box->GetEffectMaterialInterface());
		});

		It("restores a widget's transform when lift is 0", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			UImage* Image = NewObject<UImage>(GetTransientPackage());
			Image->SetRenderTransform(FWidgetTransform(FVector2D(5.0, 5.0), FVector2D(2.0, 2.0), FVector2D::ZeroVector, 0.f));
			Box->ApplyLift(Image, 0.f);
			TestTrue(TEXT("identity"), Image->GetRenderTransform().IsIdentity());
		});

		It("restores a widget's transform when the box is disabled", [this]()
		{
			UViewFlowTiltBox* Box = NewObject<UViewFlowTiltBox>(GetTransientPackage());
			UImage* Image = NewObject<UImage>(GetTransientPackage());
			Image->SetRenderTransform(FWidgetTransform(FVector2D(5.0, 5.0), FVector2D(2.0, 2.0), FVector2D::ZeroVector, 0.f));
			Box->SetTiltEnabled(false);
			Box->ApplyLift(Image, 38.4f);
			TestTrue(TEXT("identity"), Image->GetRenderTransform().IsIdentity());
		});
	});
}

#endif

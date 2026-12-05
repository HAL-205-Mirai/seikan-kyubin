#include "Misc/AutomationTest.h"

#include "Delivery/Presentation/DestinationArrowConfig.h"
#include "Delivery/Presentation/DestinationArrowLook.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Misc/DataValidation.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FDestinationArrowAssetsSpec, "SKKB.Delivery.DestinationArrowAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UDestinationArrowLook* MakeLook(float FillOpacity, float EdgeOpacity) const
	{
		UDestinationArrowLook* Look = NewObject<UDestinationArrowLook>(GetTransientPackage());
		Look->FillOpacity = FillOpacity;
		Look->EdgeOpacity = EdgeOpacity;
		return Look;
	}

	UDestinationArrowConfig* MakeTunedConfig() const
	{
		UDestinationArrowConfig* Config = NewObject<UDestinationArrowConfig>(GetTransientPackage());
		Config->ArrowMesh = NewObject<UStaticMesh>(GetTransientPackage());
		Config->ArrowMaterial = NewObject<UMaterial>(GetTransientPackage());
		Config->DefaultLook = MakeLook(0.35f, 0.9f);
		Config->DepthCm = 200.f;
		Config->LengthInSlot = 0.8f;
		Config->ViewElevationDeg = 35.f;
		return Config;
	}

#if WITH_EDITOR
	void ExpectErrors(const TCHAR* What, const UObject& Asset, int32 ExpectedErrors)
	{
		FDataValidationContext Context;
		const EDataValidationResult Expected = ExpectedErrors > 0 ? EDataValidationResult::Invalid : EDataValidationResult::Valid;
		TestTrue(*FString::Printf(TEXT("%s: result"), What), Asset.IsDataValid(Context) == Expected);
		TestEqual(*FString::Printf(TEXT("%s: errors"), What), static_cast<int32>(Context.GetNumErrors()), ExpectedErrors);
	}
#endif

END_DEFINE_SPEC(FDestinationArrowAssetsSpec)

void FDestinationArrowAssetsSpec::Define()
{
#if WITH_EDITOR
	Describe("UDestinationArrowLook", [this]()
	{
		It("is invalid data while both opacities are 0", [this]()
		{
			ExpectErrors(TEXT("a new look"), *NewObject<UDestinationArrowLook>(GetTransientPackage()), 1);
		});

		It("is valid data with either opacity above 0", [this]()
		{
			ExpectErrors(TEXT("fill only"), *MakeLook(0.35f, 0.f), 0);
			ExpectErrors(TEXT("edge only"), *MakeLook(0.f, 0.9f), 0);
			});

			It("keeps back faces as opaque as front faces by default", [this]()
			{
				TestEqual(TEXT("BackFaceOpacity"), NewObject<UDestinationArrowLook>(GetTransientPackage())->BackFaceOpacity, 1.f);
		});
	});

	Describe("UDestinationArrowConfig", [this]()
	{
		It("is invalid data with no mesh, material or look and every size 0", [this]()
		{
			ExpectErrors(TEXT("a new config"), *NewObject<UDestinationArrowConfig>(GetTransientPackage()), 5);
		});

		It("names each missing part or zero size on its own", [this]()
		{
			const TFunction<void(UDestinationArrowConfig&)> Breaks[] = {
				[](UDestinationArrowConfig& Config) { Config.ArrowMesh = nullptr; },
				[](UDestinationArrowConfig& Config) { Config.ArrowMaterial = nullptr; },
				[](UDestinationArrowConfig& Config) { Config.DefaultLook = nullptr; },
				[](UDestinationArrowConfig& Config) { Config.DepthCm = 0.f; },
				[](UDestinationArrowConfig& Config) { Config.LengthInSlot = 0.f; },
			};
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(Breaks); ++Index)
			{
				UDestinationArrowConfig* Config = MakeTunedConfig();
				Breaks[Index](*Config);
				ExpectErrors(*FString::Printf(TEXT("break %d"), Index), *Config, 1);
			}
		});

		It("is valid data when tuned, at any elevation", [this]()
		{
			ExpectErrors(TEXT("tuned"), *MakeTunedConfig(), 0);
			UDestinationArrowConfig* Level = MakeTunedConfig();
			Level->ViewElevationDeg = 0.f;
			ExpectErrors(TEXT("elevation 0"), *Level, 0);
			UDestinationArrowConfig* LookingDown = MakeTunedConfig();
			LookingDown->ViewElevationDeg = -35.f;
			ExpectErrors(TEXT("elevation -35"), *LookingDown, 0);
		});
	});
#endif
}

#endif

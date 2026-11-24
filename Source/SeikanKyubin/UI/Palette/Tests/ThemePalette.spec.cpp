#include "Misc/AutomationTest.h"

#include "ColorManagement/TransferFunctions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Flow/Tests/SKKBFlowButtonTestListener.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/DataValidation.h"
#include "Subsystems/SubsystemCollection.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Palette/ThemePaletteSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace ThemePaletteTest
{
	FLinearColor FromSrgb(float R, float G, float B, float A = 1.f)
	{
		return FLinearColor(UE::Color::DecodeSRGB(R), UE::Color::DecodeSRGB(G), UE::Color::DecodeSRGB(B), A);
	}

	FLinearColor ToSrgb(const FLinearColor& Linear)
	{
		return FLinearColor(UE::Color::EncodeSRGB(Linear.R), UE::Color::EncodeSRGB(Linear.G), UE::Color::EncodeSRGB(Linear.B), Linear.A);
	}

	const FLinearColor Orange = FromSrgb(1.f, 0.5f, 0.f, 0.8f);
	const FLinearColor Azure = FromSrgb(0.f, 0.5f, 1.f, 0.5f);

	FThemeToken MakeToken(FName Name, EThemeTokenRule Rule, FName From, float Amount = 0.f, FName MixWith = NAME_None)
	{
		FThemeToken Token;
		Token.Name = Name;
		Token.Rule = Rule;
		Token.From = From;
		Token.Amount = Amount;
		Token.MixWith = MixWith;
		return Token;
	}

	UThemePaletteAsset* MakePalette(const FLinearColor& OrangeColor = Orange)
	{
		UThemePaletteAsset* Palette = NewObject<UThemePaletteAsset>(GetTransientPackage());
		FThemeSwatch& First = Palette->Swatches.AddDefaulted_GetRef();
		First.Name = TEXT("orange");
		First.Color = OrangeColor;
		FThemeSwatch& Second = Palette->Swatches.AddDefaulted_GetRef();
		Second.Name = TEXT("azure");
		Second.Color = Azure;
		return Palette;
	}

	UWorld* MakeGameWorld(UGameInstance* GameInstance)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, nullptr, true);
		World->SetGameInstance(GameInstance);
		World->InitWorld();
		return World;
	}
}

BEGIN_DEFINE_SPEC(FThemePaletteSpec, "SKKB.Palette",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void TestSrgb(const TCHAR* What, const TMap<FName, FLinearColor>& Colors, FName Name, const FLinearColor& ExpectedSrgb)
	{
		const FLinearColor* Color = Colors.Find(Name);
		if (!TestNotNull(*FString::Printf(TEXT("%s is resolved"), What), Color)) return;
		const FLinearColor Srgb = ThemePaletteTest::ToSrgb(*Color);
		TestEqual(*FString::Printf(TEXT("%s R"), What), Srgb.R, ExpectedSrgb.R, 1e-4f);
		TestEqual(*FString::Printf(TEXT("%s G"), What), Srgb.G, ExpectedSrgb.G, 1e-4f);
		TestEqual(*FString::Printf(TEXT("%s B"), What), Srgb.B, ExpectedSrgb.B, 1e-4f);
		TestEqual(*FString::Printf(TEXT("%s A"), What), Srgb.A, ExpectedSrgb.A, 1e-4f);
	}

	void TestHsl(const TCHAR* What, const FVector3f& Actual, const FVector3f& Expected)
	{
		TestEqual(*FString::Printf(TEXT("%s hue"), What), Actual.X, Expected.X, 1e-3f);
		TestEqual(*FString::Printf(TEXT("%s saturation"), What), Actual.Y, Expected.Y, 1e-4f);
		TestEqual(*FString::Printf(TEXT("%s lightness"), What), Actual.Z, Expected.Z, 1e-4f);
	}

#if WITH_EDITOR
	void TestOneError(const TCHAR* What, const UThemePaletteAsset& Palette)
	{
		FDataValidationContext Context;
		TestTrue(*FString::Printf(TEXT("%s is invalid"), What), Palette.IsDataValid(Context) == EDataValidationResult::Invalid);
		TestEqual(*FString::Printf(TEXT("%s errors"), What), static_cast<int32>(Context.GetNumErrors()), 1);
	}
#endif

END_DEFINE_SPEC(FThemePaletteSpec)

void FThemePaletteSpec::Define()
{
	using namespace ThemePaletteTest;

	Describe("HSL", [this]()
	{
		It("converts sRGB to CSS HSL", [this]()
		{
			TestHsl(TEXT("orange"), ThemePaletteColor::SrgbToHsl(FLinearColor(1.f, 0.5f, 0.f)), FVector3f(30.f, 1.f, 0.5f));
			TestHsl(TEXT("hsl(188 100% 64%)"), ThemePaletteColor::SrgbToHsl(FLinearColor(0.28f, 0.904f, 1.f)), FVector3f(188.f, 1.f, 0.64f));
			TestHsl(TEXT("grey"), ThemePaletteColor::SrgbToHsl(FLinearColor(0.5f, 0.5f, 0.5f)), FVector3f(0.f, 0.f, 0.5f));
		});

		It("converts CSS HSL to sRGB", [this]()
		{
			const FLinearColor Srgb = ThemePaletteColor::HslToSrgb(FVector3f(188.f, 1.f, 0.64f));
			TestEqual(TEXT("R"), Srgb.R, 0.28f, 1e-4f);
			TestEqual(TEXT("G"), Srgb.G, 0.904f, 1e-4f);
			TestEqual(TEXT("B"), Srgb.B, 1.f, 1e-4f);
		});

		It("returns the same sRGB after a round trip", [this]()
		{
			const FLinearColor Colors[] =
			{
				FLinearColor(1.f, 0.f, 0.f), FLinearColor(0.2f, 0.7f, 0.3f), FLinearColor(0.1f, 0.2f, 0.9f),
				FLinearColor(0.9f, 0.1f, 0.6f), FLinearColor(0.f, 0.f, 0.f), FLinearColor(1.f, 1.f, 1.f),
			};
			for (const FLinearColor& Color : Colors)
			{
				const FLinearColor RoundTrip = ThemePaletteColor::HslToSrgb(ThemePaletteColor::SrgbToHsl(Color));
				const FString What = Color.ToString();
				TestEqual(*FString::Printf(TEXT("%s R"), *What), RoundTrip.R, Color.R, 1e-4f);
				TestEqual(*FString::Printf(TEXT("%s G"), *What), RoundTrip.G, Color.G, 1e-4f);
				TestEqual(*FString::Printf(TEXT("%s B"), *What), RoundTrip.B, Color.B, 1e-4f);
			}
		});
	});

	Describe("Resolve", [this]()
	{
		It("keeps the swatches", [this]()
		{
			const TMap<FName, FLinearColor> Colors = MakePalette()->Resolve();
			TestEqual(TEXT("two colours"), Colors.Num(), 2);
			TestSrgb(TEXT("orange"), Colors, TEXT("orange"), FLinearColor(1.f, 0.5f, 0.f, 0.8f));
		});

		It("copies the source for Same, from a swatch or an earlier token", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("copy"), EThemeTokenRule::Same, TEXT("orange")));
			Palette->Tokens.Add(MakeToken(TEXT("copyOfCopy"), EThemeTokenRule::Same, TEXT("copy")));
			const TMap<FName, FLinearColor> Colors = Palette->Resolve();
			TestSrgb(TEXT("copy"), Colors, TEXT("copy"), FLinearColor(1.f, 0.5f, 0.f, 0.8f));
			TestSrgb(TEXT("copy of copy"), Colors, TEXT("copyOfCopy"), FLinearColor(1.f, 0.5f, 0.f, 0.8f));
		});

		It("replaces the alpha for SetAlpha", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("faded"), EThemeTokenRule::SetAlpha, TEXT("orange"), 0.4f));
			TestSrgb(TEXT("faded"), Palette->Resolve(), TEXT("faded"), FLinearColor(1.f, 0.5f, 0.f, 0.4f));
		});

		It("replaces the HSL lightness and keeps the alpha for SetLightness", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("dark"), EThemeTokenRule::SetLightness, TEXT("orange"), 0.25f));
			TestSrgb(TEXT("dark"), Palette->Resolve(), TEXT("dark"), FLinearColor(0.5f, 0.25f, 0.f, 0.8f));
		});

		It("blends the sRGB channels and the alpha by Amount for Mix", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("blend"), EThemeTokenRule::Mix, TEXT("orange"), 0.25f, TEXT("azure")));
			TestSrgb(TEXT("blend"), Palette->Resolve(), TEXT("blend"), FLinearColor(0.75f, 0.5f, 0.25f, 0.725f));
		});

		It("uses the Override colour when bOverride is set, whatever the rule", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			FThemeToken& Token = Palette->Tokens.Add_GetRef(MakeToken(TEXT("fixed"), EThemeTokenRule::Mix, TEXT("orange"), 0.5f, TEXT("azure")));
			Token.bOverride = true;
			Token.Override = FLinearColor(0.1f, 0.2f, 0.3f, 0.4f);
			const TMap<FName, FLinearColor> Colors = Palette->Resolve();
			const FLinearColor* Fixed = Colors.Find(TEXT("fixed"));
			if (!TestNotNull(TEXT("fixed is resolved"), Fixed)) return;
			TestEqual(TEXT("fixed"), *Fixed, FLinearColor(0.1f, 0.2f, 0.3f, 0.4f));
		});
	});

#if WITH_EDITOR
	Describe("IsDataValid", [this]()
	{
		It("accepts swatches and tokens that name earlier entries", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("copy"), EThemeTokenRule::Same, TEXT("orange")));
			Palette->Tokens.Add(MakeToken(TEXT("blend"), EThemeTokenRule::Mix, TEXT("copy"), 0.5f, TEXT("azure")));
			FThemeToken& Fixed = Palette->Tokens.Add_GetRef(MakeToken(TEXT("fixed"), EThemeTokenRule::Same, NAME_None));
			Fixed.bOverride = true;
			FDataValidationContext Context;
			TestTrue(TEXT("valid"), Palette->IsDataValid(Context) == EDataValidationResult::Valid);
			TestEqual(TEXT("no errors"), static_cast<int32>(Context.GetNumErrors()), 0);
		});

		It("rejects a token that names a later token", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("early"), EThemeTokenRule::Same, TEXT("late")));
			Palette->Tokens.Add(MakeToken(TEXT("late"), EThemeTokenRule::Same, TEXT("orange")));
			TestOneError(TEXT("forward reference"), *Palette);
		});

		It("rejects a name used twice across swatches and tokens", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("orange"), EThemeTokenRule::Same, TEXT("azure")));
			TestOneError(TEXT("duplicate"), *Palette);
		});

		It("rejects a Mix without MixWith", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(TEXT("blend"), EThemeTokenRule::Mix, TEXT("orange"), 0.5f));
			TestOneError(TEXT("mix without MixWith"), *Palette);
		});

		It("rejects an empty name", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Add(MakeToken(NAME_None, EThemeTokenRule::Same, TEXT("orange")));
			TestOneError(TEXT("empty name"), *Palette);
		});
	});
#endif

	Describe("subsystem", [this]()
	{
		It("changes GetColor and broadcasts OnPaletteChanged once per SetPalette", [this]()
		{
			UThemePaletteSubsystem* Subsystem = NewObject<UThemePaletteSubsystem>(NewObject<UGameInstance>(GEngine));
			USKKBFlowButtonTestListener* Listener = NewObject<USKKBFlowButtonTestListener>(Subsystem);
			Subsystem->OnPaletteChanged.AddDynamic(Listener, &USKKBFlowButtonTestListener::OnClicked);

			Subsystem->SetPalette(MakePalette());
			TestEqual(TEXT("first palette"), Subsystem->GetColor(TEXT("orange")), Orange);
			TestEqual(TEXT("one broadcast"), Listener->ClickCount, 1);

			Subsystem->SetPalette(MakePalette(Azure));
			TestEqual(TEXT("second palette"), Subsystem->GetColor(TEXT("orange")), Azure);
			TestEqual(TEXT("one more broadcast"), Listener->ClickCount, 2);
		});

		It("has no colours without a DefaultPalette, and warns once per unknown token", [this]()
		{
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>());
			UThemePaletteSubsystem* Subsystem = NewObject<UThemePaletteSubsystem>(NewObject<UGameInstance>(GEngine));
			FSubsystemCollection<UGameInstanceSubsystem> UnusedCollection;
			Subsystem->Initialize(UnusedCollection);
			ON_SCOPE_EXIT { Subsystem->Deinitialize(); };

			const FName Missing(*FString::Printf(TEXT("missing%s"), *FGuid::NewGuid().ToString()));
			AddExpectedMessage(*Missing.ToString(), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1, false);
			TestEqual(TEXT("magenta"), Subsystem->GetColor(Missing), FLinearColor(1.f, 0.f, 1.f));
			TestEqual(TEXT("still magenta"), Subsystem->GetColor(Missing), FLinearColor(1.f, 0.f, 1.f));
		});

		It("writes the DefaultPalette to the target collection of each game world of its game instance", [this]()
		{
			UMaterialParameterCollection* Collection = NewObject<UMaterialParameterCollection>(GetTransientPackage());
			FCollectionVectorParameter& Parameter = Collection->VectorParameters.AddDefaulted_GetRef();
			Parameter.ParameterName = TEXT("orange");
			Parameter.DefaultValue = FLinearColor::Black;

			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(MakePalette()));
			TGuardValue<TSoftObjectPtr<UMaterialParameterCollection>> CollectionGuard(Settings->TargetCollection, TSoftObjectPtr<UMaterialParameterCollection>(Collection));

			UGameInstance* GameInstance = NewObject<UGameInstance>(GEngine);
			UThemePaletteSubsystem* Subsystem = NewObject<UThemePaletteSubsystem>(GameInstance);
			FSubsystemCollection<UGameInstanceSubsystem> UnusedCollection;
			Subsystem->Initialize(UnusedCollection);
			ON_SCOPE_EXIT { Subsystem->Deinitialize(); };

			UWorld* OwnWorld = MakeGameWorld(GameInstance);
			ON_SCOPE_EXIT { OwnWorld->DestroyWorld(false); };
			UWorld* OtherWorld = MakeGameWorld(NewObject<UGameInstance>(GEngine));
			ON_SCOPE_EXIT { OtherWorld->DestroyWorld(false); };

			FLinearColor OwnValue;
			TestTrue(TEXT("own world has the parameter"),
				OwnWorld->GetParameterCollectionInstance(Collection)->GetVectorParameterValue(TEXT("orange"), OwnValue));
			TestEqual(TEXT("own world gets the palette colour"), OwnValue, Orange);
			FLinearColor OtherValue;
			OtherWorld->GetParameterCollectionInstance(Collection)->GetVectorParameterValue(TEXT("orange"), OtherValue);
			TestEqual(TEXT("another game instance's world keeps the default"), OtherValue, FLinearColor::Black);
		});
	});

	Describe("library", [this]()
	{
		It("resolves the DefaultPalette without a game instance", [this]()
		{
			UThemePaletteSettings* Settings = GetMutableDefault<UThemePaletteSettings>();
			TGuardValue<TSoftObjectPtr<UThemePaletteAsset>> PaletteGuard(Settings->DefaultPalette, TSoftObjectPtr<UThemePaletteAsset>(MakePalette()));
			TestEqual(TEXT("linear colour"), UThemePaletteLibrary::GetThemeColor(nullptr, TEXT("orange")), Orange);
			TestEqual(TEXT("slate colour"),
				UThemePaletteLibrary::GetThemeSlateColor(nullptr, TEXT("orange")).GetSpecifiedColor(), Orange);
		});
	});
}

#endif

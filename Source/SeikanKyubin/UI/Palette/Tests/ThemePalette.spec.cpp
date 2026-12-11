#include "Misc/AutomationTest.h"

#include "ColorManagement/TransferFunctions.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "Misc/DataValidation.h"
#include "Subsystems/SubsystemCollection.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Palette/Tests/ThemePaletteTestListener.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "Audio/Tests/SKKBBgmProfileTestGuard.h"
#include "Audio/Tests/SKKBSfxProfileTestGuard.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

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

	FThemeToken MakeToken(EThemeTokenRule Rule, FName From, float Amount = 0.f, FName MixWith = NAME_None)
	{
		FThemeToken Token;
		Token.Rule = Rule;
		Token.From = From;
		Token.Amount = Amount;
		Token.MixWith = MixWith;
		return Token;
	}

	/** Accent is orange and Sub is azure; the tokens have no source. */
	UThemePaletteAsset* MakePalette(const FLinearColor& AccentColor = Orange)
	{
		UThemePaletteAsset* Palette = NewObject<UThemePaletteAsset>(GetTransientPackage());
		Palette->Swatches.Accent = AccentColor;
		Palette->Swatches.Sub = Azure;
		return Palette;
	}

	/** Every token copies Accent, so the palette passes the data validation. */
	UThemePaletteAsset* MakeValidPalette()
	{
		UThemePaletteAsset* Palette = MakePalette();
		for (TFieldIterator<FStructProperty> Field(FThemeTokens::StaticStruct()); Field; ++Field)
		{
			*Field->ContainerPtrToValuePtr<FThemeToken>(&Palette->Tokens) = MakeToken(EThemeTokenRule::Same, TEXT("accent"));
		}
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
			TestHsl(TEXT("accent"), ThemePaletteColor::SrgbToHsl(FLinearColor(1.f, 0.5f, 0.f)), FVector3f(30.f, 1.f, 0.5f));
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

		It("reads an HDR channel as 1, so the saturation stays finite", [this]()
		{
			TestHsl(TEXT("HDR red"), ThemePaletteColor::SrgbToHsl(FLinearColor(2.f, 0.f, 0.f)), FVector3f(0.f, 1.f, 0.5f));
		});
	});

	Describe("Resolve", [this]()
	{
		It("has one colour for each swatch field and leaves out a token with no source", [this]()
		{
			const TMap<FName, FLinearColor> Colors = MakePalette()->Resolve();
			TestEqual(TEXT("the eight swatches"), Colors.Num(), 8);
			TestSrgb(TEXT("accent"), Colors, TEXT("accent"), FLinearColor(1.f, 0.5f, 0.f, 0.8f));
			TestSrgb(TEXT("sub"), Colors, TEXT("sub"), FLinearColor(0.f, 0.5f, 1.f, 0.5f));
		});

		It("has every swatch and token when each token has a source", [this]()
		{
			TestEqual(TEXT("8 swatches and 18 tokens"), MakeValidPalette()->Resolve().Num(), 26);
		});

		It("has a surface colour for what cannot be used", [this]()
		{
			TestNotNull(TEXT("disabled"), MakeValidPalette()->Resolve().Find(TEXT("disabled")));
		});

		It("finds a colour by the name of its field in any letter case", [this]()
		{
			const TMap<FName, FLinearColor> Colors = MakeValidPalette()->Resolve();
			TestNotNull(TEXT("selGlow"), Colors.Find(TEXT("selGlow")));
			TestNotNull(TEXT("SelGlow"), Colors.Find(TEXT("SelGlow")));
			TestNull(TEXT("plate2 is not a colour"), Colors.Find(TEXT("plate2")));
			TestNull(TEXT("glass2 is not a colour"), Colors.Find(TEXT("glass2")));
		});

		It("copies the source for Same, from a swatch or an earlier token", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Plate = MakeToken(EThemeTokenRule::Same, TEXT("accent"));
			Palette->Tokens.Line = MakeToken(EThemeTokenRule::Same, TEXT("plate"));
			const TMap<FName, FLinearColor> Colors = Palette->Resolve();
			TestSrgb(TEXT("copy"), Colors, TEXT("plate"), FLinearColor(1.f, 0.5f, 0.f, 0.8f));
			TestSrgb(TEXT("copy of copy"), Colors, TEXT("line"), FLinearColor(1.f, 0.5f, 0.f, 0.8f));
		});

		It("leaves out a token that names a later token", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Plate = MakeToken(EThemeTokenRule::Same, TEXT("line"));
			Palette->Tokens.Line = MakeToken(EThemeTokenRule::Same, TEXT("accent"));
			TestNull(TEXT("plate"), Palette->Resolve().Find(TEXT("plate")));
		});

		It("replaces the alpha for SetAlpha", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Glass = MakeToken(EThemeTokenRule::SetAlpha, TEXT("accent"), 0.4f);
			TestSrgb(TEXT("faded"), Palette->Resolve(), TEXT("glass"), FLinearColor(1.f, 0.5f, 0.f, 0.4f));
		});

		It("replaces the HSL lightness and keeps the alpha for SetLightness", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Dim = MakeToken(EThemeTokenRule::SetLightness, TEXT("accent"), 0.25f);
			TestSrgb(TEXT("dark"), Palette->Resolve(), TEXT("dim"), FLinearColor(0.5f, 0.25f, 0.f, 0.8f));
		});

		It("blends the sRGB channels and the alpha by Amount for Mix", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.LockSel = MakeToken(EThemeTokenRule::Mix, TEXT("accent"), 0.25f, TEXT("sub"));
			TestSrgb(TEXT("blend"), Palette->Resolve(), TEXT("lockSel"), FLinearColor(0.75f, 0.5f, 0.25f, 0.725f));
		});

		It("uses the Override colour when bOverride is set, whatever the rule", [this]()
		{
			UThemePaletteAsset* Palette = MakePalette();
			Palette->Tokens.Plate = MakeToken(EThemeTokenRule::Mix, TEXT("accent"), 0.5f, TEXT("sub"));
			Palette->Tokens.Plate.bOverride = true;
			Palette->Tokens.Plate.Override = FLinearColor(0.1f, 0.2f, 0.3f, 0.4f);
			const TMap<FName, FLinearColor> Colors = Palette->Resolve();
			const FLinearColor* Fixed = Colors.Find(TEXT("plate"));
			if (!TestNotNull(TEXT("plate is resolved"), Fixed)) return;
			TestEqual(TEXT("plate"), *Fixed, FLinearColor(0.1f, 0.2f, 0.3f, 0.4f));
		});
	});

#if WITH_EDITOR
	Describe("IsDataValid", [this]()
	{
		It("accepts tokens that name a swatch or an earlier token, and a token with an Override", [this]()
		{
			UThemePaletteAsset* Palette = MakeValidPalette();
			Palette->Tokens.Line = MakeToken(EThemeTokenRule::Mix, TEXT("plate"), 0.5f, TEXT("sub"));
			Palette->Tokens.Dim = MakeToken(EThemeTokenRule::Same, NAME_None);
			Palette->Tokens.Dim.bOverride = true;
			FDataValidationContext Context;
			TestTrue(TEXT("valid"), Palette->IsDataValid(Context) == EDataValidationResult::Valid);
			TestEqual(TEXT("no errors"), static_cast<int32>(Context.GetNumErrors()), 0);
		});

		It("rejects a token that names a later token", [this]()
		{
			UThemePaletteAsset* Palette = MakeValidPalette();
			Palette->Tokens.Plate = MakeToken(EThemeTokenRule::Same, TEXT("line"));
			TestOneError(TEXT("forward reference"), *Palette);
		});

		It("rejects a token with no source", [this]()
		{
			UThemePaletteAsset* Palette = MakeValidPalette();
			Palette->Tokens.Hair = FThemeToken();
			TestOneError(TEXT("no source"), *Palette);
		});

		It("rejects a Mix without MixWith", [this]()
		{
			UThemePaletteAsset* Palette = MakeValidPalette();
			Palette->Tokens.LockSel = MakeToken(EThemeTokenRule::Mix, TEXT("accent"), 0.5f);
			TestOneError(TEXT("mix without MixWith"), *Palette);
		});
	});
#endif

	Describe("subsystem", [this]()
	{
		It("changes GetColor and broadcasts OnPaletteChanged once per SetPalette", [this]()
		{
			UThemePaletteSubsystem* Subsystem = NewObject<UThemePaletteSubsystem>(NewObject<UGameInstance>(GEngine));
			UThemePaletteTestListener* Listener = NewObject<UThemePaletteTestListener>(Subsystem);
			Subsystem->OnPaletteChanged.AddDynamic(Listener, &UThemePaletteTestListener::OnPaletteChanged);

			Subsystem->SetPalette(MakePalette());
			TestEqual(TEXT("first palette"), Subsystem->GetColor(TEXT("accent")), Orange);
			TestEqual(TEXT("one broadcast"), Listener->BroadcastCount, 1);

			Subsystem->SetPalette(MakePalette(Azure));
			TestEqual(TEXT("second palette"), Subsystem->GetColor(TEXT("accent")), Azure);
			TestEqual(TEXT("one more broadcast"), Listener->BroadcastCount, 2);
		});

		It("keeps the sound profiles through a garbage collection", [this]()
		{
			FSKKBBgmProfileTestGuard BgmGuard;
			FSKKBSfxProfileTestGuard SfxGuard;
			USKKBUISoundProfile* UISound = NewObject<USKKBUISoundProfile>(GetTransientPackage());
			TGuardValue<TSoftObjectPtr<USKKBUISoundProfile>> UISoundGuard(GetMutableDefault<UThemePaletteSettings>()->UISoundProfile, UISound);
			const TWeakObjectPtr<USKKBBgmProfile> Bgm = BgmGuard.Profile;
			const TWeakObjectPtr<USKKBSfxProfile> Sfx = SfxGuard.Profile;
			const TWeakObjectPtr<USKKBUISoundProfile> UISoundWeak = UISound;

			UThemePaletteSubsystem* Subsystem = NewObject<UThemePaletteSubsystem>(NewObject<UGameInstance>(GEngine));
			FSubsystemCollection<UGameInstanceSubsystem> UnusedCollection;
			Subsystem->Initialize(UnusedCollection);
			Subsystem->AddToRoot();
			ON_SCOPE_EXIT
			{
				Subsystem->RemoveFromRoot();
				Subsystem->Deinitialize();
			};
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);

			TestTrue(TEXT("BGM profile"), Bgm.IsValid());
			TestTrue(TEXT("SFX profile"), Sfx.IsValid());
			TestTrue(TEXT("UI sound profile"), UISoundWeak.IsValid());
		});

		It("has no colours without a DefaultPalette, and warns once per unknown token", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(nullptr);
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
			Parameter.ParameterName = TEXT("accent");
			Parameter.DefaultValue = FLinearColor::Black;

			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			TGuardValue<TSoftObjectPtr<UMaterialParameterCollection>> CollectionGuard(GetMutableDefault<UThemePaletteSettings>()->TargetCollection, TSoftObjectPtr<UMaterialParameterCollection>(Collection));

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
				OwnWorld->GetParameterCollectionInstance(Collection)->GetVectorParameterValue(TEXT("accent"), OwnValue));
			TestEqual(TEXT("own world gets the palette colour"), OwnValue, Orange);
			FLinearColor OtherValue;
			OtherWorld->GetParameterCollectionInstance(Collection)->GetVectorParameterValue(TEXT("accent"), OtherValue);
			TestEqual(TEXT("another game instance's world keeps the default"), OtherValue, FLinearColor::Black);
		});
	});

	Describe("library", [this]()
	{
		It("resolves the DefaultPalette without a game instance", [this]()
		{
			FSKKBStyleProfileTestGuard ProfileGuard(MakePalette());
			TestEqual(TEXT("linear colour"), UThemePaletteLibrary::GetThemeColor(nullptr, TEXT("accent")), Orange);
			TestEqual(TEXT("slate colour"),
				UThemePaletteLibrary::GetThemeSlateColor(nullptr, TEXT("accent")).GetSpecifiedColor(), Orange);
		});
	});
}

#endif

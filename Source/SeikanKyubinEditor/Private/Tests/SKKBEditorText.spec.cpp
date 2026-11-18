#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/SKKBExpresswayTuning.h"
#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Score/ScoreComboParams.h"
#include "Score/SKKBScoreTuning.h"
#include "SKKBTuningLayout.h"
#include "Ship/SKKBShipTuning.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Whether the editor resolves field display names from localization resources at all. */
	bool SKKBShouldUseLocalizedPropertyNames()
	{
		bool bUseLocalizedPropertyNames = false;
		if (!GConfig->GetBool(TEXT("Internationalization"), TEXT("ShouldUseLocalizedPropertyNames"),
			bUseLocalizedPropertyNames, GEditorSettingsIni))
		{
			GConfig->GetBool(TEXT("Internationalization"), TEXT("ShouldUseLocalizedPropertyNames"),
				bUseLocalizedPropertyNames, GEngineIni);
		}
		return bUseLocalizedPropertyNames;
	}

	/**
	 * One text a tuning row shows. The FText keeps its localization namespace and key, so the completeness
	 * check can look the compiled Japanese resource up directly: the property-name target is only loaded into
	 * the live table when "Use Localized Property Names" is on, so a culture-based comparison would stop
	 * checking names with the switch off.
	 */
	struct FSKKBEditorText
	{
		/** A short label for the warning (the field path or the group title's accessor). */
		FString Label;

		FText DisplayName;

		/** The tooltip the row actually shows: the customization's override when there is one, else metadata. */
		FText ToolTip;

		/** True when the row has a tooltip source at all; a field without one has nothing to translate. */
		bool bHasToolTip = false;
	};

	FString SKKBTextKey(const FText& Text)
	{
		const TOptional<FString> Namespace = FTextInspector::GetNamespace(Text);
		const TOptional<FString> Key = FTextInspector::GetKey(Text);
		return FString::Printf(TEXT("%s,%s"),
			Namespace.IsSet() ? *Namespace.GetValue() : TEXT(""),
			Key.IsSet() ? *Key.GetValue() : TEXT(""));
	}

	/** The three compiled ja resources, keyed by the namespace of the text that uses them. */
	struct FSKKBJapaneseTargets
	{
		FTextLocalizationResource PropertyNameTarget;
		FTextLocalizationResource ToolTipTarget;
		FTextLocalizationResource EditorTextTarget;

		/** Per target: whether the compiled ja resource loaded; a missing one holds no translations. */
		bool bPropertyNameTargetLoaded = false;
		bool bToolTipTargetLoaded = false;
		bool bEditorTextTargetLoaded = false;

		/** Loads each target on its own, so one missing resource does not stop the other two being checked. */
		void Load(const FString& ContentDir)
		{
			const FString LocRoot = ContentDir / TEXT("Localization");
			bPropertyNameTargetLoaded = PropertyNameTarget.LoadFromFile(
				LocRoot / TEXT("SKKBEditorPropertyNames/ja/SKKBEditorPropertyNames.locres"), 0);
			bToolTipTargetLoaded = ToolTipTarget.LoadFromFile(
				LocRoot / TEXT("SKKBEditorToolTips/ja/SKKBEditorToolTips.locres"), 0);
			bEditorTextTargetLoaded = EditorTextTarget.LoadFromFile(
				LocRoot / TEXT("SKKBEditorText/ja/SKKBEditorText.locres"), 0);
		}

		/** Whether the target that holds Text's namespace loaded. */
		bool IsTargetLoaded(const FString& Namespace) const
		{
			if (Namespace == TEXT("UObjectDisplayNames"))
			{
				return bPropertyNameTargetLoaded;
			}
			if (Namespace == TEXT("UObjectToolTips") || Namespace == TEXT("UObjectShortTooltips"))
			{
				return bToolTipTargetLoaded;
			}
			if (Namespace == TEXT("SKKBTuningLayout"))
			{
				return bEditorTextTargetLoaded;
			}
			return false;
		}

		/**
		 * The Japanese the panel shows for Text, or false when the target has no usable entry: the resource
		 * did not load, the key is absent or empty, the text is still the English source, or the entry was
		 * compiled from a different source string (the runtime falls back then).
		 */
		bool FindTranslation(const FText& Text, FString& OutJapanese) const
		{
			const TOptional<FString> Namespace = FTextInspector::GetNamespace(Text);
			const TOptional<FString> Key = FTextInspector::GetKey(Text);
			if (!Namespace.IsSet() || !Key.IsSet())
			{
				return false;
			}

			const FTextLocalizationResource* Target = nullptr;
			if (Namespace.GetValue() == TEXT("UObjectDisplayNames"))
			{
				Target = &PropertyNameTarget;
			}
			else if (Namespace.GetValue() == TEXT("UObjectToolTips")
				|| Namespace.GetValue() == TEXT("UObjectShortTooltips"))
			{
				Target = &ToolTipTarget;
			}
			else if (Namespace.GetValue() == TEXT("SKKBTuningLayout"))
			{
				Target = &EditorTextTarget;
			}
			if (Target == nullptr || !IsTargetLoaded(Namespace.GetValue()))
			{
				return false;
			}

			const FTextLocalizationResource::FEntry* Entry = Target->Entries.Find(
				FTextId(FTextKey(Namespace.GetValue()), FTextKey(Key.GetValue())));
			if (Entry == nullptr || !Entry->LocalizedString.IsValid())
			{
				return false;
			}

			const FString& Japanese = *Entry->LocalizedString;
			const FString Source = Text.BuildSourceString();
			if (Japanese.IsEmpty() || Japanese == Source
				|| Entry->SourceStringHash != FTextLocalizationResource::HashString(Source))
			{
				return false;
			}

			OutJapanese = Japanese;
			return true;
		}
	};

	void AddSKKBFieldTexts(TArray<FSKKBEditorText>& Out, const UStruct* Struct)
	{
		for (TFieldIterator<FProperty> PropertyIt(Struct, EFieldIterationFlags::None); PropertyIt; ++PropertyIt)
		{
			FSKKBEditorText& Text = Out.AddDefaulted_GetRef();
			Text.Label = PropertyIt->GetFullGroupName(false);
			Text.DisplayName = PropertyIt->GetDisplayNameText();

			// The panel shows the customization's LOCTEXT override for these rows, not the metadata tooltip.
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(*PropertyIt);
			Text.ToolTip = Override.IsEmpty() ? PropertyIt->GetToolTipText() : Override;
			Text.bHasToolTip = !Text.ToolTip.IsEmpty();
		}
	}

	void AddSKKBTitleText(TArray<FSKKBEditorText>& Out, const FString& Label, const FText& Title)
	{
		FSKKBEditorText& Text = Out.AddDefaulted_GetRef();
		Text.Label = Label;
		Text.DisplayName = Title;
	}

	/**
	 * Every field of the six gathered tuning headers, plus the score asset's struct field: the fields the
	 * details panels show. USKKBShipTuning's inherited Control and Body structs are covered through the
	 * plugin structs themselves, so only the class's own fields are read here.
	 */
	void GatherSKKBFieldTexts(TArray<FSKKBEditorText>& Out)
	{
		AddSKKBFieldTexts(Out, USKKBShipTuning::StaticClass());
		AddSKKBFieldTexts(Out, FFlightControlParams::StaticStruct());
		AddSKKBFieldTexts(Out, FFlightBodyParams::StaticStruct());
		AddSKKBFieldTexts(Out, USKKBScoreTuning::StaticClass());
		AddSKKBFieldTexts(Out, FSKKBScoreParams::StaticStruct());
		AddSKKBFieldTexts(Out, FSKKBScoreEventParams::StaticStruct());
		AddSKKBFieldTexts(Out, USKKBExpresswayTuning::StaticClass());
	}

	/** Every group and subgroup title the three layouts can show, without duplicates (Other is one key). */
	void GatherSKKBTitleTexts(TArray<FSKKBEditorText>& Out)
	{
		TSet<FString> SeenKeys;
		auto AddTitle = [&Out, &SeenKeys](const FString& Label, const FText& Title)
		{
			const FString Key = SKKBTextKey(Title);
			if (!SeenKeys.Contains(Key))
			{
				SeenKeys.Add(Key);
				AddSKKBTitleText(Out, Label, Title);
			}
		};

		for (const FName& Group : SKKBTuningLayout::GetShipCategories())
		{
			AddTitle(Group.ToString(), SKKBTuningLayout::GetShipCategoryTitle(Group));
			for (const FName& Subgroup : SKKBTuningLayout::GetShipSubgroups(Group))
			{
				AddTitle(FString::Printf(TEXT("%s/%s"), *Group.ToString(), *Subgroup.ToString()),
					SKKBTuningLayout::GetShipSubgroupTitle(Group, Subgroup));
			}
			// The layout can put an unclassified field in every category's Other group.
			AddTitle(FString::Printf(TEXT("%s/Other"), *Group.ToString()),
				SKKBTuningLayout::GetShipSubgroupTitle(Group, SKKBTuningLayout::OtherSubgroup));
		}
		for (const FName& Group : SKKBTuningLayout::GetScoreGroups())
		{
			AddTitle(Group.ToString(), SKKBTuningLayout::GetScoreCategoryTitle(Group));
		}
		for (const FName& Group : SKKBTuningLayout::GetExpresswayCategories())
		{
			AddTitle(FString::Printf(TEXT("Expressway/%s"), *Group.ToString()),
				SKKBTuningLayout::GetExpresswayCategoryTitle(Group));
		}
	}
}

BEGIN_DEFINE_SPEC(FSKKBEditorTextSpec, "SKKB.Editor.Text",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The whole culture state (language, locale and asset-group overrides) the suite found. */
	FInternationalization::FCultureStateSnapshot OriginalCultureState;

END_DEFINE_SPEC(FSKKBEditorTextSpec)

void FSKKBEditorTextSpec::Define()
{
	BeforeEach([this]()
	{
		FInternationalization::Get().BackupCultureState(OriginalCultureState);
	});

	AfterEach([this]()
	{
		FInternationalization::Get().RestoreCultureState(OriginalCultureState);
	});

	It("shows Japanese for Control.TopSpeed and the Flight and Camera title", [this]()
	{
		const FProperty* TopSpeed = FFlightControlParams::StaticStruct()->FindPropertyByName(TEXT("TopSpeed"));
		if (!TestNotNull(TEXT("FFlightControlParams::TopSpeed exists"), TopSpeed))
		{
			return;
		}

		const bool bUseLocalizedPropertyNames = SKKBShouldUseLocalizedPropertyNames();

		FInternationalization::Get().SetCurrentCulture(TEXT("en"));
		const FString EnglishDisplayName = TopSpeed->GetDisplayNameText().ToString();
		const FString EnglishToolTip = TopSpeed->GetToolTipText().ToString();
		const FString EnglishTitle =
			SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::FlightAndCameraCategory).ToString();

		const bool bCultureSet = FInternationalization::Get().SetCurrentCulture(TEXT("ja"));
		TestTrue(TEXT("Switch the editor language to ja"), bCultureSet);
		const FString JapaneseDisplayName = TopSpeed->GetDisplayNameText().ToString();
		const FString JapaneseToolTip = TopSpeed->GetToolTipText().ToString();
		const FString JapaneseTitle =
			SKKBTuningLayout::GetShipCategoryTitle(SKKBTuningLayout::FlightAndCameraCategory).ToString();

		AddInfo(FString::Printf(
			TEXT("ja: DisplayName='%s' (en '%s') ToolTip='%s' (en '%s') FlightAndCamera='%s' (en '%s') ShouldUseLocalizedPropertyNames=%s"),
			*JapaneseDisplayName, *EnglishDisplayName, *JapaneseToolTip, *EnglishToolTip,
			*JapaneseTitle, *EnglishTitle, bUseLocalizedPropertyNames ? TEXT("true") : TEXT("false")));

		if (bUseLocalizedPropertyNames)
		{
			TestNotEqual(TEXT("The TopSpeed display name is Japanese"), JapaneseDisplayName, EnglishDisplayName);
		}
		else
		{
			// The documented behaviour of the switch: names are English while the other two stay Japanese.
			TestEqual(TEXT("The TopSpeed display name stays English because localized property names are off"),
				JapaneseDisplayName, EnglishDisplayName);
		}
		TestNotEqual(TEXT("The TopSpeed tooltip is Japanese"), JapaneseToolTip, EnglishToolTip);
		TestNotEqual(TEXT("The Flight and Camera group title is Japanese"), JapaneseTitle, EnglishTitle);
	});

	It("warns about every tuning field without Japanese", [this]()
	{
		// Check the compiled ja targets, not the live table: the property-name target is loaded only when
		// "Use Localized Property Names" is on, and a missing translation must warn either way.
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());

		// A resource that did not load is a warning too (this test never fails): the texts it holds are then
		// counted as untranslated below, so a broken setup is still visible per field and per group title.
		int32 MissingResourceCount = 0;
		auto WarnMissingResource = [this, &MissingResourceCount](bool bLoaded, const TCHAR* ResourcePath)
		{
			if (!bLoaded)
			{
				++MissingResourceCount;
				AddWarning(FString::Printf(
					TEXT("The Japanese resource %s could not be loaded; the texts it holds are counted as untranslated."),
					ResourcePath));
			}
		};
		WarnMissingResource(Targets.bPropertyNameTargetLoaded,
			TEXT("Content/Localization/SKKBEditorPropertyNames/ja/SKKBEditorPropertyNames.locres"));
		WarnMissingResource(Targets.bToolTipTargetLoaded,
			TEXT("Content/Localization/SKKBEditorToolTips/ja/SKKBEditorToolTips.locres"));
		WarnMissingResource(Targets.bEditorTextTargetLoaded,
			TEXT("Content/Localization/SKKBEditorText/ja/SKKBEditorText.locres"));

		TArray<FSKKBEditorText> Fields;
		TArray<FSKKBEditorText> Titles;
		GatherSKKBFieldTexts(Fields);
		GatherSKKBTitleTexts(Titles);

		int32 MissingCount = 0;
		FString Translation;

		for (const FSKKBEditorText& Field : Fields)
		{
			TArray<FString> MissingParts;
			if (!Targets.FindTranslation(Field.DisplayName, Translation))
			{
				MissingParts.Add(TEXT("display name"));
			}
			if (Field.bHasToolTip && !Targets.FindTranslation(Field.ToolTip, Translation))
			{
				MissingParts.Add(TEXT("tooltip"));
			}

			if (MissingParts.Num() > 0)
			{
				++MissingCount;
				AddWarning(FString::Printf(TEXT("No Japanese for the tuning field %s: %s."),
					*Field.Label, *FString::Join(MissingParts, TEXT(", "))));
			}
		}

		for (const FSKKBEditorText& Title : Titles)
		{
			if (!Targets.FindTranslation(Title.DisplayName, Translation))
			{
				++MissingCount;
				AddWarning(FString::Printf(TEXT("No Japanese for the tuning group title %s."), *Title.Label));
			}
		}

		AddInfo(FString::Printf(
			TEXT("%d tuning texts have no Japanese translation (%d fields, %d group titles checked; %d resource(s) failed to load; ShouldUseLocalizedPropertyNames=%s)."),
			MissingCount, Fields.Num(), Titles.Num(), MissingResourceCount,
			SKKBShouldUseLocalizedPropertyNames() ? TEXT("true") : TEXT("false")));

		// A warning, never an error: a field added before its translation lands still passes the suite.
		TestTrue(TEXT("the tuning fields are found"), Fields.Num() > 0);
		TestTrue(TEXT("the group titles are found"), Titles.Num() > 0);
	});

	It("fails when an expressway tuning text has no Japanese", [this]()
	{
		// The expressway asset ships to planners with its Japanese complete; unlike the whole-suite warning above,
		// a missing field name, tooltip or category title is an error here.
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());
		TestTrue(TEXT("the Japanese property-name resource loads"), Targets.bPropertyNameTargetLoaded);
		TestTrue(TEXT("the Japanese tooltip resource loads"), Targets.bToolTipTargetLoaded);
		TestTrue(TEXT("the Japanese editor-text resource loads"), Targets.bEditorTextTargetLoaded);

		TArray<FSKKBEditorText> Fields;
		AddSKKBFieldTexts(Fields, USKKBExpresswayTuning::StaticClass());
		TestEqual(TEXT("the expressway tuning's nineteen fields are gathered"), Fields.Num(), 19);

		FString Translation;
		for (const FSKKBEditorText& Field : Fields)
		{
			TestTrue(*FString::Printf(TEXT("%s has a Japanese display name"), *Field.Label),
				Targets.FindTranslation(Field.DisplayName, Translation));
			TestTrue(*FString::Printf(TEXT("%s has a tooltip to translate"), *Field.Label), Field.bHasToolTip);
			TestTrue(*FString::Printf(TEXT("%s has a Japanese tooltip"), *Field.Label),
				Targets.FindTranslation(Field.ToolTip, Translation));
		}

		for (const FName& Group : SKKBTuningLayout::GetExpresswayCategories())
		{
			TestTrue(*FString::Printf(TEXT("the expressway category %s has a Japanese title"), *Group.ToString()),
				Targets.FindTranslation(SKKBTuningLayout::GetExpresswayCategoryTitle(Group), Translation));
		}
	});

	It("restores the whole culture state after a Japanese switch", [this]()
	{
		FInternationalization& I18N = FInternationalization::Get();

		// Work inside the state the spec found, and leave it in place for AfterEach.
		FInternationalization::FCultureStateSnapshot EntryState;
		I18N.BackupCultureState(EntryState);

		// A distinctive state: an English language on a Japanese locale, plus an asset-group override.
		TestTrue(TEXT("the test can set language en"), I18N.SetCurrentLanguage(TEXT("en")));
		TestTrue(TEXT("the test can set locale ja"), I18N.SetCurrentLocale(TEXT("ja")));
		TestTrue(TEXT("the test can set an asset-group culture"),
			I18N.SetCurrentAssetGroupCulture(FName(TEXT("SKKBEditorTextTest")), TEXT("ja")));

		const FString LanguageBefore = I18N.GetCurrentLanguage()->GetName();
		const FString LocaleBefore = I18N.GetCurrentLocale()->GetName();
		const FString AssetGroupBefore =
			I18N.GetCurrentAssetGroupCulture(FName(TEXT("SKKBEditorTextTest")))->GetName();

		// What the suite does around each It, with the switch to ja in between: SetCurrentCulture also
		// clears the asset-group overrides, and restoring only the language would leave the locale behind.
		FInternationalization::FCultureStateSnapshot SwitchState;
		I18N.BackupCultureState(SwitchState);
		I18N.SetCurrentCulture(TEXT("ja"));
		I18N.RestoreCultureState(SwitchState);

		TestEqual(TEXT("the language is restored"), I18N.GetCurrentLanguage()->GetName(), LanguageBefore);
		TestEqual(TEXT("the locale is restored"), I18N.GetCurrentLocale()->GetName(), LocaleBefore);
		TestEqual(TEXT("the asset-group culture is restored"),
			I18N.GetCurrentAssetGroupCulture(FName(TEXT("SKKBEditorTextTest")))->GetName(), AssetGroupBefore);

		I18N.RestoreCultureState(EntryState);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

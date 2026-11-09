#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FlightBodyParams.h"
#include "FlightControlParams.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/TextLocalizationResource.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Score/ScoreComboParams.h"
#include "Score/SeikanScoreTuning.h"
#include "SeikanTuningLayout.h"
#include "Ship/SeikanShipTuning.h"
#include "UObject/UnrealType.h"

namespace
{
	/** Whether the editor resolves field display names from localization resources at all. */
	bool SeikanShouldUseLocalizedPropertyNames()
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
	struct FSeikanEditorText
	{
		/** A short label for the warning (the field path or the group title's accessor). */
		FString Label;

		FText DisplayName;

		/** The tooltip the row actually shows: the customization's override when there is one, else metadata. */
		FText ToolTip;

		/** True when the row has a tooltip source at all; a field without one has nothing to translate. */
		bool bHasToolTip = false;
	};

	FString SeikanTextKey(const FText& Text)
	{
		const TOptional<FString> Namespace = FTextInspector::GetNamespace(Text);
		const TOptional<FString> Key = FTextInspector::GetKey(Text);
		return FString::Printf(TEXT("%s,%s"),
			Namespace.IsSet() ? *Namespace.GetValue() : TEXT(""),
			Key.IsSet() ? *Key.GetValue() : TEXT(""));
	}

	/** The three compiled ja resources, keyed by the namespace of the text that uses them. */
	struct FSeikanJapaneseTargets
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
				LocRoot / TEXT("SeikanEditorPropertyNames/ja/SeikanEditorPropertyNames.locres"), 0);
			bToolTipTargetLoaded = ToolTipTarget.LoadFromFile(
				LocRoot / TEXT("SeikanEditorToolTips/ja/SeikanEditorToolTips.locres"), 0);
			bEditorTextTargetLoaded = EditorTextTarget.LoadFromFile(
				LocRoot / TEXT("SeikanEditorText/ja/SeikanEditorText.locres"), 0);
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
			if (Namespace == TEXT("SeikanTuningLayout"))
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
			else if (Namespace.GetValue() == TEXT("SeikanTuningLayout"))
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

	void AddSeikanFieldTexts(TArray<FSeikanEditorText>& Out, const UStruct* Struct)
	{
		for (TFieldIterator<FProperty> PropertyIt(Struct, EFieldIterationFlags::None); PropertyIt; ++PropertyIt)
		{
			FSeikanEditorText& Text = Out.AddDefaulted_GetRef();
			Text.Label = PropertyIt->GetFullGroupName(false);
			Text.DisplayName = PropertyIt->GetDisplayNameText();

			// The panel shows the customization's LOCTEXT override for these rows, not the metadata tooltip.
			const FText Override = SeikanTuningLayout::GetShipFieldToolTipOverride(*PropertyIt);
			Text.ToolTip = Override.IsEmpty() ? PropertyIt->GetToolTipText() : Override;
			Text.bHasToolTip = !Text.ToolTip.IsEmpty();
		}
	}

	void AddSeikanTitleText(TArray<FSeikanEditorText>& Out, const FString& Label, const FText& Title)
	{
		FSeikanEditorText& Text = Out.AddDefaulted_GetRef();
		Text.Label = Label;
		Text.DisplayName = Title;
	}

	/**
	 * Every field of the five gathered tuning headers, plus the score asset's struct field: the fields the
	 * details panels show. USeikanShipTuning's inherited Control and Body structs are covered through the
	 * plugin structs themselves, so only the class's own fields are read here.
	 */
	void GatherSeikanFieldTexts(TArray<FSeikanEditorText>& Out)
	{
		AddSeikanFieldTexts(Out, USeikanShipTuning::StaticClass());
		AddSeikanFieldTexts(Out, FFlightControlParams::StaticStruct());
		AddSeikanFieldTexts(Out, FFlightBodyParams::StaticStruct());
		AddSeikanFieldTexts(Out, USeikanScoreTuning::StaticClass());
		AddSeikanFieldTexts(Out, FSeikanScoreParams::StaticStruct());
		AddSeikanFieldTexts(Out, FSeikanScoreEventParams::StaticStruct());
	}

	/** Every group and subgroup title the two layouts can show, without duplicates (Other is one key). */
	void GatherSeikanTitleTexts(TArray<FSeikanEditorText>& Out)
	{
		TSet<FString> SeenKeys;
		auto AddTitle = [&Out, &SeenKeys](const FString& Label, const FText& Title)
		{
			const FString Key = SeikanTextKey(Title);
			if (!SeenKeys.Contains(Key))
			{
				SeenKeys.Add(Key);
				AddSeikanTitleText(Out, Label, Title);
			}
		};

		for (const FName& Group : SeikanTuningLayout::GetShipCategories())
		{
			AddTitle(Group.ToString(), SeikanTuningLayout::GetShipCategoryTitle(Group));
			for (const FName& Subgroup : SeikanTuningLayout::GetShipSubgroups(Group))
			{
				AddTitle(FString::Printf(TEXT("%s/%s"), *Group.ToString(), *Subgroup.ToString()),
					SeikanTuningLayout::GetShipSubgroupTitle(Group, Subgroup));
			}
			// The layout can put an unclassified field in every category's Other group.
			AddTitle(FString::Printf(TEXT("%s/Other"), *Group.ToString()),
				SeikanTuningLayout::GetShipSubgroupTitle(Group, SeikanTuningLayout::OtherSubgroup));
		}
		for (const FName& Group : SeikanTuningLayout::GetScoreGroups())
		{
			AddTitle(Group.ToString(), SeikanTuningLayout::GetScoreCategoryTitle(Group));
		}
	}
}

BEGIN_DEFINE_SPEC(FSeikanEditorTextSpec, "SeikanKyubin.Editor.Text",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The whole culture state (language, locale and asset-group overrides) the suite found. */
	FInternationalization::FCultureStateSnapshot OriginalCultureState;

END_DEFINE_SPEC(FSeikanEditorTextSpec)

void FSeikanEditorTextSpec::Define()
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

		const bool bUseLocalizedPropertyNames = SeikanShouldUseLocalizedPropertyNames();

		FInternationalization::Get().SetCurrentCulture(TEXT("en"));
		const FString EnglishDisplayName = TopSpeed->GetDisplayNameText().ToString();
		const FString EnglishToolTip = TopSpeed->GetToolTipText().ToString();
		const FString EnglishTitle =
			SeikanTuningLayout::GetShipCategoryTitle(SeikanTuningLayout::FlightAndCameraCategory).ToString();

		const bool bCultureSet = FInternationalization::Get().SetCurrentCulture(TEXT("ja"));
		TestTrue(TEXT("Switch the editor language to ja"), bCultureSet);
		const FString JapaneseDisplayName = TopSpeed->GetDisplayNameText().ToString();
		const FString JapaneseToolTip = TopSpeed->GetToolTipText().ToString();
		const FString JapaneseTitle =
			SeikanTuningLayout::GetShipCategoryTitle(SeikanTuningLayout::FlightAndCameraCategory).ToString();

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
		FSeikanJapaneseTargets Targets;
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
			TEXT("Content/Localization/SeikanEditorPropertyNames/ja/SeikanEditorPropertyNames.locres"));
		WarnMissingResource(Targets.bToolTipTargetLoaded,
			TEXT("Content/Localization/SeikanEditorToolTips/ja/SeikanEditorToolTips.locres"));
		WarnMissingResource(Targets.bEditorTextTargetLoaded,
			TEXT("Content/Localization/SeikanEditorText/ja/SeikanEditorText.locres"));

		TArray<FSeikanEditorText> Fields;
		TArray<FSeikanEditorText> Titles;
		GatherSeikanFieldTexts(Fields);
		GatherSeikanTitleTexts(Titles);

		int32 MissingCount = 0;
		FString Translation;

		for (const FSeikanEditorText& Field : Fields)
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

		for (const FSeikanEditorText& Title : Titles)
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
			SeikanShouldUseLocalizedPropertyNames() ? TEXT("true") : TEXT("false")));

		// A warning, never an error: a field added before its translation lands still passes the suite.
		TestTrue(TEXT("the tuning fields are found"), Fields.Num() > 0);
		TestTrue(TEXT("the group titles are found"), Titles.Num() > 0);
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
			I18N.SetCurrentAssetGroupCulture(FName(TEXT("SeikanEditorTextTest")), TEXT("ja")));

		const FString LanguageBefore = I18N.GetCurrentLanguage()->GetName();
		const FString LocaleBefore = I18N.GetCurrentLocale()->GetName();
		const FString AssetGroupBefore =
			I18N.GetCurrentAssetGroupCulture(FName(TEXT("SeikanEditorTextTest")))->GetName();

		// What the suite does around each It, with the switch to ja in between: SetCurrentCulture also
		// clears the asset-group overrides, and restoring only the language would leave the locale behind.
		FInternationalization::FCultureStateSnapshot SwitchState;
		I18N.BackupCultureState(SwitchState);
		I18N.SetCurrentCulture(TEXT("ja"));
		I18N.RestoreCultureState(SwitchState);

		TestEqual(TEXT("the language is restored"), I18N.GetCurrentLanguage()->GetName(), LanguageBefore);
		TestEqual(TEXT("the locale is restored"), I18N.GetCurrentLocale()->GetName(), LocaleBefore);
		TestEqual(TEXT("the asset-group culture is restored"),
			I18N.GetCurrentAssetGroupCulture(FName(TEXT("SeikanEditorTextTest")))->GetName(), AssetGroupBefore);

		I18N.RestoreCultureState(EntryState);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

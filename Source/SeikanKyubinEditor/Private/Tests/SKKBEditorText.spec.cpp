#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Expressway/SKKBExpressway.h"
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

	/** A field's English texts, read in one pass before the switch to ja. */
	struct FSKKBEnglishRow
	{
		const TCHAR* FieldName = nullptr;
		const FProperty* Property = nullptr;
		FString EnglishName;
		FString EnglishToolTip;
	};

	void AddSKKBFieldText(TArray<FSKKBEditorText>& Out, const FProperty& Property)
	{
		FSKKBEditorText& Text = Out.AddDefaulted_GetRef();
		Text.Label = Property.GetFullGroupName(false);
		Text.DisplayName = Property.GetDisplayNameText();

		// The panel shows the customization's LOCTEXT override for these rows, not the metadata tooltip.
		const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(&Property);
		Text.ToolTip = Override.IsEmpty() ? Property.GetToolTipText() : Override;
		Text.bHasToolTip = !Text.ToolTip.IsEmpty();
	}

	void AddSKKBFieldTexts(TArray<FSKKBEditorText>& Out, const UStruct* Struct)
	{
		for (TFieldIterator<FProperty> PropertyIt(Struct, EFieldIterationFlags::None); PropertyIt; ++PropertyIt)
		{
			AddSKKBFieldText(Out, **PropertyIt);
		}
	}

	/**
	 * The ASKKBExpressway fields planners edit: the five shape numbers (the actor's, not the tuning asset's, R20),
	 * the two gates, the tuning slot, the two gravity-range switches, the warp gate's numbers, the tunnel's numbers
	 * and the camera layer's numbers. Every name must exist: a renamed field is a failure here, not a silent gap.
	 * Asset slots and components are gathered by AddSKKBExpresswayAssetTexts; the class is checked in the spec.
	 */
	void AddSKKBExpresswayFieldTexts(FAutomationTestBase& Test, TArray<FSKKBEditorText>& Out)
	{
		static const TCHAR* const ActorFieldNames[] =
		{
			TEXT("GateRadiusM"),
			TEXT("GateFieldRadiusM"),
			TEXT("FunnelLengthM"),
			TEXT("TubeRadiusM"),
			TEXT("TubeFieldRadiusM"),
			TEXT("GateA"),
			TEXT("GateB"),
			TEXT("Tuning"),
			TEXT("bShowGravityRange"),
			TEXT("bShowGravityRangeInEditor"),
			TEXT("WarpGateMeshOpeningRadiusCm"),
			TEXT("WarpGateRingSizeScale"),
			TEXT("WarpGateColorsA"),
			TEXT("WarpGateColorsB"),
			TEXT("TunnelColorA"),
			TEXT("TunnelColorB"),
			TEXT("TunnelOpacity"),
			TEXT("TunnelGlow"),
			TEXT("TunnelStreakDensity"),
			TEXT("TunnelSparkleDensity"),
			TEXT("TunnelFunnelFlare"),
			TEXT("TunnelGateFadeM"),
			TEXT("TunnelWallFadeM"),
			TEXT("TunnelStreaksPerSecond"),
			TEXT("TunnelVignette"),
			TEXT("TunnelFringe"),
		};
		for (const TCHAR* FieldName : ActorFieldNames)
		{
			const FProperty* Property = FindFProperty<FProperty>(ASKKBExpressway::StaticClass(), FName(FieldName));
			if (Test.TestNotNull(*FString::Printf(TEXT("the expressway actor field %s exists"), FieldName), Property))
			{
				AddSKKBFieldText(Out, *Property);
			}
		}
	}

	/** Gather the asset slots and components; retain the five tooltips required even if metadata is removed. */
	void AddSKKBExpresswayAssetTexts(FAutomationTestBase& Test, TArray<FSKKBEditorText>& Out)
	{
		const TCHAR* const ExtraFields[] = {
			TEXT("FieldMaterial"), TEXT("GateFieldSphereA"), TEXT("GateFieldSphereB"), TEXT("ShapeHandles"),
			TEXT("TubeFieldCylinder"), TEXT("TubeFieldEndSphereA"), TEXT("TubeFieldEndSphereB"), TEXT("TubeMeshAsset"),
			TEXT("TunnelFunnelA"), TEXT("TunnelFunnelB"), TEXT("TunnelWall"), TEXT("TunnelWallMaterial"),
			TEXT("WarpGateA"), TEXT("WarpGateB"), TEXT("WarpGateRingMesh")
		};
		const TSet<FString> ExtraWithToolTips = { TEXT("FieldMaterial"), TEXT("ShapeHandles"), TEXT("TubeMeshAsset"),
			TEXT("TunnelWallMaterial"), TEXT("WarpGateRingMesh") };
		for (const TCHAR* FieldName : ExtraFields)
		{
			const FProperty* Property = FindFProperty<FProperty>(ASKKBExpressway::StaticClass(), FName(FieldName));
			if (Test.TestNotNull(*FString::Printf(TEXT("the expressway actor field %s exists"), FieldName), Property))
			{
				AddSKKBFieldText(Out, *Property);
				FSKKBEditorText& Text = Out.Last();
				const bool bExpectedToolTip = ExtraWithToolTips.Contains(FieldName);
				if (bExpectedToolTip)
				{
					Test.TestTrue(*FString::Printf(TEXT("%s has a tooltip"), FieldName), Text.bHasToolTip);
				}
				Text.bHasToolTip = Text.bHasToolTip || bExpectedToolTip;
			}
		}
	}

	/**
	 * The ASKKBExpressway functions planners call from Blueprint: a UFUNCTION is not an FProperty, so it is found by
	 * name and read through its own display name and tooltip. Every name must exist. It has no CallInEditor, so the
	 * details panel draws no button for it; its name and tooltip still matter in the Blueprint function menus.
	 */
	void AddSKKBExpresswayFunctionTexts(FAutomationTestBase& Test, TArray<FSKKBEditorText>& Out)
	{
		static const TCHAR* const ActorFunctionNames[] =
		{
			TEXT("SetShowGravityRange"),
		};
		for (const TCHAR* FunctionName : ActorFunctionNames)
		{
			const UFunction* Function = ASKKBExpressway::StaticClass()->FindFunctionByName(FName(FunctionName));
			if (Test.TestNotNull(*FString::Printf(TEXT("the expressway actor function %s exists"), FunctionName), Function))
			{
				FSKKBEditorText& Text = Out.AddDefaulted_GetRef();
				Text.Label = FString::Printf(TEXT("%s (function)"), FunctionName);
				Text.DisplayName = Function->GetDisplayNameText();
				Text.ToolTip = Function->GetToolTipText();
				Text.bHasToolTip = !Text.ToolTip.IsEmpty();
			}
		}
	}

	/** A class's own display name and tooltip: the text a planner sees at the asset picker or on hover. */
	void AddSKKBClassText(TArray<FSKKBEditorText>& Out, const UClass* Class, const TCHAR* Label)
	{
		FSKKBEditorText& Text = Out.AddDefaulted_GetRef();
		Text.Label = Label;
		Text.DisplayName = Class->GetDisplayNameText();
		Text.ToolTip = Class->GetToolTipText();
		Text.bHasToolTip = !Text.ToolTip.IsEmpty();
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

	It("shows Japanese for the scout model's motion and glow rows and titles", [this]()
	{
		// A hard check for the twelve fields and the five texts the scout model adds (#51): a missing
		// Japanese entry fails here, where the completeness test below only warns.
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());

		const bool bUseLocalizedPropertyNames = SKKBShouldUseLocalizedPropertyNames();
		FInternationalization& I18N = FInternationalization::Get();

		const auto ShownToolTip = [](const FProperty& Property)
		{
			// The panel shows the customization's LOCTEXT override for a row that has one, not the metadata tooltip.
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(&Property);
			return Override.IsEmpty() ? Property.GetToolTipText() : Override;
		};

		const auto CheckToolTip = [this, &Targets, &ShownToolTip](
			const FString& Label, const FProperty& Property, const FString& English)
		{
			const FText Shown = ShownToolTip(Property);
			const FString Japanese = Shown.ToString();

			FString Translation;
			TestTrue(*FString::Printf(TEXT("%s tooltip has a compiled Japanese translation"), *Label),
				Targets.FindTranslation(Shown, Translation));
			TestNotEqual(*FString::Printf(TEXT("%s tooltip is Japanese"), *Label), Japanese, English);
			if (!Translation.IsEmpty())
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s tooltip shows the .po translation"), *Label),
					Japanese, Translation);
			}
		};

		const TCHAR* const ScoutFields[] = {
			TEXT("WingSwingMaxDeg"), TEXT("WingSwingGainDegPerMs2"),
			TEXT("WingSwingFrequencyHz"), TEXT("WingSwingDampingRatio"),
			TEXT("DishYawSpeedDegS"),
			TEXT("GlowThrusterIntensity"), TEXT("GlowNoseLensIntensity"),
			TEXT("GlowCanopyIntensity"), TEXT("GlowFeedBallIntensity")
		};
		TArray<FSKKBEnglishRow> Rows;
		for (const TCHAR* FieldName : ScoutFields)
		{
			const FProperty* Property = USKKBShipTuning::StaticClass()->FindPropertyByName(FName(FieldName));
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property))
			{
				Rows.Add({FieldName, Property});
			}
		}
		const FProperty* ModelRadius = USKKBShipTuning::StaticClass()->FindPropertyByName(TEXT("ModelRadiusM"));
		TestNotNull(TEXT("ModelRadiusM exists"), ModelRadius);

		// Each SetCurrentCulture costs about 0.3 s (measured), so read all English first, then switch to ja once.
		I18N.SetCurrentCulture(TEXT("en"));
		for (FSKKBEnglishRow& Row : Rows)
		{
			Row.EnglishName = Row.Property->GetDisplayNameText().ToString();
			Row.EnglishToolTip = ShownToolTip(*Row.Property).ToString();
		}
		const FString EnglishModelRadiusToolTip = ModelRadius ? ShownToolTip(*ModelRadius).ToString() : FString();
		const FString EnglishModelMotion =
			SKKBTuningLayout::GetShipCategoryTitle(FName(TEXT("ModelMotion"))).ToString();
		const FString EnglishWings =
			SKKBTuningLayout::GetShipSubgroupTitle(FName(TEXT("ModelMotion")), FName(TEXT("WingSwing"))).ToString();
		const FString EnglishRadar =
			SKKBTuningLayout::GetShipSubgroupTitle(FName(TEXT("ModelMotion")), FName(TEXT("Radar"))).ToString();
		const FString EnglishGlow =
			SKKBTuningLayout::GetShipSubgroupTitle(SKKBTuningLayout::EffectsCategory, FName(TEXT("Glow"))).ToString();

		I18N.SetCurrentCulture(TEXT("ja"));
		for (const FSKKBEnglishRow& Row : Rows)
		{
			const TCHAR* FieldName = Row.FieldName;
			const FString& EnglishName = Row.EnglishName;
			const FText JapaneseNameText = Row.Property->GetDisplayNameText();
			const FString JapaneseName = JapaneseNameText.ToString();

			FString Translation;
			TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese name"), FieldName),
				Targets.FindTranslation(JapaneseNameText, Translation));
			if (bUseLocalizedPropertyNames)
			{
				TestNotEqual(*FString::Printf(TEXT("%s shows its Japanese name"), FieldName),
					JapaneseName, EnglishName);
				if (!Translation.IsEmpty())
				{
					TestEqualSensitive(*FString::Printf(TEXT("%s shows the .po name"), FieldName),
						JapaneseName, Translation);
				}
			}
			else
			{
				// Documented behaviour of the switch: the name stays English; the compiled entry is checked above.
				TestEqual(*FString::Printf(
					TEXT("%s stays English while localized property names are off"), FieldName),
					JapaneseName, EnglishName);
			}

			CheckToolTip(FString(FieldName), *Row.Property, Row.EnglishToolTip);
		}

		if (ModelRadius)
		{
			CheckToolTip(TEXT("ModelRadiusM"), *ModelRadius, EnglishModelRadiusToolTip);
		}

		// The new group and subgroup titles.
		const FText JapaneseModelMotionText =
			SKKBTuningLayout::GetShipCategoryTitle(FName(TEXT("ModelMotion")));
		const FText JapaneseWingsText =
			SKKBTuningLayout::GetShipSubgroupTitle(FName(TEXT("ModelMotion")), FName(TEXT("WingSwing")));
		const FText JapaneseRadarText =
			SKKBTuningLayout::GetShipSubgroupTitle(FName(TEXT("ModelMotion")), FName(TEXT("Radar")));
		const FText JapaneseGlowText =
			SKKBTuningLayout::GetShipSubgroupTitle(SKKBTuningLayout::EffectsCategory, FName(TEXT("Glow")));

		const auto CheckTitle = [this, &Targets](const TCHAR* Label, const FText& JapaneseText, const FString& English)
		{
			const FString Japanese = JapaneseText.ToString();
			FString Translation;
			TestTrue(*FString::Printf(TEXT("the %s title has a compiled Japanese translation"), Label),
				Targets.FindTranslation(JapaneseText, Translation));
			TestNotEqual(*FString::Printf(TEXT("the %s title is Japanese"), Label), Japanese, English);
			if (!Translation.IsEmpty())
			{
				TestEqualSensitive(*FString::Printf(TEXT("the %s title shows the .po translation"), Label),
					Japanese, Translation);
			}
		};
		// The display title names the parts, not the whole model (#51): the group holds the wings and the radar.
		TestEqualSensitive(TEXT("the ModelMotion group is titled Part Motion"),
			EnglishModelMotion, FString(TEXT("Part Motion")));
		// The Japanese title chosen for the group, pinned exactly: any other Japanese title would still pass CheckTitle
		// below (it compares against the compiled .po entry, not against the chosen text). The one Japanese literal
		// in the C++ sources is this pin; the shipped text itself lives in the .po files.
		TestEqualSensitive(TEXT("the ModelMotion group's Japanese title is the chosen text"),
			JapaneseModelMotionText.ToString(), FString(TEXT("パーツの動き")));
		CheckTitle(TEXT("Part Motion"), JapaneseModelMotionText, EnglishModelMotion);
		CheckTitle(TEXT("Wings"), JapaneseWingsText, EnglishWings);
		CheckTitle(TEXT("Radar"), JapaneseRadarText, EnglishRadar);
		CheckTitle(TEXT("Glow"), JapaneseGlowText, EnglishGlow);
	});

	It("shows Japanese for the planet collision rows and group", [this]()
	{
		// A hard check for the five planet contact fields and their group (#70): the compiled ja .locres must hold exactly
		// the chosen text, so an empty, stale or English entry fails here, where the completeness test below only warns.
		// Like the Part Motion pin above, the Japanese literals here are the chosen text; the shipped copy is the .po files.
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());
		TestTrue(TEXT("the Japanese property-name resource loads"), Targets.bPropertyNameTargetLoaded);
		TestTrue(TEXT("the Japanese tooltip resource loads"), Targets.bToolTipTargetLoaded);
		TestTrue(TEXT("the Japanese editor-text resource loads"), Targets.bEditorTextTargetLoaded);

		struct FPlanetField
		{
			const TCHAR* FieldName;
			const TCHAR* JapaneseName;
			const TCHAR* JapaneseToolTip;
			const TCHAR* EnglishToolTip;
		};
		// The tooltips state the rule and name stars too: the five numbers apply to planets and stars alike.
		static const FPlanetField PlanetFields[] =
		{
			{ TEXT("PlanetBounce"), TEXT("惑星バウンス係数"),
				TEXT("惑星や恒星にぶつかったとき、表面に垂直な接近速度のうち外向きに跳ね返す割合（0～1）。"),
				TEXT("The fraction of the approach speed along the surface normal sent back outward, for planets and stars.") },
			{ TEXT("PlanetSlideKeep"), TEXT("惑星衝突時の表面速度保持率"),
				TEXT("惑星や恒星から跳ね返るとき、表面に沿った速度を残す割合（0～1）。"),
				TEXT("The fraction of surface-parallel speed kept when the ship bounces off a planet or a star.") },
			{ TEXT("PlanetMinBounceSpeedMs"), TEXT("惑星バウンス最低速度 (m/s)"),
				TEXT("惑星や恒星にこれより遅く近づいたときは跳ね返らず、表面に沿って滑る。"),
				TEXT("Below this approach speed, m/s, the ship slides along a planet or a star instead of bouncing.") },
			{ TEXT("PlanetMaxBounceSpeedMs"), TEXT("惑星バウンス最大速度 (m/s)"),
				TEXT("惑星や恒星から跳ね返る速度の上限。"),
				TEXT("The maximum bounce speed off a planet or a star, m/s.") },
			{ TEXT("PlanetBounceCooldownSeconds"), TEXT("惑星バウンス間隔 (秒)"),
				TEXT("一度跳ね返った後、この時間内に同じ惑星や恒星にまた触れても跳ね返らず滑る。"),
				TEXT("After a bounce, contacts with the same planet or star slide without bouncing for this many seconds.") },
		};

		FInternationalization& I18N = FInternationalization::Get();
		I18N.SetCurrentCulture(TEXT("ja"));
		const bool bUseLocalizedPropertyNames = SKKBShouldUseLocalizedPropertyNames();
		for (const FPlanetField& Field : PlanetFields)
		{
			const FProperty* Property = USKKBShipTuning::StaticClass()->FindPropertyByName(FName(Field.FieldName));
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), Field.FieldName), Property))
			{
				continue;
			}

			const FText Name = Property->GetDisplayNameText();
			FString Translation;
			if (TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese name"), Field.FieldName),
				Targets.FindTranslation(Name, Translation)))
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s: the compiled Japanese name"), Field.FieldName),
					Translation, FString(Field.JapaneseName));
			}
			if (bUseLocalizedPropertyNames)
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s shows the Japanese name"), Field.FieldName),
					Name.ToString(), FString(Field.JapaneseName));
			}

			// The panel shows the customization's LOCTEXT override for a row that has one, not the metadata tooltip.
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			const FText ToolTip = Override.IsEmpty() ? Property->GetToolTipText() : Override;
			if (TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese tooltip"), Field.FieldName),
				Targets.FindTranslation(ToolTip, Translation)))
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s: the compiled Japanese tooltip"), Field.FieldName),
					Translation, FString(Field.JapaneseToolTip));
			}
			TestEqualSensitive(*FString::Printf(TEXT("%s shows the Japanese tooltip"), Field.FieldName),
				ToolTip.ToString(), FString(Field.JapaneseToolTip));
		}

		// The group the five rows sit in, under Body.
		const FText Group = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::SKKBBodyCategory, FName(TEXT("PlanetCollision")));
		FString GroupTranslation;
		if (TestTrue(TEXT("the Planet Collision group has a compiled Japanese title"),
			Targets.FindTranslation(Group, GroupTranslation)))
		{
			TestEqualSensitive(TEXT("the Planet Collision group: the compiled Japanese title"),
				GroupTranslation, FString(TEXT("惑星衝突")));
		}
		TestEqualSensitive(TEXT("the Planet Collision group shows its Japanese title"),
			Group.ToString(), FString(TEXT("惑星衝突")));
		I18N.SetCurrentCulture(TEXT("en"));
		for (const FPlanetField& Field : PlanetFields)
		{
			if (const FProperty* Property = USKKBShipTuning::StaticClass()->FindPropertyByName(FName(Field.FieldName)))
			{
				const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
				const FText ToolTip = Override.IsEmpty() ? Property->GetToolTipText() : Override;
				TestEqualSensitive(*FString::Printf(TEXT("%s shows the English tooltip that states the rule"), Field.FieldName),
					ToolTip.ToString(), FString(Field.EnglishToolTip));
			}
		}
		TestEqualSensitive(TEXT("the Planet Collision group is titled Planet Collision in English"),
			SKKBTuningLayout::GetShipSubgroupTitle(SKKBTuningLayout::SKKBBodyCategory, FName(TEXT("PlanetCollision"))).ToString(),
			FString(TEXT("Planet Collision")));
	});

	It("shows Japanese for the exhaust flame rows and the Exhaust title", [this]()
	{
		// A hard check for the fields the exhaust flame adds (#74: the ramps, the shape, the colour families, the
		// nozzle glow, the thruster and the light) and the Exhaust subgroup title: a missing Japanese entry fails
		// here, where the completeness test below only warns. Every field in the Ship|Exhaust category is checked by
		// enumeration, so a field added without a new row is caught without editing this list; bExhaustBurnerSparkles
		// is included because the category filter does not care about the type.
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());
		TestTrue(TEXT("the Japanese property-name resource loads"), Targets.bPropertyNameTargetLoaded);
		TestTrue(TEXT("the Japanese tooltip resource loads"), Targets.bToolTipTargetLoaded);
		TestTrue(TEXT("the Japanese editor-text resource loads"), Targets.bEditorTextTargetLoaded);

		FInternationalization& I18N = FInternationalization::Get();
		const bool bUseLocalizedPropertyNames = SKKBShouldUseLocalizedPropertyNames();

		// Every field in the category, in declaration order. The count matches the exhaust rows in the defaults
		// tripwire (SKKBShipTuningDefaults.spec.cpp); a new field must move both.
		TArray<const FProperty*> ExhaustFields;
		for (TFieldIterator<FProperty> FieldIt(USKKBShipTuning::StaticClass()); FieldIt; ++FieldIt)
		{
			if (FieldIt->GetMetaData(TEXT("Category")) == TEXT("Ship|Exhaust"))
			{
				ExhaustFields.Add(*FieldIt);
			}
		}
		TestEqual(TEXT("the Ship|Exhaust fields match the defaults tripwire's 52 exhaust rows"),
			ExhaustFields.Num(), 52);

		// Each SetCurrentCulture costs about 0.3 s (measured), so read all English first, then switch to ja once.
		I18N.SetCurrentCulture(TEXT("en"));
		TArray<FString> EnglishNames;
		TArray<FString> EnglishToolTips;
		for (const FProperty* Property : ExhaustFields)
		{
			EnglishNames.Add(Property->GetDisplayNameText().ToString());
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			EnglishToolTips.Add((Override.IsEmpty() ? Property->GetToolTipText() : Override).ToString());
		}
		const FString EnglishExhaustTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::EffectsCategory, FName(TEXT("Exhaust"))).ToString();

		const FProperty* Thruster = USKKBShipTuning::StaticClass()->FindPropertyByName(TEXT("GlowThrusterIntensity"));
		const auto ShownToolTipOf = [](const FProperty& Property)
		{
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(&Property);
			return Override.IsEmpty() ? Property.GetToolTipText() : Override;
		};
		const FString EnglishThrusterToolTip = Thruster ? ShownToolTipOf(*Thruster).ToString() : FString();

		I18N.SetCurrentCulture(TEXT("ja"));
		for (int32 Index = 0; Index < ExhaustFields.Num(); ++Index)
		{
			const FProperty* Property = ExhaustFields[Index];
			const FString PropertyName = Property->GetName();
			const TCHAR* const FieldName = *PropertyName;
			const FText NameText = Property->GetDisplayNameText();
			const FString Name = NameText.ToString();

			FString Translation;
			TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese name"), FieldName),
				Targets.FindTranslation(NameText, Translation));
			if (bUseLocalizedPropertyNames)
			{
				TestNotEqual(*FString::Printf(TEXT("%s shows its Japanese name"), FieldName),
					Name, EnglishNames[Index]);
				if (!Translation.IsEmpty())
				{
					TestEqualSensitive(*FString::Printf(TEXT("%s shows the .po name"), FieldName),
						Name, Translation);
				}
			}
			else
			{
				// Documented behaviour of the switch: the name stays English; the compiled entry is checked above.
				TestEqual(*FString::Printf(
					TEXT("%s stays English while localized property names are off"), FieldName),
					Name, EnglishNames[Index]);
			}

			// The panel shows the customization's LOCTEXT override for a row that has one, not the metadata tooltip.
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			const FText ShownToolTip = Override.IsEmpty() ? Property->GetToolTipText() : Override;
			Translation.Reset();
			TestTrue(*FString::Printf(TEXT("%s tooltip has a compiled Japanese translation"), FieldName),
				Targets.FindTranslation(ShownToolTip, Translation));
			TestNotEqual(*FString::Printf(TEXT("%s tooltip is Japanese"), FieldName),
				ShownToolTip.ToString(), EnglishToolTips[Index]);
			if (!Translation.IsEmpty())
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s tooltip shows the .po translation"), FieldName),
					ShownToolTip.ToString(), Translation);
			}
		}

		// Two rows pinned exactly, name and tooltip: any other Japanese would still pass the loop above (it compares
		// against the compiled .po entry, not against the chosen text). The shipped text itself lives in the .po files.
		const auto CheckExactRow = [this, &Targets](
			const TCHAR* FieldName, const TCHAR* JapaneseName, const TCHAR* JapaneseToolTip)
		{
			const FProperty* Property = USKKBShipTuning::StaticClass()->FindPropertyByName(FName(FieldName));
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property))
			{
				return;
			}
			FString Translation;
			if (TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese name"), FieldName),
				Targets.FindTranslation(Property->GetDisplayNameText(), Translation)))
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s: the compiled Japanese name"), FieldName),
					Translation, FString(JapaneseName));
			}
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			const FText ShownToolTip = Override.IsEmpty() ? Property->GetToolTipText() : Override;
			if (TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese tooltip"), FieldName),
				Targets.FindTranslation(ShownToolTip, Translation)))
			{
				TestEqualSensitive(*FString::Printf(TEXT("%s: the compiled Japanese tooltip"), FieldName),
					Translation, FString(JapaneseToolTip));
			}
		};
		CheckExactRow(TEXT("ExhaustLengthFull"), TEXT("全開時の炎の長さ"),
			TEXT("噴射：全開時の炎の長さ。噴射口の外径を 2.12 とした長さ。"));
		CheckExactRow(TEXT("ExhaustLowCoreColour"), TEXT("低出力時の炎の芯の色"),
			TEXT("噴射：低出力時の炎の芯の色。"));

		// The subgroup the rows sit in, under Effects: English "Exhaust", Japanese the two-kanji word for a jet.
		const FText JapaneseExhaustTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::EffectsCategory, FName(TEXT("Exhaust")));
		TestEqualSensitive(TEXT("the Exhaust subgroup is titled Exhaust"),
			EnglishExhaustTitle, FString(TEXT("Exhaust")));
		TestEqualSensitive(TEXT("the Exhaust subgroup's Japanese title is the chosen text"),
			JapaneseExhaustTitle.ToString(), FString(TEXT("噴射")));
		FString TitleTranslation;
		TestTrue(TEXT("the Exhaust title has a compiled Japanese translation"),
			Targets.FindTranslation(JapaneseExhaustTitle, TitleTranslation));
		TestNotEqual(TEXT("the Exhaust title is Japanese"),
			JapaneseExhaustTitle.ToString(), EnglishExhaustTitle);
		if (!TitleTranslation.IsEmpty())
		{
			TestEqualSensitive(TEXT("the Exhaust title shows the .po translation"),
				JapaneseExhaustTitle.ToString(), TitleTranslation);
		}

		// The thruster's tooltip now points at the idle and afterburner fields: it must keep its Japanese too.
		if (TestNotNull(TEXT("GlowThrusterIntensity exists"), Thruster))
		{
			const FText ShownToolTip = ShownToolTipOf(*Thruster);
			FString Translation;
			TestTrue(TEXT("GlowThrusterIntensity tooltip has a compiled Japanese translation"),
				Targets.FindTranslation(ShownToolTip, Translation));
			TestNotEqual(TEXT("GlowThrusterIntensity tooltip is Japanese"),
				ShownToolTip.ToString(), EnglishThrusterToolTip);
		}
	});

	It("shows Japanese for the drift boost rows and the Drift Boost title", [this]()
	{
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());
		TestTrue(TEXT("the Japanese property-name resource loads"), Targets.bPropertyNameTargetLoaded);
		TestTrue(TEXT("the Japanese tooltip resource loads"), Targets.bToolTipTargetLoaded);
		TestTrue(TEXT("the Japanese editor-text resource loads"), Targets.bEditorTextTargetLoaded);

		TArray<const FProperty*> DriftBoostFields;
		for (TFieldIterator<FProperty> FieldIt(USKKBShipTuning::StaticClass()); FieldIt; ++FieldIt)
		{
			if (FieldIt->GetMetaData(TEXT("Category")) == TEXT("Ship|DriftBoost"))
			{
				DriftBoostFields.Add(*FieldIt);
			}
		}
		TestEqual(TEXT("the Ship|DriftBoost fields match the defaults tripwire's 12 drift boost rows"),
			DriftBoostFields.Num(), 12);

		FInternationalization& I18N = FInternationalization::Get();
		I18N.SetCurrentCulture(TEXT("en"));
		TArray<FString> EnglishToolTips;
		for (const FProperty* Property : DriftBoostFields)
		{
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			EnglishToolTips.Add((Override.IsEmpty() ? Property->GetToolTipText() : Override).ToString());
		}
		const FString EnglishTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::EffectsCategory, FName(TEXT("DriftBoost"))).ToString();

		I18N.SetCurrentCulture(TEXT("ja"));
		for (int32 Index = 0; Index < DriftBoostFields.Num(); ++Index)
		{
			const FProperty* Property = DriftBoostFields[Index];
			const FString PropertyName = Property->GetName();
			FString Translation;
			TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese name"), *PropertyName),
				Targets.FindTranslation(Property->GetDisplayNameText(), Translation));
			TestFalse(*FString::Printf(TEXT("%s's Japanese name is not empty"), *PropertyName), Translation.IsEmpty());

			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			const FText ShownToolTip = Override.IsEmpty() ? Property->GetToolTipText() : Override;
			Translation.Reset();
			TestTrue(*FString::Printf(TEXT("%s tooltip has a compiled Japanese translation"), *PropertyName),
				Targets.FindTranslation(ShownToolTip, Translation));
			TestNotEqual(*FString::Printf(TEXT("%s tooltip is Japanese"), *PropertyName),
				ShownToolTip.ToString(), EnglishToolTips[Index]);
		}

		const FText JapaneseTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::EffectsCategory, FName(TEXT("DriftBoost")));
		TestEqualSensitive(TEXT("the Drift Boost subgroup is titled Drift Boost"), EnglishTitle, FString(TEXT("Drift Boost")));
		TestEqualSensitive(TEXT("the Drift Boost subgroup's Japanese title is the chosen text"),
			JapaneseTitle.ToString(), FString(TEXT("ドリフトブースト")));
		FString TitleTranslation;
		TestTrue(TEXT("the Drift Boost title has a compiled Japanese translation"),
			Targets.FindTranslation(JapaneseTitle, TitleTranslation));
	});

	It("shows Japanese for the drift charge rows and the Drift Charge title", [this]()
	{
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());
		TestTrue(TEXT("the Japanese property-name resource loads"), Targets.bPropertyNameTargetLoaded);
		TestTrue(TEXT("the Japanese tooltip resource loads"), Targets.bToolTipTargetLoaded);
		TestTrue(TEXT("the Japanese editor-text resource loads"), Targets.bEditorTextTargetLoaded);

		TArray<const FProperty*> DriftChargeFields;
		for (TFieldIterator<FProperty> FieldIt(USKKBShipTuning::StaticClass()); FieldIt; ++FieldIt)
		{
			if (FieldIt->GetMetaData(TEXT("Category")) == TEXT("Ship|DriftCharge"))
			{
				DriftChargeFields.Add(*FieldIt);
			}
		}
		TestEqual(TEXT("the Ship|DriftCharge fields match the defaults tripwire's 9 drift charge rows"),
			DriftChargeFields.Num(), 9);

		FInternationalization& I18N = FInternationalization::Get();
		I18N.SetCurrentCulture(TEXT("en"));
		TArray<FString> EnglishToolTips;
		for (const FProperty* Property : DriftChargeFields)
		{
			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			EnglishToolTips.Add((Override.IsEmpty() ? Property->GetToolTipText() : Override).ToString());
		}
		const FString EnglishTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::EffectsCategory, FName(TEXT("DriftCharge"))).ToString();

		I18N.SetCurrentCulture(TEXT("ja"));
		for (int32 Index = 0; Index < DriftChargeFields.Num(); ++Index)
		{
			const FProperty* Property = DriftChargeFields[Index];
			const FString PropertyName = Property->GetName();
			FString Translation;
			TestTrue(*FString::Printf(TEXT("%s has a compiled Japanese name"), *PropertyName),
				Targets.FindTranslation(Property->GetDisplayNameText(), Translation));
			TestFalse(*FString::Printf(TEXT("%s's Japanese name is not empty"), *PropertyName), Translation.IsEmpty());

			const FText Override = SKKBTuningLayout::GetShipFieldToolTipOverride(Property);
			const FText ShownToolTip = Override.IsEmpty() ? Property->GetToolTipText() : Override;
			Translation.Reset();
			TestTrue(*FString::Printf(TEXT("%s tooltip has a compiled Japanese translation"), *PropertyName),
				Targets.FindTranslation(ShownToolTip, Translation));
			TestNotEqual(*FString::Printf(TEXT("%s tooltip is Japanese"), *PropertyName),
				ShownToolTip.ToString(), EnglishToolTips[Index]);
		}

		const FText JapaneseTitle = SKKBTuningLayout::GetShipSubgroupTitle(
			SKKBTuningLayout::EffectsCategory, FName(TEXT("DriftCharge")));
		TestEqualSensitive(TEXT("the Drift Charge subgroup is titled Drift Charge"), EnglishTitle, FString(TEXT("Drift Charge")));
		TestEqualSensitive(TEXT("the Drift Charge subgroup's Japanese title is the chosen text"),
			JapaneseTitle.ToString(), FString(TEXT("ドリフトチャージ")));
		FString TitleTranslation;
		TestTrue(TEXT("the Drift Charge title has a compiled Japanese translation"),
			Targets.FindTranslation(JapaneseTitle, TitleTranslation));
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
		TestEqual(TEXT("the expressway tuning's fourteen fields are gathered"), Fields.Num(), 14);
		const auto HasField = [&Fields](const TCHAR* FieldName)
		{
			return Fields.ContainsByPredicate(
				[FieldName](const FSKKBEditorText& Text) { return Text.Label.Contains(FieldName); });
		};
		TestTrue(TEXT("the exit glide rate is a tuning field"), HasField(TEXT("ExitGlideRateMs2")));
		TestFalse(TEXT("the old gate exit fade time is gone"), HasField(TEXT("GateExitFadeS")));

		// The shape lives on the actor (R20), so the shape, gate and tuning rows ship with Japanese too, as do the
		// planner-facing Look knobs and the real look's numbers.
		TArray<FSKKBEditorText> ActorFields;
		AddSKKBExpresswayFieldTexts(*this, ActorFields);
		TestEqual(TEXT("the expressway actor's twenty-six planner fields are gathered"), ActorFields.Num(), 26);
		Fields.Append(ActorFields);
		const int32 FieldCountBeforeGateColors = Fields.Num();
		AddSKKBFieldTexts(Fields, FExpresswayWarpGateColors::StaticStruct());
		TestEqual(TEXT("the warp gate's seven colours are gathered"), Fields.Num(), FieldCountBeforeGateColors + 7);

		TArray<FSKKBEditorText> AssetFields;
		AddSKKBExpresswayAssetTexts(*this, AssetFields);
		TestEqual(TEXT("the expressway actor's fifteen asset and component fields are gathered"), AssetFields.Num(), 15);
		for (const FSKKBEditorText& Field : AssetFields)
		{
			FString AssetTranslation;
			TestTrue(*FString::Printf(TEXT("%s has a Japanese display name"), *Field.Label),
				Targets.FindTranslation(Field.DisplayName, AssetTranslation));
			if (Field.bHasToolTip)
			{
				TestTrue(*FString::Printf(TEXT("%s has a Japanese tooltip"), *Field.Label),
					Targets.FindTranslation(Field.ToolTip, AssetTranslation));
			}
		}
		AddSKKBClassText(Fields, ASKKBExpressway::StaticClass(), TEXT("ASKKBExpressway (class)"));

		// Functions are not FPropertys: the Blueprint function menus still show their display names and tooltips, so the
		// one callable function is checked the same strict way.
		TArray<FSKKBEditorText> ActorFunctions;
		AddSKKBExpresswayFunctionTexts(*this, ActorFunctions);
		TestEqual(TEXT("the expressway actor's one callable function is gathered"), ActorFunctions.Num(), 1);
		Fields.Append(ActorFunctions);

		// The class doc a planner reads at the asset picker: a rewrite of it must not silently drop its Japanese.
		const int32 FieldCount = Fields.Num();
		AddSKKBClassText(Fields, USKKBExpresswayTuning::StaticClass(), TEXT("USKKBExpresswayTuning (class)"));
		TestEqual(TEXT("the expressway tuning class text is gathered"), Fields.Num(), FieldCount + 1);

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

	It("fails when a camera framing or look-ahead field has no Japanese", [this]()
	{
		FSKKBJapaneseTargets Targets;
		Targets.Load(FPaths::ProjectContentDir());
		TestTrue(TEXT("the Japanese property-name resource loads"), Targets.bPropertyNameTargetLoaded);
		TestTrue(TEXT("the Japanese tooltip resource loads"), Targets.bToolTipTargetLoaded);
		const TCHAR* const Fields[] = {
			TEXT("ArmLength"), TEXT("CameraHeight"), TEXT("BaseFOV"), TEXT("bCameraLookLeads"),
			TEXT("CameraLookMaxOffsetDeg"), TEXT("CameraLookLagSpeed"), TEXT("bChaseCamera"),
			TEXT("CameraBaseTiltDeg"),
			TEXT("bCameraFramingCurve"),
			TEXT("ArmLengthCruise"),
			TEXT("ArmLengthBurn"),
			TEXT("ArmLengthGate"),
			TEXT("FOVCruise"),
			TEXT("FOVBurn"),
			TEXT("FOVGate"),
			TEXT("CameraFramingGateSpeedMs"),
			TEXT("bCameraFollowInShipFrame"),
			TEXT("CameraLookAheadSec"),
			TEXT("CameraLookAheadBuildRate"),
			TEXT("CameraLookAheadReleaseRate"),
			TEXT("bCameraLookAheadFromVelocity"),
			TEXT("bCameraLookAheadSlowerHeading"),
			TEXT("CameraDriftSlideLagSec"),
		};
		TArray<FSKKBEnglishRow> Rows;
		for (const TCHAR* FieldName : Fields)
		{
			const FProperty* Property = FFlightControlParams::StaticStruct()->FindPropertyByName(FName(FieldName));
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), FieldName), Property)) { Rows.Add({FieldName, Property}); }
		}

		// Each SetCurrentCulture costs about 0.3 s (measured), so read all English first, then switch to ja once.
		FInternationalization& I18N = FInternationalization::Get();
		I18N.SetCurrentCulture(TEXT("en"));
		for (FSKKBEnglishRow& Row : Rows)
		{
			Row.EnglishName = Row.Property->GetDisplayNameText().ToString();
			Row.EnglishToolTip = Row.Property->GetToolTipText().ToString();
		}

		I18N.SetCurrentCulture(TEXT("ja"));
		for (const FSKKBEnglishRow& Row : Rows)
		{
			const TCHAR* FieldName = Row.FieldName;
			const FProperty* Property = Row.Property;
			const FString& EnglishName = Row.EnglishName;
			const FString& EnglishTip = Row.EnglishToolTip;
			const FText Name = Property->GetDisplayNameText();
			const FText Tip = Property->GetToolTipText();
			FString Translation;
			TestTrue(*FString::Printf(TEXT("%s has a Japanese name"), FieldName), Targets.FindTranslation(Name, Translation));
			if (SKKBShouldUseLocalizedPropertyNames())
			{
				TestNotEqual(*FString::Printf(TEXT("%s shows Japanese name"), FieldName), Name.ToString(), EnglishName);
				if (!Translation.IsEmpty()) { TestEqualSensitive(FieldName, Name.ToString(), Translation); }
			}
			else { TestEqualSensitive(FieldName, Name.ToString(), EnglishName); }
			TestTrue(*FString::Printf(TEXT("%s has a Japanese tooltip"), FieldName), Targets.FindTranslation(Tip, Translation));
			TestNotEqual(*FString::Printf(TEXT("%s shows Japanese tooltip"), FieldName), Tip.ToString(), EnglishTip);
			if (!Translation.IsEmpty()) { TestEqualSensitive(FieldName, Tip.ToString(), Translation); }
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

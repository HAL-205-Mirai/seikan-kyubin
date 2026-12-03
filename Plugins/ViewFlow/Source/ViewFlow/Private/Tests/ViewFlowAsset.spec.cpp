#include "Misc/AutomationTest.h"

#include "Misc/DataValidation.h"
#include "ViewFlowActions.h"
#include "ViewFlowAsset.h"
#include "ViewFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowAssetSpec, "ViewFlow.Asset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UViewFlowAsset* Asset = nullptr;

	FViewFlowTransition& AddTransition(const TCHAR* From, const TCHAR* To)
	{
		FViewFlowTransition& Transition = Asset->Transitions.AddDefaulted_GetRef();
		Transition.From = FName(From);
		Transition.To = FName(To);
		return Transition;
	}

	static FViewFlowPanelCue MakeCue(const EViewFlowCueType Type, const EViewFlowCueSide Side, const float StartSec, const float DurationSec)
	{
		FViewFlowPanelCue Cue;
		Cue.Type = Type;
		Cue.Side = Side;
		Cue.StartSec = StartSec;
		Cue.DurationSec = DurationSec;
		return Cue;
	}

	/** An event the resolved transition carries, so a spec tells the rules apart by their events. */
	void AddMarkerEvent(FViewFlowTransition& Transition, const TCHAR* Label)
	{
		UViewFlowRecordingAction* Action = NewObject<UViewFlowRecordingAction>(Asset);
		Action->Label = Label;
		FViewFlowEvent& Event = Transition.Events.AddDefaulted_GetRef();
		Event.Action = Action;
	}

	FString MarkerOf(const FViewFlowResolvedTransition& Resolved)
	{
		if (Resolved.Events.IsEmpty())
		{
			return TEXT("none");
		}
		return Cast<UViewFlowRecordingAction>(Resolved.Events[0].Action)->Label;
	}

#if WITH_EDITOR
	void AddAzimuthOverride(const float DeltaDeg)
	{
		FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("ending"));
		Rule.CameraPath.bOverride_AzimuthDeltaDeg = true;
		Rule.CameraPath.AzimuthDeltaDeg = DeltaDeg;
	}

	/** main at azimuth -26 and ending at azimuth 0, both orbit. */
	void SetUpOrbitEnds()
	{
		Asset->Views[0].Camera.Source = EViewFlowCameraSource::Orbit;
		Asset->Views[0].Camera.AzimuthDeg = -26.f;
		Asset->Views[2].Camera.Source = EViewFlowCameraSource::Orbit;
		Asset->Views[2].Camera.AzimuthDeg = 0.f;
	}

	int32 CountErrors(EDataValidationResult& OutResult)
	{
		FDataValidationContext Context;
		OutResult = Asset->IsDataValid(Context);
		return Context.GetNumErrors();
	}

	int32 CountWarnings()
	{
		FDataValidationContext Context;
		Asset->IsDataValid(Context);
		return Context.GetNumWarnings();
	}
#endif

END_DEFINE_SPEC(FViewFlowAssetSpec)

void FViewFlowAssetSpec::Define()
{
	BeforeEach([this]()
	{
		Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
		Asset->Views = {
			ViewFlowTest::MakeView(TEXT("main"), TEXT("gameplay"), 1.f),
			ViewFlowTest::MakeView(TEXT("gameplay"), TEXT("ending"), 0.f),
			ViewFlowTest::MakeView(TEXT("ending"), TEXT("main"), 0.f),
		};
		Asset->StartView = TEXT("main");
		Asset->Defaults.DurationSec = 2.f;
		Asset->Defaults.Ease = EViewFlowEase::Linear;
		Asset->Defaults.CoverWindow = FVector2D(0.1, 0.9);
	});

	Describe("GetSubjectAnchor", [this]()
	{
		It("carries only the location and the yaw", [this]()
		{
			Asset->MenuScene.SubjectLocation = FVector(100.0, 200.0, 300.0);
			Asset->MenuScene.SubjectYaw = 45.f;
			const FTransform Anchor = Asset->MenuScene.GetSubjectAnchor();
			TestTrue(TEXT("location"), Anchor.GetLocation().Equals(FVector(100.0, 200.0, 300.0), 1e-3));
			TestTrue(TEXT("rotation"), Anchor.Rotator().Equals(FRotator(0.0, 45.0, 0.0), 1e-3));
			TestTrue(TEXT("scale"), Anchor.GetScale3D().Equals(FVector::OneVector, 1e-3));
		});
	});

	Describe("FViewFlowCoverSettings", [this]()
	{
		It("defaults to the parameter names the menu materials read", [this]()
		{
			const FViewFlowCoverSettings Settings;
			TestEqual(TEXT("cover"), Settings.CoverParam, FName(TEXT("Cover")));
			TestEqual(TEXT("iris centre"), Settings.IrisCenterParam, FName(TEXT("IrisCenterPx")));
			TestEqual(TEXT("iris radius"), Settings.IrisRadiusParam, FName(TEXT("IrisRadiusPx")));
			TestEqual(TEXT("iris shape exponent"), Settings.IrisShapeExponentParam, FName(TEXT("IrisShapeExponent")));
			TestEqual(TEXT("view size"), Settings.ViewSizeParam, FName(TEXT("ViewSizePx")));
			TestEqual(TEXT("scene tint"), Settings.SceneTintParam, FName(TEXT("SceneTint")));
			TestEqual(TEXT("menu light weight"), Settings.MenuLightWeightParam, FName(TEXT("MenuLightWeight")));
			TestEqual(TEXT("sel radius"), Settings.IrisSelRadiusParam, FName(TEXT("IrisSelRadiusPx")));
			TestEqual(TEXT("pop radius"), Settings.IrisPopRadiusParam, FName(TEXT("IrisPopRadiusPx")));
			TestEqual(TEXT("accent radius"), Settings.IrisAccentRadiusParam, FName(TEXT("IrisAccentRadiusPx")));
		});

		It("defaults the iris stages to sel, pop, accent, then the scene", [this]()
		{
			const FViewFlowCoverSettings Settings;
			TestTrue(TEXT("sel"), Settings.SelWindow == FVector2D(0.0, 0.35));
			TestTrue(TEXT("pop"), Settings.PopWindow == FVector2D(0.2, 0.55));
			TestTrue(TEXT("accent"), Settings.AccentWindow == FVector2D(0.4, 0.75));
			TestTrue(TEXT("scene"), Settings.SceneWindow == FVector2D(0.6, 1.0));
		});

		It("defaults the iris to a circle", [this]()
		{
			const FViewFlowCoverSettings Settings;
			TestEqual(TEXT("iris shape exponent"), Settings.IrisShapeExponent, 2.f);
		});
	});

	Describe("camera data defaults", [this]()
	{
		It("defaults a view to the live camera on the subject", [this]()
		{
			const FViewFlowView View;
			TestTrue(TEXT("anchor"), View.Anchor == EViewFlowAnchor::Subject);
			TestTrue(TEXT("anchor rotation"), View.AnchorRotation == EViewFlowAnchorRotation::Full);
			TestTrue(TEXT("source"), View.Camera.Source == EViewFlowCameraSource::Live);
			TestEqual(TEXT("distance"), View.Camera.DistanceCm, 1000.f);
			TestEqual(TEXT("fov"), View.Camera.StageVerticalFovDeg, 40.f);
			TestTrue(TEXT("screen offset"), View.Camera.ScreenOffset.IsZero());
			TestTrue(TEXT("target offset"), View.Camera.TargetOffsetCm.IsZero());
		});

		It("defaults a camera path to no override and no capture", [this]()
		{
			const FViewFlowCameraPath Path;
			TestFalse(TEXT("override"), Path.bOverride_AzimuthDeltaDeg);
			TestFalse(TEXT("capture"), Path.bCaptureLiveAtStart);
			TestEqual(TEXT("arc distance"), Path.ArcDistanceCm, 0.f);
			TestEqual(TEXT("arc elevation"), Path.ArcElevationDeg, 0.f);
		});
	});

	Describe("panel data", [this]()
	{
		It("defaults both panel windows to the whole transition", [this]()
		{
			const FViewFlowTransitionDefaults Defaults;
			TestEqual(TEXT("in"), Defaults.PanelInWindow, FVector2D(0.0, 1.0));
			TestEqual(TEXT("out"), Defaults.PanelOutWindow, FVector2D(0.0, 1.0));
		});

		It("defaults a view to no panel and no existing widget", [this]()
		{
			const FViewFlowView View;
			TestTrue(TEXT("panel"), View.Panel.IsNull());
			TestTrue(TEXT("existing widget"), View.ExistingWidget.IsNull());
		});
	});

	Describe("ResolveTransition", [this]()
	{
		It("carries the panel cues of the matched rule", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("ending"));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealOut, EViewFlowCueSide::FromPanel, 0.f, 0.2f));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::Fill, EViewFlowCueSide::ToPanel, 0.1f, 0.5f));
			const FViewFlowResolvedTransition Resolved = Asset->ResolveTransition(TEXT("main"), TEXT("ending"));
			TestEqual(TEXT("cues"), Resolved.PanelCues.Num(), 2);
			TestEqual(TEXT("none without a rule"), Asset->ResolveTransition(TEXT("ending"), TEXT("main")).PanelCues.Num(), 0);
		});

		It("finds the first reveal cue of a side and ignores Fill cues", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("ending"));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::Fill, EViewFlowCueSide::ToPanel, 0.f, 0.1f));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealIn, EViewFlowCueSide::ToPanel, 0.3f, 0.1f));
			const FViewFlowResolvedTransition Resolved = Asset->ResolveTransition(TEXT("main"), TEXT("ending"));
			const FViewFlowPanelCue* Found = Resolved.FindRevealCue(EViewFlowCueSide::ToPanel);
			if (TestNotNull(TEXT("to side"), Found))
			{
				TestEqual(TEXT("start"), Found->StartSec, 0.3f);
			}
			TestNull(TEXT("from side"), Resolved.FindRevealCue(EViewFlowCueSide::FromPanel));
		});
		It("carries the camera path of the matched rule", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("gameplay"));
			Rule.CameraPath.bOverride_AzimuthDeltaDeg = true;
			Rule.CameraPath.AzimuthDeltaDeg = 26.f;
			Rule.CameraPath.ArcDistanceCm = 300.f;
			Rule.CameraPath.bCaptureLiveAtStart = true;

			const FViewFlowCameraPath& Path = Asset->ResolveTransition(TEXT("main"), TEXT("gameplay")).CameraPath;
			TestTrue(TEXT("override"), Path.bOverride_AzimuthDeltaDeg);
			TestEqual(TEXT("delta"), Path.AzimuthDeltaDeg, 26.f);
			TestEqual(TEXT("arc distance"), Path.ArcDistanceCm, 300.f);
			TestTrue(TEXT("capture"), Path.bCaptureLiveAtStart);
		});

		It("returns a default camera path without a rule", [this]()
		{
			AddTransition(TEXT("ending"), TEXT("main")).CameraPath.ArcDistanceCm = 300.f;

			const FViewFlowCameraPath& Path = Asset->ResolveTransition(TEXT("main"), TEXT("gameplay")).CameraPath;
			TestFalse(TEXT("override"), Path.bOverride_AzimuthDeltaDeg);
			TestFalse(TEXT("capture"), Path.bCaptureLiveAtStart);
			TestEqual(TEXT("arc distance"), Path.ArcDistanceCm, 0.f);
		});

		It("returns From and To for an exact rule, an Any rule and the default", [this]()
		{
			AddTransition(TEXT("ending"), TEXT("main"));
			AddTransition(TEXT("Any"), TEXT("gameplay"));

			const FViewFlowResolvedTransition Exact = Asset->ResolveTransition(TEXT("ending"), TEXT("main"));
			TestEqual(TEXT("exact from"), Exact.From, FName(TEXT("ending")));
			TestEqual(TEXT("exact to"), Exact.To, FName(TEXT("main")));

			const FViewFlowResolvedTransition AnyRule = Asset->ResolveTransition(TEXT("main"), TEXT("gameplay"));
			TestEqual(TEXT("any from"), AnyRule.From, FName(TEXT("main")));
			TestEqual(TEXT("any to"), AnyRule.To, FName(TEXT("gameplay")));

			const FViewFlowResolvedTransition Default = Asset->ResolveTransition(TEXT("gameplay"), TEXT("ending"));
			TestEqual(TEXT("default from"), Default.From, FName(TEXT("gameplay")));
			TestEqual(TEXT("default to"), Default.To, FName(TEXT("ending")));
		});

		It("falls back to the default transition without a rule", [this]()
		{
			const FViewFlowResolvedTransition Resolved = Asset->ResolveTransition(TEXT("main"), TEXT("gameplay"));
			TestEqual(TEXT("duration"), Resolved.DurationSec, 2.f);
			TestTrue(TEXT("ease"), Resolved.Ease == EViewFlowEase::Linear);
			TestTrue(TEXT("window"), Resolved.CoverWindow == FVector2D(0.1, 0.9));
			TestTrue(TEXT("no events"), Resolved.Events.IsEmpty());
		});

		It("applies only the fields a rule overrides", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("ending"), TEXT("main"));
			Rule.bOverride_DurationSec = true;
			Rule.DurationSec = 0.6f;
			Rule.bOverride_Ease = true;
			Rule.Ease = EViewFlowEase::QuintInOut;
			Rule.CoverWindow = FVector2D(0.5, 0.6);

			const FViewFlowResolvedTransition Resolved = Asset->ResolveTransition(TEXT("ending"), TEXT("main"));
			TestEqual(TEXT("duration"), Resolved.DurationSec, 0.6f);
			TestTrue(TEXT("ease"), Resolved.Ease == EViewFlowEase::QuintInOut);
			TestTrue(TEXT("window keeps the default"), Resolved.CoverWindow == FVector2D(0.1, 0.9));
		});

		It("prefers an exact match over a rule with Any, whatever the order", [this]()
		{
			AddMarkerEvent(AddTransition(TEXT("Any"), TEXT("main")), TEXT("any-to"));
			AddMarkerEvent(AddTransition(TEXT("ending"), TEXT("Any")), TEXT("from-any"));
			AddMarkerEvent(AddTransition(TEXT("ending"), TEXT("main")), TEXT("exact"));
			TestEqual(TEXT("exact"), MarkerOf(Asset->ResolveTransition(TEXT("ending"), TEXT("main"))), FString(TEXT("exact")));
		});

		It("prefers a rule with Any on one side over the default", [this]()
		{
			AddMarkerEvent(AddTransition(TEXT("Any"), TEXT("main")), TEXT("any-to"));
			TestEqual(TEXT("one side Any"), MarkerOf(Asset->ResolveTransition(TEXT("ending"), TEXT("main"))), FString(TEXT("any-to")));
			TestEqual(TEXT("other target: default"), MarkerOf(Asset->ResolveTransition(TEXT("ending"), TEXT("gameplay"))), FString(TEXT("none")));
		});

		It("prefers one side Any over Any on both sides", [this]()
		{
			AddMarkerEvent(AddTransition(TEXT("Any"), TEXT("Any")), TEXT("both-any"));
			AddMarkerEvent(AddTransition(TEXT("Any"), TEXT("main")), TEXT("any-to"));
			TestEqual(TEXT("one side"), MarkerOf(Asset->ResolveTransition(TEXT("ending"), TEXT("main"))), FString(TEXT("any-to")));
			TestEqual(TEXT("both Any"), MarkerOf(Asset->ResolveTransition(TEXT("main"), TEXT("gameplay"))), FString(TEXT("both-any")));
		});
	});

#if WITH_EDITOR
	Describe("IsDataValid", [this]()
	{
		It("accepts a consistent asset, with Any in a transition", [this]()
		{
			AddTransition(TEXT("Any"), TEXT("main"));
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Valid);
		});

		It("reports a duplicate view Id", [this]()
		{
			Asset->Views.Add(ViewFlowTest::MakeView(TEXT("gameplay"), TEXT("main"), 0.f));
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("reports a Start View that does not exist", [this]()
		{
			Asset->StartView = TEXT("lobby");
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("reports a Next View that does not exist", [this]()
		{
			Asset->Views[1].NextView = TEXT("credits");
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("reports a transition From and To that do not exist", [this]()
		{
			AddTransition(TEXT("lobby"), TEXT("main"));
			AddTransition(TEXT("main"), TEXT("credits"));
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 2);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("reports an azimuth delta override between two orbit views that misses the end azimuth", [this]()
		{
			SetUpOrbitEnds();
			AddAzimuthOverride(30.f);
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("accepts an azimuth delta override that lands on the end azimuth", [this]()
		{
			SetUpOrbitEnds();
			AddAzimuthOverride(26.f);
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Valid);
		});

		It("accepts an azimuth delta override that lands a full turn away", [this]()
		{
			SetUpOrbitEnds();
			AddAzimuthOverride(26.f + 360.f);
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
		});

		It("does not check an azimuth delta override when one end is live", [this]()
		{
			SetUpOrbitEnds();
			Asset->Views[2].Camera.Source = EViewFlowCameraSource::Live;
			AddAzimuthOverride(30.f);
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
		});

		It("reports a cue that ends after the transition", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("ending"));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealIn, EViewFlowCueSide::ToPanel, 1.5f, 0.6f));
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("measures a cue against the overridden duration of its transition", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("ending"));
			Rule.bOverride_DurationSec = true;
			Rule.DurationSec = 3.f;
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::Fill, EViewFlowCueSide::FromPanel, 2.f, 1.f));
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
		});

		It("reports a panel class that does not implement the revealable interface", [this]()
		{
			Asset->Views[0].Panel = UUserWidget::StaticClass();
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("reports an existing widget class that does not implement the revealable interface", [this]()
		{
			Asset->Views[1].ExistingWidget = UUserWidget::StaticClass();
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
		});

		It("reports a view with a panel whose cover is not 0 or 1", [this]()
		{
			Asset->Views[0].Panel = UViewFlowTestPanel::StaticClass();
			Asset->Views[0].Cover = 0.5f;
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Invalid);
		});

		It("reports a view with an existing widget whose cover is not 0 or 1", [this]()
		{
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			Asset->Views[1].Cover = 0.3f;
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 1);
		});

		It("accepts a cover between 0 and 1 on a view without a panel or existing widget", [this]()
		{
			Asset->Views[1].Cover = 0.5f;
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
		});

		It("warns about panel cues on a transition whose ends have different covers", [this]()
		{
			FViewFlowTransition& Rule = AddTransition(TEXT("main"), TEXT("ending"));
			Rule.PanelCues.Add(MakeCue(EViewFlowCueType::RevealIn, EViewFlowCueSide::ToPanel, 0.f, 0.5f));
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
			TestEqual(TEXT("warnings"), CountWarnings(), 1);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Valid);
		});

		It("does not warn about panel cues where the covers match, or about a change without cues", [this]()
		{
			Asset->Views[2].Cover = 1.f;
			FViewFlowTransition& Matching = AddTransition(TEXT("main"), TEXT("ending"));
			Matching.PanelCues.Add(MakeCue(EViewFlowCueType::RevealIn, EViewFlowCueSide::ToPanel, 0.f, 0.5f));
			AddTransition(TEXT("main"), TEXT("gameplay"));
			TestEqual(TEXT("warnings"), CountWarnings(), 0);
		});

		It("accepts panel and existing widget classes that implement the interface", [this]()
		{
			Asset->Views[0].Panel = UViewFlowTestPanel::StaticClass();
			Asset->Views[1].ExistingWidget = UViewFlowTestRevealable::StaticClass();
			EDataValidationResult Result;
			TestEqual(TEXT("errors"), CountErrors(Result), 0);
			TestTrue(TEXT("result"), Result == EDataValidationResult::Valid);
		});
	});
#endif
}

#endif

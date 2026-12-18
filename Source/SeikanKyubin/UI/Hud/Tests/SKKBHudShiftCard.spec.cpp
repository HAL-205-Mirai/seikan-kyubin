#include "Misc/AutomationTest.h"

#include "Components/Spacer.h"

#include "GameRound/SKKBGameRoundSettings.h"
#include "UI/Hud/SKKBHudShiftCardMotion.h"
#include "UI/Hud/SKKBHudWidget.h"
#include "UI/Hud/Tests/SKKBHudShiftCardWidgetTestDouble.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudShiftCardMotionSpec, "SKKB.Hud.ShiftCard.Motion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float Tolerance = 1e-3f;

	FSKKBHudShiftCardTuning Tuning;

	FSKKBHudShiftCardSample At(float AgeS) const
	{
		return SKKBHudShiftCardMotion::Sample(AgeS, Tuning);
	}

END_DEFINE_SPEC(FSKKBHudShiftCardMotionSpec)

void FSKKBHudShiftCardMotionSpec::Define()
{
	It("starts the hero, the card and the footer at 0, 0.25 and 0.5 s", [this]()
	{
		TestTrue(TEXT("shown at 0"), At(0.f).bShown);
		TestEqual(TEXT("hero before"), At(0.f).Hero.Opacity, 0.f);
		TestTrue(TEXT("hero after"), At(0.02f).Hero.Opacity > 0.f);
		TestEqual(TEXT("card before"), At(0.24f).Card.Opacity, 0.f);
		TestTrue(TEXT("card after"), At(0.27f).Card.Opacity > 0.f);
		TestEqual(TEXT("footer before"), At(0.49f).Footer.Opacity, 0.f);
		TestTrue(TEXT("footer after"), At(0.52f).Footer.Opacity > 0.f);
	});

	It("lands a root over 0.3 s: 1.15 down to 0.97 at 48 % and back to 1", [this]()
	{
		TestEqual(TEXT("hero start"), At(0.f).Hero.Scale, 1.15f, Tolerance);
		TestEqual(TEXT("hero under"), At(0.48f * 0.3f).Hero.Scale, 0.97f, Tolerance);
		TestEqual(TEXT("hero end"), At(0.3f).Hero.Scale, 1.f, Tolerance);
		TestEqual(TEXT("card start"), At(0.25f).Card.Scale, 1.15f, Tolerance);
		TestEqual(TEXT("card under"), At(0.25f + 0.48f * 0.3f).Card.Scale, 0.97f, Tolerance);
		TestEqual(TEXT("footer end"), At(0.8f).Footer.Scale, 1.f, Tolerance);
	});

	It("shows the scan from 0.8 to 1.3 s and moves it across", [this]()
	{
		TestFalse(TEXT("before"), At(0.79f).bScanShown);
		TestTrue(TEXT("at start"), At(0.8f).bScanShown);
		TestTrue(TEXT("late"), At(1.29f).bScanShown);
		TestFalse(TEXT("at stamp"), At(1.3f).bScanShown);
		TestEqual(TEXT("start"), At(0.8f).Scan01, 0.f, Tolerance);
		TestEqual(TEXT("middle"), At(1.05f).Scan01, 0.5f, Tolerance);
	});

	It("stamps from 1.3 s: 1.10, 0.97 at 48 %, 1.0 at 1.6 s", [this]()
	{
		TestFalse(TEXT("before"), At(1.29f).bStamped);
		TestTrue(TEXT("after"), At(1.301f).bStamped);
		TestEqual(TEXT("start"), At(1.301f).StampScale, 1.1f, 1e-2f);
		TestEqual(TEXT("under"), At(1.3f + 0.48f * 0.3f).StampScale, 0.97f, Tolerance);
		TestEqual(TEXT("end"), At(1.6f).StampScale, 1.f, Tolerance);
	});

	It("flashes the contact outline during the stamp only", [this]()
	{
		TestEqual(TEXT("middle"), At(1.45f).ContactOpacity, 0.9f, Tolerance);
		TestEqual(TEXT("at the end"), At(1.6f).ContactOpacity, 0.f);
		TestEqual(TEXT("after"), At(2.f).ContactOpacity, 0.f);
		TestEqual(TEXT("before"), At(1.2f).ContactOpacity, 0.f);
	});

	It("fades the status in over 0.3 s after the stamp", [this]()
	{
		TestEqual(TEXT("at the stamp end"), At(1.6f).StatusOpacity, 0.f);
		TestTrue(TEXT("not full at 1.8 s"), At(1.8f).StatusOpacity < 1.f);
		TestEqual(TEXT("full"), At(1.9f).StatusOpacity, 1.f, Tolerance);
	});

	It("holds the complete card for 3 s from 1.9 s", [this]()
	{
		TestEqual(TEXT("complete at"), Tuning.GetCompleteAtS(), 1.9f, Tolerance);
		TestEqual(TEXT("total"), Tuning.GetTotalS(), 5.35f, Tolerance);
		for (const float AgeS : { 1.9f, 3.5f, 4.9f })
		{
			const FSKKBHudShiftCardSample Sample = At(AgeS);
			TestEqual(TEXT("hero"), Sample.Hero.Opacity, 1.f);
			TestEqual(TEXT("card"), Sample.Card.Opacity, 1.f);
			TestEqual(TEXT("footer"), Sample.Footer.Opacity, 1.f);
			TestEqual(TEXT("status"), Sample.StatusOpacity, 1.f, Tolerance);
		}
	});

	It("fades out from 4.9 s, half at 5.125 s, gone at 5.35 s", [this]()
	{
		const FSKKBHudShiftCardSample Half = At(5.125f);
		TestEqual(TEXT("hero half"), Half.Hero.Opacity, 0.5f, Tolerance);
		TestEqual(TEXT("card half"), Half.Card.Opacity, 0.5f, Tolerance);
		TestEqual(TEXT("footer half"), Half.Footer.Opacity, 0.5f, Tolerance);
		TestTrue(TEXT("shown before the total"), At(5.34f).bShown);
		TestFalse(TEXT("gone at the total"), At(5.35f).bShown);
	});

	It("requests the hero title's start and land once each, as the card's ticks pass them", [this]()
	{
		FSKKBHudShiftCardAge Age;
		TArray<float> Starts;
		TArray<float> Lands;
		int32 Cards = 0;
		int32 Stamps = 0;
		Age.Update(TOptional<float>());
		for (int32 Tick = 0; Tick * 0.05f < Tuning.GetTotalS(); ++Tick)
		{
			const float AgeS = Tick * 0.05f;
			Age.Update(AgeS);
			Cards += Age.HasCardJustLanded(Tuning);
			Stamps += Age.HasStampJustLanded(Tuning);
			if (Age.HasTitleJustStarted())
			{
				Starts.Add(AgeS);
			}
			if (Age.HasTitleJustLanded(Tuning))
			{
				Lands.Add(AgeS);
			}
		}
		TestEqual(TEXT("one card landing"), Cards, 1);
		TestEqual(TEXT("one stamp landing"), Stamps, 1);
		if (TestEqual(TEXT("one start"), Starts.Num(), 1))
		{
			TestEqual(TEXT("start on the first tick"), Starts[0], 0.f, Tolerance);
		}
		if (TestEqual(TEXT("one land"), Lands.Num(), 1))
		{
			TestTrue(TEXT("land on the tick that reaches the pop's end"), Lands[0] >= Tuning.PopDurationS && Lands[0] < Tuning.PopDurationS + 0.05f);
		}
	});

	It("requests nothing for a card first seen late or without an age", [this]()
	{
		FSKKBHudShiftCardAge Late;
		Late.Update(Tuning.PopDurationS + 0.3f);
		TestFalse(TEXT("late start"), Late.HasTitleJustStarted());
		TestFalse(TEXT("late land"), Late.HasTitleJustLanded(Tuning));

		FSKKBHudShiftCardAge Gone;
		Gone.Update(0.1f);
		Gone.Update(TOptional<float>());
		TestFalse(TEXT("no age, start"), Gone.HasTitleJustStarted());
		TestFalse(TEXT("no age, land"), Gone.HasTitleJustLanded(Tuning));
	});

	It("requests the start again for the next round's card", [this]()
	{
		FSKKBHudShiftCardAge Age;
		Age.Update(1.f);
		Age.Update(TOptional<float>());
		Age.Update(0.f);
		TestTrue(TEXT("new card starts"), Age.HasTitleJustStarted());
	});

	It("is not shown without an age or before the start", [this]()
	{
		TestFalse(TEXT("no age"), SKKBHudShiftCardMotion::Sample(TOptional<float>(), Tuning).bShown);
		TestFalse(TEXT("negative age"), At(-0.1f).bShown);
	});

	It("ends the end card before the flow moves to the ending view", [this]()
	{
		const float CardEndS = GetDefault<USKKBHudWidget>()->GetShiftEndDelayS() + Tuning.GetTotalS();
		TestTrue(TEXT("EndingViewDelayS covers the end card"), GetDefault<USKKBGameRoundSettings>()->EndingViewDelayS >= CardEndS);
	});

	It("formats the date and time of the card", [this]()
	{
		const FDateTime Time(2026, 11, 27, 5, 56, 30);
		TestEqual(TEXT("date"), SKKBHudShiftCardMotion::FormatDate(Time), FString(TEXT("FRI NOV 27")));
		TestEqual(TEXT("time"), SKKBHudShiftCardMotion::FormatTime(Time), FString(TEXT("05:56 JST")));
		TestEqual(TEXT("two digit day"), SKKBHudShiftCardMotion::FormatDate(FDateTime(2026, 12, 3)), FString(TEXT("THU DEC 03")));
	});

	It("formats the duration as mm:ss", [this]()
	{
		TestEqual(TEXT("180"), SKKBHudShiftCardMotion::FormatDuration(180.f), FString(TEXT("03:00")));
		TestEqual(TEXT("65"), SKKBHudShiftCardMotion::FormatDuration(65.f), FString(TEXT("01:05")));
		TestEqual(TEXT("rounded up"), SKKBHudShiftCardMotion::FormatDuration(59.2f), FString(TEXT("01:00")));
	});
}

BEGIN_DEFINE_SPEC(FSKKBHudShiftCardWidgetSpec, "SKKB.Hud.ShiftCard.Widget",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBHudShiftCardWidgetSpec)

void FSKKBHudShiftCardWidgetSpec::Define()
{
	It("collapses without an age and from the motion's total on, and shows between", [this]()
	{
		USKKBHudShiftCardWidgetTestDouble* Card = NewObject<USKKBHudShiftCardWidgetTestDouble>(GetTransientPackage());
		Card->Apply(TOptional<float>(), 60.f);
		TestEqual(TEXT("no age"), Card->GetVisibility(), ESlateVisibility::Collapsed);
		Card->Apply(1.f, 60.f);
		TestEqual(TEXT("shown"), Card->GetVisibility(), ESlateVisibility::HitTestInvisible);
		Card->Apply(Card->Motion.GetTotalS(), 60.f);
		TestEqual(TEXT("at the total"), Card->GetVisibility(), ESlateVisibility::Collapsed);
	});

	It("gives the guide the footer's scale and opacity during the pop and the fade", [this]()
	{
		USKKBHudShiftCardWidgetTestDouble* Card = NewObject<USKKBHudShiftCardWidgetTestDouble>(GetTransientPackage());
		UWidget* Footer = NewObject<USpacer>(GetTransientPackage());
		UWidget* Guide = NewObject<USpacer>(GetTransientPackage());
		Card->SetFooterAndGuide(Footer, Guide);
		for (const float AgeS : { 0.55f, 0.62f, 3.f, 5.125f })
		{
			Card->Apply(AgeS, 60.f);
			TestEqual(*FString::Printf(TEXT("scale at %.3f"), AgeS), Guide->GetRenderTransform().Scale.X, Footer->GetRenderTransform().Scale.X);
			TestEqual(*FString::Printf(TEXT("opacity at %.3f"), AgeS), Guide->GetRenderOpacity(), Footer->GetRenderOpacity());
		}
		Card->Apply(0.55f, 60.f);
		TestTrue(TEXT("the pop scales above 1"), Guide->GetRenderTransform().Scale.X > 1.f);
		Card->Apply(5.125f, 60.f);
		TestEqual(TEXT("half opacity in the fade"), Guide->GetRenderOpacity(), 0.5f, 1e-3f);
	});

	It("shows the guide on a Start card and collapses it on an End card", [this]()
	{
		USKKBHudShiftCardWidgetTestDouble* Start = NewObject<USKKBHudShiftCardWidgetTestDouble>(GetTransientPackage());
		UWidget* StartGuide = NewObject<USpacer>(GetTransientPackage());
		Start->SetFooterAndGuide(nullptr, StartGuide);
		Start->RunPreConstruct();
		TestEqual(TEXT("start"), StartGuide->GetVisibility(), ESlateVisibility::HitTestInvisible);

		USKKBHudShiftCardWidgetTestDouble* End = NewObject<USKKBHudShiftCardWidgetTestDouble>(GetTransientPackage());
		End->Kind = ESKKBHudShiftKind::End;
		UWidget* EndGuide = NewObject<USpacer>(GetTransientPackage());
		End->SetFooterAndGuide(nullptr, EndGuide);
		End->RunPreConstruct();
		TestEqual(TEXT("end"), EndGuide->GetVisibility(), ESlateVisibility::Collapsed);
	});

	It("works on a card without a guide", [this]()
	{
		USKKBHudShiftCardWidgetTestDouble* Card = NewObject<USKKBHudShiftCardWidgetTestDouble>(GetTransientPackage());
		Card->RunPreConstruct();
		Card->Apply(1.f, 60.f);
		TestEqual(TEXT("shown"), Card->GetVisibility(), ESlateVisibility::HitTestInvisible);
	});
}

#endif

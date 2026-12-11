#include "Misc/AutomationTest.h"
#include "UI/HudState.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FHudBannerStateSpec, "FlightHUD.Hud.Banner",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	FHudBannerState Banner;

	void ShowAt(EHudBannerKind Kind, float Age)
	{
		Banner = FHudBannerState();
		Banner.Show(Kind);
		Banner.Update(Age);
	}

END_DEFINE_SPEC(FHudBannerStateSpec)

void FHudBannerStateSpec::Define()
{
	It("starts large and invisible, then fades in with an ease-in over the slam", [this]()
	{
		ShowAt(EHudBannerKind::Delivery, 0.f);
		TestTrue(TEXT("shown"), Banner.Kind.IsSet() && *Banner.Kind == EHudBannerKind::Delivery);
		TestEqual(TEXT("scale at the start"), Banner.Scale(), 3.f, 0.001f);
		TestEqual(TEXT("opacity at the start"), Banner.Opacity(), 0.f, 0.001f);

		ShowAt(EHudBannerKind::Delivery, 0.1f);
		TestEqual(TEXT("a quarter visible halfway through the slam"), Banner.Opacity(), 0.25f, 0.001f);
	});

	It("holds large through the first half of the slam, then lands solid at scale 1", [this]()
	{
		ShowAt(EHudBannerKind::Delivery, 0.1f);
		TestEqual(TEXT("ease-in cubic at half the slam"), Banner.Scale(), 2.75f, 0.001f);

		ShowAt(EHudBannerKind::Delivery, 0.2f);
		TestEqual(TEXT("landed"), Banner.Scale(), 1.f, 0.001f);
		TestEqual(TEXT("fully visible"), Banner.Opacity(), 1.f, 0.001f);
	});

	It("slams the pickup from smaller and the perfect delivery from larger than the delivery", [this]()
	{
		ShowAt(EHudBannerKind::Pickup, 0.f);
		TestEqual(TEXT("pickup start scale"), Banner.Scale(), 2.f, 0.001f);
		ShowAt(EHudBannerKind::PerfectDelivery, 0.f);
		TestEqual(TEXT("perfect delivery start scale"), Banner.Scale(), 3.5f, 0.001f);
	});

	It("slams the time limit pickup like the pickup", [this]()
	{
		ShowAt(EHudBannerKind::TimeLimitPickup, 0.f);
		TestEqual(TEXT("time limit pickup start scale"), Banner.Scale(), 2.f, 0.001f);
		ShowAt(EHudBannerKind::TimeLimitPickup, 0.21f);
		TestTrue(TEXT("it lands without a shake"), Banner.ShakeOffset().IsNearlyZero());
	});

	It("trails larger, fainter copies during the slam and drops them on landing", [this]()
	{
		ShowAt(EHudBannerKind::Delivery, 0.1f);
		TestTrue(TEXT("the nearest copy is larger than the title"), Banner.TrailScale(1) > Banner.Scale());
		TestTrue(TEXT("a further copy is larger still"), Banner.TrailScale(3) > Banner.TrailScale(1));
		TestEqual(TEXT("nearest copy: 0.3 of the title's opacity"), Banner.TrailOpacity(1), 0.075f, 0.001f);
		TestEqual(TEXT("furthest copy: 0.1 of the title's opacity"), Banner.TrailOpacity(3), 0.025f, 0.001f);
		TestEqual(TEXT("no copy past TrailCount"), Banner.TrailOpacity(4), 0.f, 0.001f);

		ShowAt(EHudBannerKind::Delivery, 0.2f);
		TestEqual(TEXT("no trail once landed"), Banner.TrailOpacity(1), 0.f, 0.001f);
	});

	It("shakes only for its steps after the landing, within the kind's amplitude", [this]()
	{
		ShowAt(EHudBannerKind::Delivery, 0.15f);
		TestTrue(TEXT("still during the slam"), Banner.ShakeOffset().IsNearlyZero());

		ShowAt(EHudBannerKind::Delivery, 0.21f);
		const FVector2f Offset = Banner.ShakeOffset();
		TestFalse(TEXT("shakes right after the landing"), Offset.IsNearlyZero());
		TestTrue(TEXT("within the delivery amplitude"), FMath::Abs(Offset.X) <= 4.f && FMath::Abs(Offset.Y) <= 4.f);

		ShowAt(EHudBannerKind::Delivery, 0.4f);
		TestTrue(TEXT("still after four steps at 24 per second"), Banner.ShakeOffset().IsNearlyZero());

		ShowAt(EHudBannerKind::Pickup, 0.21f);
		TestTrue(TEXT("a pickup lands without a shake"), Banner.ShakeOffset().IsNearlyZero());
	});

	It("holds, fades out, then ends after 1.5 seconds", [this]()
	{
		ShowAt(EHudBannerKind::PerfectDelivery, 1.1f);
		TestEqual(TEXT("holds at full opacity"), Banner.Opacity(), 1.f, 0.001f);

		ShowAt(EHudBannerKind::PerfectDelivery, 1.35f);
		TestTrue(TEXT("fading"), Banner.Opacity() > 0.f && Banner.Opacity() < 1.f);

		ShowAt(EHudBannerKind::PerfectDelivery, 1.51f);
		TestFalse(TEXT("ended"), Banner.Kind.IsSet());
		TestEqual(TEXT("invisible once ended"), Banner.Opacity(), 0.f, 0.001f);
	});

	It("restarts with a new banner shown over the current one", [this]()
	{
		ShowAt(EHudBannerKind::Pickup, 1.f);
		Banner.Show(EHudBannerKind::Delivery);
		TestTrue(TEXT("the new kind"), Banner.Kind.IsSet() && *Banner.Kind == EHudBannerKind::Delivery);
		TestEqual(TEXT("from the start"), Banner.Scale(), 3.f, 0.001f);
	});

	It("carries the request's word, and none for a request without one", [this]()
	{
		Banner.Show(FHudBannerRequest(EHudBannerKind::RuleFailedDelivery, FText::FromString(TEXT("Late"))));
		TestEqual(TEXT("the request's word"), Banner.Text.ToString(), FString(TEXT("Late")));
		TestTrue(TEXT("the style is still the kind's"), *Banner.Kind == EHudBannerKind::RuleFailedDelivery);

		Banner.Show(EHudBannerKind::Delivery);
		TestTrue(TEXT("the next banner does not keep the old word"), Banner.Text.IsEmpty());
	});

	It("slams by the kind alone, whatever the word", [this]()
	{
		Banner.Show(FHudBannerRequest(EHudBannerKind::Pickup, FText::FromString(TEXT("Any"))));
		TestEqual(TEXT("pickup start scale"), Banner.Scale(), 2.f, 0.001f);
	});

	It("shows nothing after a reset", [this]()
	{
		Banner.Show(FHudBannerRequest(EHudBannerKind::Delivery, FText::FromString(TEXT("Word"))));
		Banner.Update(1.f);
		Banner.Reset();
		TestTrue(TEXT("no word"), Banner.Text.IsEmpty());
		TestFalse(TEXT("cleared"), Banner.Kind.IsSet());
		TestEqual(TEXT("invisible"), Banner.Opacity(), 0.f, 0.001f);
	});
}

#endif

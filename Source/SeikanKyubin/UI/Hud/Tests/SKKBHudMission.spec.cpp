#include "Misc/AutomationTest.h"

#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/NoContactRule.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "UI/Hud/SKKBHudMissionFrame.h"
#include "UI/Hud/SKKBHudMissionMotion.h"
#include "UI/Hud/SKKBHudOrderFrame.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudMissionFrameSpec, "SKKB.Hud.Mission.Frame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float WarnFraction = 0.3f;

	TArray<TStrongObjectPtr<UObject>> Keep;

	/** A carried order; Rule is the cargo's rule template, null for cargo without one. */
	UDeliveryOrder* MakeOrder(UCargoRule* Rule, EOrderObjective Objective = EOrderObjective::None, float TargetSpeedMs = 0.f)
	{
		UCargoTypeDefinition* Cargo = NewObject<UCargoTypeDefinition>(GetTransientPackage());
		Keep.Emplace(Cargo);
		if (Rule)
		{
			Keep.Emplace(Rule);
			Cargo->RuleTemplate = Rule;
		}
		FDeliveryPlaceRef Place;
		Place.SystemId = TEXT("DA_Test");
		Place.PlanetId = TEXT("Planet_A");
		FDeliveryDestination Destination;
		Destination.Place = Place;
		UDeliveryOrder* Order = NewObject<UDeliveryOrder>(GetTransientPackage());
		Keep.Emplace(Order);
		Order->Initialize(FOrderId{ 1 }, Cargo, Place, Destination, Objective, TargetSpeedMs);
		Order->TryPickUp();
		if (Order->GetRule())
		{
			Order->GetRule()->Begin();
		}
		return Order;
	}

	UDeliveryOrder* MakeTimeLimitOrder(float LimitSeconds = 30.f)
	{
		UTimeLimitRule* Rule = NewObject<UTimeLimitRule>(GetTransientPackage());
		Rule->LimitSeconds = LimitSeconds;
		Rule->ArmDelaySeconds = 3.f;
		return MakeOrder(Rule);
	}

	UDeliveryOrder* MakeMinSpeedOrder()
	{
		UMinSpeedRule* Rule = NewObject<UMinSpeedRule>(GetTransientPackage());
		Rule->MinSpeedMs = 75.f;
		Rule->ArmDelaySeconds = 3.f;
		Rule->GraceSeconds = 5.f;
		return MakeOrder(Rule);
	}

END_DEFINE_SPEC(FSKKBHudMissionFrameSpec)

void FSKKBHudMissionFrameSpec::Define()
{
	AfterEach([this]()
	{
		Keep.Reset();
	});

	It("hides the bar without an order, for a plain order and for cargo with neither a rule nor an objective", [this]()
	{
		TestFalse(TEXT("no order"), SKKBHudMission::Build(nullptr, WarnFraction).bVisible);
		TestFalse(TEXT("plain order"), SKKBHudMission::Build(MakeOrder(nullptr), WarnFraction).bVisible);
	});

	It("shows the bar for a rule alone and for an objective alone", [this]()
	{
		TestTrue(TEXT("rule"), SKKBHudMission::Build(MakeMinSpeedOrder(), WarnFraction).bVisible);
		TestTrue(TEXT("objective"), SKKBHudMission::Build(MakeOrder(nullptr, EOrderObjective::MaxSpeed, 100.f), WarnFraction).bVisible);
	});

	It("keeps a time limit's condition at its share of the limit left", [this]()
	{
		UDeliveryOrder* Order = MakeTimeLimitOrder();
		TestEqual(TEXT("arming"), SKKBHudMission::Build(Order, WarnFraction).Condition01, 1.f);
		Order->GetRule()->Sample(0.f, 13.f);
		const FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("20 of 30 s"), Frame.Condition01, 20.f / 30.f, 1e-4f);
		TestFalse(TEXT("no warn above the fraction"), Frame.bWarn);
		TestFalse(TEXT("not failed"), Frame.bFailed);
	});

	It("warns under the time limit's warning fraction and fails at zero", [this]()
	{
		UDeliveryOrder* Order = MakeTimeLimitOrder();
		Order->GetRule()->Sample(0.f, 3.f + 21.f);
		FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("9 of 30 s"), Frame.Condition01, 0.3f, 1e-4f);
		TestFalse(TEXT("exactly at the fraction"), Frame.bWarn);
		Order->GetRule()->Sample(0.f, 1.f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestTrue(TEXT("under the fraction"), Frame.bWarn);
		TestFalse(TEXT("a wider fraction"), SKKBHudMission::Build(MakeTimeLimitOrder(), 0.2f).bWarn);
		Order->GetRule()->Sample(0.f, 10.f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestTrue(TEXT("failed"), Frame.bFailed);
		TestEqual(TEXT("empty"), Frame.Condition01, 0.f);
	});

	It("keeps a min speed condition full while arming and over the threshold", [this]()
	{
		UDeliveryOrder* Order = MakeMinSpeedOrder();
		FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("arming"), Frame.Condition01, 1.f);
		TestFalse(TEXT("arming does not warn"), Frame.bWarn);
		Order->GetRule()->Sample(100.f, 3.1f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("over"), Frame.Condition01, 1.f);
		TestFalse(TEXT("over does not warn"), Frame.bWarn);
	});

	It("drains a min speed condition by its grace while under the threshold, and warns", [this]()
	{
		UDeliveryOrder* Order = MakeMinSpeedOrder();
		Order->GetRule()->Sample(10.f, 3.1f);
		Order->GetRule()->Sample(10.f, 2.f);
		FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("3 of 5 s"), Frame.Condition01, 0.6f, 1e-4f);
		TestTrue(TEXT("warn"), Frame.bWarn);
		TestFalse(TEXT("not failed"), Frame.bFailed);
		Order->GetRule()->Sample(100.f, 0.1f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("back over"), Frame.Condition01, 1.f);
		TestFalse(TEXT("warn ends"), Frame.bWarn);
	});

	It("fails a min speed condition when the grace runs out", [this]()
	{
		UDeliveryOrder* Order = MakeMinSpeedOrder();
		Order->GetRule()->Sample(10.f, 3.1f);
		Order->GetRule()->Sample(10.f, 5.f);
		const FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestTrue(TEXT("failed"), Frame.bFailed);
		TestEqual(TEXT("empty"), Frame.Condition01, 0.f);
	});

	It("keeps a text only rule and an objective without a rule at full", [this]()
	{
		UDeliveryOrder* TextOnly = MakeOrder(NewObject<UNoContactRule>(GetTransientPackage()));
		FSKKBHudMissionFrame Frame = SKKBHudMission::Build(TextOnly, WarnFraction);
		TestTrue(TEXT("shown"), Frame.bVisible);
		TestEqual(TEXT("text only"), Frame.Condition01, 1.f);
		TestTrue(TEXT("has a rule"), Frame.bHasRule);
		Frame = SKKBHudMission::Build(MakeOrder(nullptr, EOrderObjective::MaxSpeed, 100.f), WarnFraction);
		TestEqual(TEXT("no rule"), Frame.Condition01, 1.f);
		TestFalse(TEXT("no rule: no docked text"), Frame.bHasRule);
	});

	It("shares the ORDER ticket's condition text", [this]()
	{
		UDeliveryOrder* Order = MakeMinSpeedOrder();
		TestEqual(TEXT("rule"), SKKBHudMission::Build(Order, WarnFraction).ConditionText.ToString(), SKKBHudOrder::ConditionText(*Order).ToString());
		TestTrue(TEXT("a rule has a title"), SKKBHudOrder::ConditionText(*Order).ToString() != TEXT("—"));
		TestEqual(TEXT("no rule"), SKKBHudOrder::ConditionText(*MakeOrder(nullptr, EOrderObjective::MaxSpeed, 100.f)).ToString(), FString(TEXT("—")));
	});

	It("reads the cargo's colour", [this]()
	{
		UDeliveryOrder* Order = MakeMinSpeedOrder();
		const_cast<UCargoTypeDefinition*>(Order->GetCargoType())->HudColour = FLinearColor(0.1f, 0.2f, 0.3f);
		const FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestTrue(TEXT("colour"), Frame.CargoColour.Equals(FLinearColor(0.1f, 0.2f, 0.3f)));
		TestFalse(TEXT("no icon"), Frame.CargoIcon.IsValid());
	});

	It("follows a max speed objective by the record and clamps it", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(nullptr, EOrderObjective::MaxSpeed, 100.f);
		FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestTrue(TEXT("has rank"), Frame.HasRank());
		TestEqual(TEXT("start"), Frame.Rank01, 0.f);
		Order->SampleMaxSpeed(50.f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("half"), Frame.Rank01, 0.5f);
		TestFalse(TEXT("not reached"), Frame.bRankReached);
		Order->SampleMaxSpeed(160.f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("clamped"), Frame.Rank01, 1.f);
		TestTrue(TEXT("reached"), Frame.bRankReached);
	});

	It("follows an average speed objective by the average", [this]()
	{
		UDeliveryOrder* Order = MakeOrder(nullptr, EOrderObjective::AverageSpeed, 80.f);
		Order->SampleAverageSpeed(40.f, 2.f);
		FSKKBHudMissionFrame Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestEqual(TEXT("half"), Frame.Rank01, 0.5f);
		Order->SampleAverageSpeed(120.f, 2.f);
		Frame = SKKBHudMission::Build(Order, WarnFraction);
		TestTrue(TEXT("reached at the target"), Frame.bRankReached);
		TestEqual(TEXT("full"), Frame.Rank01, 1.f);
	});

	It("holds a shooting gate objective at zero until it is achieved", [this]()
	{
		const FSKKBHudMissionFrame Frame = SKKBHudMission::Build(MakeOrder(nullptr, EOrderObjective::ShootingGate), WarnFraction);
		TestTrue(TEXT("has rank"), Frame.HasRank());
		TestEqual(TEXT("carried"), Frame.Rank01, 0.f);
		TestFalse(TEXT("not reached"), Frame.bRankReached);
	});

	It("has no rank side without an objective", [this]()
	{
		const FSKKBHudMissionFrame Frame = SKKBHudMission::Build(MakeMinSpeedOrder(), WarnFraction);
		TestFalse(TEXT("no rank"), Frame.HasRank());
		TestEqual(TEXT("no progress"), Frame.Rank01, 0.f);
	});

	It("prints the target as the delivery text does: the m/s value floored", [this]()
	{
		TestEqual(TEXT("target"), SKKBHudMission::Build(MakeOrder(nullptr, EOrderObjective::MaxSpeed, 110.7f), WarnFraction).TargetSpeed, 110);
	});

	It("places rank i of N at (i + 1) / N of the right half", [this]()
	{
		TestEqual(TEXT("1 of 1"), SKKBHudMission::RankPosition01(0, 1), 1.f);
		TestEqual(TEXT("1 of 2"), SKKBHudMission::RankPosition01(0, 2), 0.5f);
		TestEqual(TEXT("2 of 2"), SKKBHudMission::RankPosition01(1, 2), 1.f);
		TestEqual(TEXT("1 of 3"), SKKBHudMission::RankPosition01(0, 3), 1.f / 3.f);
		TestEqual(TEXT("2 of 3"), SKKBHudMission::RankPosition01(1, 3), 2.f / 3.f);
		TestEqual(TEXT("3 of 3"), SKKBHudMission::RankPosition01(2, 3), 1.f);
	});

	It("words the hint per objective with the target", [this]()
	{
		const FSKKBHudMissionHintFormats Formats;
		TestEqual(TEXT("max"), SKKBHudMission::HintText(EOrderObjective::MaxSpeed, Formats, 110).ToString(), FString(TEXT("110km/hに到達しよう！")));
		TestEqual(TEXT("average"), SKKBHudMission::HintText(EOrderObjective::AverageSpeed, Formats, 95).ToString(), FString(TEXT("平均95km/hで届けよう！")));
		TestEqual(TEXT("gate"), SKKBHudMission::HintText(EOrderObjective::ShootingGate, Formats, 0).ToString(), FString(TEXT("ゲート射出で届けよう！")));
		TestTrue(TEXT("none"), SKKBHudMission::HintText(EOrderObjective::None, Formats, 0).IsEmpty());
		TestEqual(TEXT("no grouping"), SKKBHudMission::HintText(EOrderObjective::MaxSpeed, Formats, 1200).ToString(), FString(TEXT("1200km/hに到達しよう！")));
	});

	It("counts the ranks reached", [this]()
	{
		TestEqual(TEXT("none of 3"), SKKBHudMission::ReachedRanks(0.3f, false, 3), 0);
		TestEqual(TEXT("one of 3"), SKKBHudMission::ReachedRanks(0.34f, false, 3), 1);
		TestEqual(TEXT("two of 3"), SKKBHudMission::ReachedRanks(0.7f, false, 3), 2);
		TestEqual(TEXT("all when reached"), SKKBHudMission::ReachedRanks(0.5f, true, 3), 3);
		TestEqual(TEXT("one rank, short"), SKKBHudMission::ReachedRanks(0.99f, false, 1), 0);
		TestEqual(TEXT("one rank, reached"), SKKBHudMission::ReachedRanks(1.f, true, 1), 1);
	});

	It("rides the markers on the fills' ends and keeps them 40 apart", [this]()
	{
		SKKBHudMission::FMarkerCentres Centres = SKKBHudMission::MarkerCentres(1.f, 0.f, true);
		TestEqual(TEXT("cargo at the left end"), Centres.CargoX, 8.f);
		TestEqual(TEXT("rank at the middle"), Centres.RankX, 320.f);
		Centres = SKKBHudMission::MarkerCentres(0.f, 0.f, true);
		TestEqual(TEXT("cargo pushed left"), Centres.CargoX, 300.f);
		TestEqual(TEXT("rank pushed right"), Centres.RankX, 340.f);
		Centres = SKKBHudMission::MarkerCentres(0.5f, 0.5f, true);
		TestEqual(TEXT("cargo"), Centres.CargoX, 164.f);
		TestEqual(TEXT("rank"), Centres.RankX, 476.f);
		Centres = SKKBHudMission::MarkerCentres(0.f, 0.f, false);
		TestEqual(TEXT("no rank side: no push"), Centres.CargoX, 320.f);
	});
}

BEGIN_DEFINE_SPEC(FSKKBHudMissionFadeSpec, "SKKB.Hud.Mission.Fade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBHudMissionFadeSpec)

void FSKKBHudMissionFadeSpec::Define()
{
	It("fades in over 180 ms, eased out", [this]()
	{
		FSKKBHudMissionFade Fade;
		TestEqual(TEXT("start"), Fade.Advance(true, 0.f), 0.f);
		TestEqual(TEXT("half"), Fade.Advance(true, 0.09f), 0.875f, 1e-4f);
		TestEqual(TEXT("full"), Fade.Advance(true, 0.09f), 1.f, 1e-4f);
	});

	It("stays hidden without an order", [this]()
	{
		FSKKBHudMissionFade Fade;
		TestEqual(TEXT("hidden"), Fade.Advance(false, 0.5f), 0.f);
	});

	It("fades out linearly over 160 ms from the delivery", [this]()
	{
		FSKKBHudMissionFade Fade;
		Fade.Advance(true, 1.f);
		TestEqual(TEXT("half out"), Fade.Advance(false, 0.08f), 0.5f, 1e-4f);
		TestEqual(TEXT("gone"), Fade.Advance(false, 0.08f), 0.f, 1e-4f);
		TestEqual(TEXT("and stays"), Fade.Advance(false, 1.f), 0.f);
	});

	It("fades in again after it went", [this]()
	{
		FSKKBHudMissionFade Fade;
		Fade.Advance(true, 1.f);
		Fade.Advance(false, 1.f);
		TestEqual(TEXT("start"), Fade.Advance(true, 0.f), 0.f);
		TestEqual(TEXT("half"), Fade.Advance(true, 0.09f), 0.875f, 1e-4f);
	});
}

#endif

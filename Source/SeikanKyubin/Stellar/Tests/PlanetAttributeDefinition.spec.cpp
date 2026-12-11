#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "Stellar/PlanetAttributeDefinition.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FPlanetAttributesSpec, "SKKB.Stellar.PlanetAttributes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
	TStrongObjectPtr<UStellarSystemDefinition> System;
	TStrongObjectPtr<UPlanetAttributeDefinition> Attributes;
	FName FirstPlanetId;
	FName SecondPlanetId;

	EDataValidationResult Validate(int32& ErrorCount) const
	{
		FDataValidationContext Context;
		const EDataValidationResult Result = Attributes->IsDataValid(Context);
		ErrorCount = Context.GetNumErrors();
		return Result;
	}
END_DEFINE_SPEC(FPlanetAttributesSpec)

void FPlanetAttributesSpec::Define()
{
	BeforeEach([this]()
	{
		System.Reset(NewObject<UStellarSystemDefinition>());
		System->Planets.SetNum(2);
		System->AssignMissingIds();
		FirstPlanetId = System->Planets[0].PlanetId;
		SecondPlanetId = System->Planets[1].PlanetId;

		Attributes.Reset(NewObject<UPlanetAttributeDefinition>());
		Attributes->System = System.Get();
		FPlanetAttributes& Row = Attributes->Planets.AddDefaulted_GetRef();
		Row.PlanetId = FirstPlanetId;
		Row.Colour = EPlanetColour::Blue;
		Row.SatisfactionTarget = 7;
		Row.RewardType = EPlanetRewardType::Unlock;
	});

	AfterEach([this]()
	{
		Attributes.Reset();
		System.Reset();
	});

	It("finds the row of a known id and nothing for an unknown id", [this]()
	{
		const FPlanetAttributes* Row = Attributes->FindAttributes(FirstPlanetId);
		if (!TestNotNull(TEXT("known id"), Row)) return;
		TestEqual(TEXT("colour"), Row->Colour, EPlanetColour::Blue);
		TestEqual(TEXT("target"), Row->SatisfactionTarget, 7);
		TestEqual(TEXT("reward"), Row->RewardType, EPlanetRewardType::Unlock);
		TestNull(TEXT("planet without a row"), Attributes->FindAttributes(SecondPlanetId));
		TestNull(TEXT("unknown id"), Attributes->FindAttributes(FName(TEXT("nowhere"))));
	});

	It("lists the planet ids of the system, none without a system", [this]()
	{
		TestEqual(TEXT("ids"), Attributes->GetPlanetIdOptions(), TArray<FName>({FirstPlanetId, SecondPlanetId}));
		Attributes->System = nullptr;
		TestTrue(TEXT("no system, no options"), Attributes->GetPlanetIdOptions().IsEmpty());
	});

	It("starts a row with the specified defaults", [this]()
	{
		const FPlanetAttributes Row;
		TestTrue(TEXT("no planet"), Row.PlanetId.IsNone());
		TestEqual(TEXT("colour"), Row.Colour, EPlanetColour::Red);
		TestEqual(TEXT("target"), Row.SatisfactionTarget, 10);
		TestEqual(TEXT("reward"), Row.RewardType, EPlanetRewardType::Upgrade);
	});

	Describe("IsDataValid", [this]()
	{
		It("passes a good asset", [this]()
		{
			int32 ErrorCount = 0;
			TestEqual(TEXT("result"), Validate(ErrorCount), EDataValidationResult::Valid);
			TestEqual(TEXT("errors"), ErrorCount, 0);
		});

		It("warns, without failing, for each planet of the system that has no row", [this]()
		{
			FDataValidationContext Context;
			TestEqual(TEXT("result"), Attributes->IsDataValid(Context), EDataValidationResult::Valid);
			TestEqual(TEXT("errors"), Context.GetNumErrors(), 0);
			if (!TestEqual(TEXT("warnings: the second planet has no row"), Context.GetNumWarnings(), 1)) return;
			TestTrue(TEXT("the warning names the planet"), Context.GetIssues()[0].Message.ToString().Contains(SecondPlanetId.ToString()));

			FPlanetAttributes& Row = Attributes->Planets.AddDefaulted_GetRef();
			Row.PlanetId = SecondPlanetId;
			Row.Colour = EPlanetColour::Red;
			FDataValidationContext Complete;
			Attributes->IsDataValid(Complete);
			TestEqual(TEXT("no warning once every planet has a row"), Complete.GetNumWarnings(), 0);
		});

		It("fails without a system", [this]()
		{
			Attributes->System = nullptr;
			int32 ErrorCount = 0;
			TestEqual(TEXT("result"), Validate(ErrorCount), EDataValidationResult::Invalid);
			TestEqual(TEXT("errors"), ErrorCount, 1);
		});

		It("fails for a planet id that is not in the system", [this]()
		{
			Attributes->Planets[0].PlanetId = FName(TEXT("nowhere"));
			int32 ErrorCount = 0;
			TestEqual(TEXT("result"), Validate(ErrorCount), EDataValidationResult::Invalid);
			TestEqual(TEXT("errors"), ErrorCount, 1);
		});

		It("fails for a row without a colour", [this]()
		{
			Attributes->Planets[0].Colour = EPlanetColour::None;
			int32 ErrorCount = 0;
			TestEqual(TEXT("result"), Validate(ErrorCount), EDataValidationResult::Invalid);
			TestEqual(TEXT("errors"), ErrorCount, 1);
		});

		It("fails for a planet id used twice", [this]()
		{
			Attributes->Planets.AddDefaulted_GetRef().PlanetId = FirstPlanetId;
			int32 ErrorCount = 0;
			TestEqual(TEXT("result"), Validate(ErrorCount), EDataValidationResult::Invalid);
			TestEqual(TEXT("errors"), ErrorCount, 1);
		});
	});

	Describe("the debug text", [this]()
	{
		It("labels each colour with its letter and the target", [this]()
		{
			TestEqual(TEXT("red"), PlanetAttributeDebug::Label(EPlanetColour::Red, 3, 7), TEXT("R 3/7"));
			TestEqual(TEXT("green"), PlanetAttributeDebug::Label(EPlanetColour::Green, 0, 7), TEXT("G 0/7"));
			TestEqual(TEXT("blue"), PlanetAttributeDebug::Label(EPlanetColour::Blue, 7, 7), TEXT("B 7/7"));
			TestEqual(TEXT("none"), PlanetAttributeDebug::Label(EPlanetColour::None, 0, 7), TEXT("? 0/7"));
		});

		It("measures the text range from the planet surface, not its centre", [this]()
		{
			const FVector Centre(1000.0, 0.0, 0.0);
			const double BodyRadiusCm = 50000.0;
			const double RangeM = 150.0;
			const double SurfaceDistanceCm = RangeM * 100.0;
			const FVector AtSurface = Centre - FVector(BodyRadiusCm, 0.0, 0.0);
			TestTrue(TEXT("at the surface"), PlanetAttributeDebug::IsWithinTextRange(AtSurface, Centre, BodyRadiusCm, RangeM));
			TestTrue(TEXT("just inside"), PlanetAttributeDebug::IsWithinTextRange(AtSurface - FVector(SurfaceDistanceCm - 1.0, 0.0, 0.0), Centre, BodyRadiusCm, RangeM));
			TestFalse(TEXT("just outside"), PlanetAttributeDebug::IsWithinTextRange(AtSurface - FVector(SurfaceDistanceCm + 1.0, 0.0, 0.0), Centre, BodyRadiusCm, RangeM));
		});
	});

	Describe("the system actor", [this]()
	{
		It("finds the attributes of a planet only when the asset has a row", [this]()
		{
			TStrongObjectPtr<AStellarSystemActor> Actor(NewObject<AStellarSystemActor>());
			TestNull(TEXT("no asset"), Actor->FindPlanetAttributes(FirstPlanetId));
			Actor->PlanetAttributes = Attributes.Get();
			TestNull(TEXT("no row"), Actor->FindPlanetAttributes(SecondPlanetId));
			const FPlanetAttributes* Row = Actor->FindPlanetAttributes(FirstPlanetId);
			if (!TestNotNull(TEXT("row"), Row)) return;
			TestEqual(TEXT("target"), Row->SatisfactionTarget, 7);
		});
	});
}

#endif

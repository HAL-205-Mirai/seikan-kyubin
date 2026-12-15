#include "Misc/AutomationTest.h"

#include "Algo/Reverse.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/TimeLimitRule.h"
#include "Delivery/Presentation/CountdownDialCargoEffect.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCountdownDialCargoEffectSpec, "SKKB.Delivery.CountdownDialCargoEffect",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float Limit = 30.f;

	UWorld* World = nullptr;
	UStaticMeshComponent* Body = nullptr;
	UCountdownDialCargoEffect* Effect = nullptr;
	UTimeLimitRule* Rule = nullptr;
	const FCarriedCargoEffectFrame Frame;
	FName CubeSlot;
	UNiagaraSystem* ExpiredSystem = nullptr;

	int32 CountChildrenOf(const UNiagaraSystem* System) const
	{
		int32 Count = 0;
		for (USceneComponent* Child : Body->GetAttachChildren())
		{
			const UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
			Count += (Niagara && Niagara->GetAsset() == System) ? 1 : 0;
		}
		return Count;
	}

	CountdownDial::FDisplay Running(float TimeLeftS, float LimitSeconds = Limit) const
	{
		return CountdownDial::Evaluate({ false, false, LimitSeconds, TimeLeftS, 0.f }, *Effect);
	}

	CountdownDial::FDisplay Failed(float AgeS) const
	{
		return CountdownDial::Evaluate({ false, true, Limit, 0.f, AgeS }, *Effect);
	}

	static float Luminance(const FLinearColor& Colour)
	{
		return 0.2126f * Colour.R + 0.7152f * Colour.G + 0.0722f * Colour.B;
	}

	static float Peak(const FLinearColor& Colour)
	{
		return 0.64f / Luminance(Colour);
	}

	/** The band colour at the given power, as the dial shows it. */
	static FLinearColor Scaled(const FLinearColor& Colour, float Power)
	{
		return FLinearColor(Colour.R * Power, Colour.G * Power, Colour.B * Power, 1.f);
	}

	void TestColour(const TCHAR* What, const FLinearColor& Actual, const FLinearColor& Expected)
	{
		TestTrue(What, Actual.Equals(Expected, 1e-4f));
	}

	void MakeBody(bool bDialOnThisSlot)
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		AActor* Carrier = World ? World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity) : nullptr;
		if (TestNotNull(TEXT("carrier"), Carrier))
		{
			Body = NewObject<UStaticMeshComponent>(Carrier);
			UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			Body->SetStaticMesh(Cube);
			Carrier->SetRootComponent(Body);
			Body->RegisterComponent();
			if (TestNotNull(TEXT("cube mesh"), Cube))
			{
				CubeSlot = Cube->GetStaticMaterials()[0].MaterialSlotName;
				(bDialOnThisSlot ? Effect->DialSlot : Effect->LightSlot) = CubeSlot;
			}
		}
	}

END_DEFINE_SPEC(FCountdownDialCargoEffectSpec)

void FCountdownDialCargoEffectSpec::Define()
{
	BeforeEach([this]()
	{
		Effect = NewObject<UCountdownDialCargoEffect>(GetTransientPackage());
		Rule = NewObject<UTimeLimitRule>(GetTransientPackage());
		Rule->LimitSeconds = 20.f;
		Rule->ArmDelaySeconds = 3.f;
		Rule->Begin();
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Body = nullptr;
		Effect = nullptr;
		Rule = nullptr;
		ExpiredSystem = nullptr;
	});

	Describe("Digits", [this]()
	{
		It("shows the limit while arming", [this]()
		{
			TestEqual(TEXT("digits"), CountdownDial::Evaluate({ true, false, 30.f, 30.f, 0.f }, *Effect).Digits, 30);
			TestEqual(TEXT("fractional limit"), CountdownDial::Evaluate({ true, false, 12.4f, 12.4f, 0.f }, *Effect).Digits, 13);
		});

		It("rounds the time left up to whole seconds", [this]()
		{
			TestEqual(TEXT("9.01"), Running(9.01f).Digits, 10);
			TestEqual(TEXT("9.0"), Running(9.f).Digits, 9);
			TestEqual(TEXT("0.01"), Running(0.01f).Digits, 1);
			TestEqual(TEXT("0"), Running(0.f).Digits, 0);
		});

		It("passes long limits through unclamped", [this]()
		{
			TestEqual(TEXT("99"), CountdownDial::Evaluate({ true, false, 99.f, 99.f, 0.f }, *Effect).Digits, 99);
			TestEqual(TEXT("100"), CountdownDial::Evaluate({ true, false, 100.f, 100.f, 0.f }, *Effect).Digits, 100);
			TestEqual(TEXT("1000"), CountdownDial::Evaluate({ true, false, 1000.f, 1000.f, 0.f }, *Effect).Digits, 1000);
		});

		It("is 0 once failed", [this]()
		{
			TestEqual(TEXT("digits"), Failed(0.f).Digits, 0);
		});
	});

	Describe("Colours", [this]()
	{
		It("is the ready colour at power 1 while arming", [this]()
		{
			const CountdownDial::FDisplay Display = CountdownDial::Evaluate({ true, false, 30.f, 30.f, 0.f }, *Effect);
			TestColour(TEXT("dial"), Display.DialColour, Scaled(Effect->ReadyColour, 1.f));
			TestColour(TEXT("lamp"), Display.LightColour, Scaled(Effect->ReadyColour, 1.f));
		});

		It("is the running colour above every band", [this]()
		{
			TestColour(TEXT("dial"), Running(20.f).DialColour, Scaled(Effect->RunningColour, 1.f));
			TestColour(TEXT("lamp"), Running(20.f).LightColour, Scaled(Effect->RunningColour, 1.f));
		});

		It("enters each band at its peak", [this]()
		{
			for (const FCountdownWarningBand& Band : Effect->WarningBands)
			{
				const CountdownDial::FDisplay Display = Running(Band.FromSeconds);
				TestColour(*FString::Printf(TEXT("dial %g"), Band.FromSeconds), Display.DialColour, Scaled(Band.Colour, Peak(Band.Colour)));
				TestColour(*FString::Printf(TEXT("lamp %g"), Band.FromSeconds), Display.LightColour, Scaled(Band.Colour, Peak(Band.Colour)));
			}
		});

		It("starts a short order in its band at phase 0", [this]()
		{
			const FCountdownWarningBand& Orange = Effect->WarningBands[0];
			TestColour(TEXT("12 s limit"), Running(12.f, 12.f).DialColour, Scaled(Orange.Colour, Peak(Orange.Colour)));
			const FCountdownWarningBand& Red = Effect->WarningBands[2];
			TestColour(TEXT("4 s limit"), Running(4.f, 4.f).DialColour, Scaled(Red.Colour, Peak(Red.Colour)));
		});

		It("measures a short order's phase from its limit", [this]()
		{
			const FCountdownWarningBand& Orange = Effect->WarningBands[0];
			TestColour(TEXT("half a period in"), Running(11.f, 12.f).DialColour, Scaled(Orange.Colour, Peak(Orange.Colour) * 0.2f));
		});
	});

	Describe("Pulse", [this]()
	{
		It("drops to a fifth of the peak at half a period", [this]()
		{
			const FCountdownWarningBand& Orange = Effect->WarningBands[0];
			TestColour(TEXT("15 s band"), Running(14.f).DialColour, Scaled(Orange.Colour, Peak(Orange.Colour) * 0.2f));
			const FCountdownWarningBand& Red = Effect->WarningBands[2];
			TestColour(TEXT("5 s band"), Running(4.75f).DialColour, Scaled(Red.Colour, Peak(Red.Colour) * 0.2f));
		});

		It("gives every band colour a luminance of 0.64 at phase 0", [this]()
		{
			for (const FCountdownWarningBand& Band : Effect->WarningBands)
			{
				TestEqual(*FString::Printf(TEXT("band %g"), Band.FromSeconds), Luminance(Running(Band.FromSeconds).DialColour), 0.64f, 1e-4f);
			}
		});

		It("does not depend on the order of the bands", [this]()
		{
			const CountdownDial::FDisplay InOrder = Running(8.3f);
			Algo::Reverse(Effect->WarningBands);
			const CountdownDial::FDisplay Reversed = Running(8.3f);
			TestColour(TEXT("dial"), Reversed.DialColour, InOrder.DialColour);
			TestColour(TEXT("lamp"), Reversed.LightColour, InOrder.LightColour);
		});

		It("shows black for a black band", [this]()
		{
			Effect->WarningBands[0].Colour = FLinearColor::Black;
			const CountdownDial::FDisplay Display = Running(14.f);
			// A comparison with NaN can pass under fast floating point; IsFinite reads the bits.
			TestTrue(TEXT("finite dial"), FMath::IsFinite(Display.DialColour.R));
			TestTrue(TEXT("finite lamp"), FMath::IsFinite(Display.LightColour.R));
			TestColour(TEXT("dial"), Display.DialColour, FLinearColor::Black);
			TestColour(TEXT("lamp"), Display.LightColour, FLinearColor::Black);
		});

		It("holds the peak when the period is 0", [this]()
		{
			Effect->WarningBands[0].PeriodSeconds = 0.f;
			const FCountdownWarningBand& Orange = Effect->WarningBands[0];
			TestColour(TEXT("dial"), Running(14.f).DialColour, Scaled(Orange.Colour, Peak(Orange.Colour)));
		});
	});

	Describe("Failed timeline", [this]()
	{
		It("starts bright and full", [this]()
		{
			const CountdownDial::FDisplay Display = Failed(0.f);
			TestColour(TEXT("dial"), Display.DialColour, Scaled(Effect->FailedColour, 2.8f));
			TestColour(TEXT("lamp"), Display.LightColour, Scaled(Effect->FailedColour, 1.f));
			TestEqual(TEXT("drain"), Display.Drain01, 0.f);
		});

		It("settles to power 1 at 0.1 s", [this]()
		{
			TestColour(TEXT("dial"), Failed(0.1f).DialColour, Scaled(Effect->FailedColour, 1.f));
		});

		It("is fully drained at 0.4 s", [this]()
		{
			TestEqual(TEXT("drain"), Failed(0.4f).Drain01, 1.f);
		});

		It("starts to breathe at 0.5 s", [this]()
		{
			const CountdownDial::FDisplay Display = Failed(0.5f);
			TestColour(TEXT("dial"), Display.DialColour, Scaled(Effect->FailedColour, 1.f));
			TestColour(TEXT("lamp"), Display.LightColour, Scaled(Effect->FailedColour, 0.f));
		});

		It("breathes fully at 1.5 s", [this]()
		{
			const CountdownDial::FDisplay Display = Failed(1.5f);
			TestColour(TEXT("dial"), Display.DialColour, Scaled(Effect->FailedColour, 2.05f));
			TestColour(TEXT("lamp"), Display.LightColour, Scaled(Effect->FailedColour, 0.31f));
		});

		It("repeats the breath every 2 s", [this]()
		{
			TestColour(TEXT("dial"), Failed(2.5f).DialColour, Failed(0.5f).DialColour);
			TestColour(TEXT("lamp"), Failed(2.5f).LightColour, Failed(0.5f).LightColour);
		});

		It("shows an empty dark dial", [this]()
		{
			const CountdownDial::FDisplay Display = Failed(1.f);
			TestEqual(TEXT("expired"), Display.Expired01, 1.f);
			TestEqual(TEXT("digit light"), Display.DigitLight, 0.86f);
			TestEqual(TEXT("digits"), Display.Digits, 0);
		});

		It("keeps the digit light and no drain before the failure", [this]()
		{
			const CountdownDial::FDisplay Display = Running(20.f);
			TestEqual(TEXT("digit light"), Display.DigitLight, 1.3f);
			TestEqual(TEXT("drain"), Display.Drain01, 0.f);
			TestEqual(TEXT("expired"), Display.Expired01, 0.f);
		});
	});

	Describe("effect on a body", [this]()
	{
		It("follows the rule from arming through the band to the failure", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			TestEqual(TEXT("arming digits"), Effect->GetDisplay().Digits, 20);
			TestColour(TEXT("arming colour"), Effect->GetDisplay().DialColour, Scaled(Effect->ReadyColour, 1.f));

			Rule->Sample(0.f, 3.f);
			Effect->Advance(3.f, Frame);
			TestColour(TEXT("running colour"), Effect->GetDisplay().DialColour, Scaled(Effect->RunningColour, 1.f));

			Rule->Sample(0.f, 6.f);
			Effect->Advance(6.f, Frame);
			TestEqual(TEXT("band digits"), Effect->GetDisplay().Digits, 14);
			const FCountdownWarningBand& Orange = Effect->WarningBands[0];
			TestColour(TEXT("band colour"), Effect->GetDisplay().DialColour, Scaled(Orange.Colour, Peak(Orange.Colour) * 0.2f));
			TestEqual(TEXT("not expired"), Effect->GetDisplay().Expired01, 0.f);

			Rule->Sample(0.f, 14.f);
			Effect->Advance(0.f, Frame);
			TestEqual(TEXT("failed digits"), Effect->GetDisplay().Digits, 0);
			TestEqual(TEXT("expired"), Effect->GetDisplay().Expired01, 1.f);
			TestEqual(TEXT("age 0 drain"), Effect->GetDisplay().Drain01, 0.f);

			Effect->Advance(0.25f, Frame);
			TestEqual(TEXT("age 0.25 drain"), Effect->GetDisplay().Drain01, FMath::SmoothStep(0.1f, 0.4f, 0.25f));
		});

		It("writes the digits and dial colour to the dial slot's material", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Rule->Sample(0.f, 3.f);
			Effect->Advance(0.f, Frame);
			const UMaterialInstanceDynamic* Dial = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0));
			if (TestNotNull(TEXT("dial material"), Dial))
			{
				float Digits = -1.f;
				TestTrue(TEXT("digits written"), Dial->GetScalarParameterValue(FHashedMaterialParameterInfo(CountdownDialFxParams::Digits), Digits, true));
				TestEqual(TEXT("digits"), Digits, 20.f);
				FLinearColor Colour = FLinearColor::Black;
				TestTrue(TEXT("colour written"), Dial->GetVectorParameterValue(FHashedMaterialParameterInfo(CountdownDialFxParams::DialColour), Colour, true));
				TestColour(TEXT("colour"), Colour, Effect->GetDisplay().DialColour);
			}
		});

		It("writes the lamp colour to the light slot's material", [this]()
		{
			MakeBody(false);
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, Rule);
			Rule->Sample(0.f, 9.f);
			Effect->Advance(0.f, Frame);
			const UMaterialInstanceDynamic* Light = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0));
			if (TestNotNull(TEXT("light material"), Light))
			{
				FLinearColor Colour = FLinearColor::Black;
				TestTrue(TEXT("colour written"), Light->GetVectorParameterValue(FHashedMaterialParameterInfo(CountdownDialFxParams::LightColour), Colour, true));
				TestColour(TEXT("colour"), Colour, Effect->GetDisplay().LightColour);
			}
		});

		It("adds no expired child while arming or running", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			ExpiredSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect->Expired = ExpiredSystem;
			Effect->Begin(*Body, Rule);
			Effect->Advance(0.f, Frame);
			TestEqual(TEXT("children while arming"), CountChildrenOf(ExpiredSystem), 0);

			Rule->Sample(0.f, 3.f);
			Effect->Advance(3.f, Frame);
			Rule->Sample(0.f, 6.f);
			Effect->Advance(6.f, Frame);
			TestEqual(TEXT("children while running"), CountChildrenOf(ExpiredSystem), 0);
		});

		It("plays the expired system on the box at the first failed frame", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			ExpiredSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect->Expired = ExpiredSystem;
			Effect->Begin(*Body, Rule);
			Rule->Sample(0.f, 3.f);
			Effect->Advance(3.f, Frame);
			Rule->Sample(0.f, 20.f);
			Effect->Advance(0.f, Frame);
			TestEqual(TEXT("children"), CountChildrenOf(ExpiredSystem), 1);
			for (USceneComponent* Child : Body->GetAttachChildren())
			{
				const UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Child);
				if (Niagara && Niagara->GetAsset() == ExpiredSystem)
				{
					TestEqual(TEXT("attached to"), Niagara->GetAttachParent(), static_cast<USceneComponent*>(Body));
					TestColour(TEXT("colour"), SKKBNiagaraTest::ColorParam(Niagara, CountdownDialFxParams::ExpiredColour), Effect->FailedColour);
				}
			}
		});

		It("plays the expired system for an item that is already failed", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			ExpiredSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect->Expired = ExpiredSystem;
			Rule->Sample(0.f, 3.f);
			Rule->Sample(0.f, 20.f);
			Effect->Begin(*Body, Rule);
			Effect->Advance(0.f, Frame);
			TestEqual(TEXT("children"), CountChildrenOf(ExpiredSystem), 1);
		});

		It("keeps a single expired child over further failed frames", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			ExpiredSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect->Expired = ExpiredSystem;
			Effect->Begin(*Body, Rule);
			Rule->Sample(0.f, 3.f);
			Effect->Advance(3.f, Frame);
			Rule->Sample(0.f, 20.f);
			Effect->Advance(0.f, Frame);
			Effect->Advance(0.5f, Frame);
			Effect->Advance(0.5f, Frame);
			TestEqual(TEXT("children"), CountChildrenOf(ExpiredSystem), 1);
		});

		It("adds no expired child without a system", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			ExpiredSystem = NewObject<UNiagaraSystem>(GetTransientPackage());
			Effect->Begin(*Body, Rule);
			Rule->Sample(0.f, 3.f);
			Effect->Advance(3.f, Frame);
			Rule->Sample(0.f, 20.f);
			Effect->Advance(0.f, Frame);
			TestEqual(TEXT("children"), CountChildrenOf(ExpiredSystem), 0);
			int32 NiagaraChildren = 0;
			for (USceneComponent* Child : Body->GetAttachChildren())
			{
				NiagaraChildren += Cast<UNiagaraComponent>(Child) ? 1 : 0;
			}
			TestEqual(TEXT("niagara children"), NiagaraChildren, 0);
		});

		It("shows nothing without a rule", [this]()
		{
			MakeBody(true);
			if (!Body)
			{
				return;
			}
			Effect->Begin(*Body, nullptr);
			Effect->Advance(1.f, Frame);
			TestEqual(TEXT("digits"), Effect->GetDisplay().Digits, 0);
			const UMaterialInstanceDynamic* Dial = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(0));
			if (TestNotNull(TEXT("dial material"), Dial))
			{
				float Digits = -1.f;
				TestFalse(TEXT("digits written"), Dial->GetScalarParameterValue(FHashedMaterialParameterInfo(CountdownDialFxParams::Digits), Digits, true));
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

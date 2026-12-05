#include "Misc/AutomationTest.h"

#include "UI/Motion/SKKBMotionProfile.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBMotionProfileSpec, "SKKB.MotionProfile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBMotionProfileSpec)

void FSKKBMotionProfileSpec::Define()
{
	Describe("profile", [this]()
	{
		It("is the profile of the project settings", [this]()
		{
			FSKKBMotionProfileTestGuard ProfileGuard;
			TestTrue(TEXT("profile"), &USKKBMotionProfile::Get() == ProfileGuard.Profile);
		});

		It("is the class defaults when the project settings name no profile", [this]()
		{
			TGuardValue<TSoftObjectPtr<USKKBMotionProfile>> NoProfile(GetMutableDefault<UThemePaletteSettings>()->MotionProfile, nullptr);
			TestTrue(TEXT("defaults"), &USKKBMotionProfile::Get() == GetDefault<USKKBMotionProfile>());
		});

		It("has the durations and curves the old widgets use", [this]()
		{
			const USKKBMotionProfile& Profile = *GetDefault<USKKBMotionProfile>();
			TestEqual(TEXT("fast"), Profile.Duration.Get(ESKKBDurationToken::Fast), 0.12f);
			TestEqual(TEXT("medium"), Profile.Duration.Get(ESKKBDurationToken::Medium), 0.22f);
			for (const float Share : {0.f, 0.25f, 0.5f, 0.8f, 1.f})
			{
				TestEqual(*FString::Printf(TEXT("linear at %.2f"), Share), Profile.Easing.Get(ESKKBEasingToken::Linear).Apply(Share), Share);
				TestEqual(*FString::Printf(TEXT("out at %.2f"), Share), Profile.Easing.Get(ESKKBEasingToken::Out).Apply(Share), 1.f - FMath::Cube(1.f - Share), 1e-4f);
			}
		});
	});

	Describe("transition", [this]()
	{
		It("takes its seconds from the duration token of the profile", [this]()
		{
			FSKKBMotionProfileTestGuard ProfileGuard;
			ProfileGuard.Profile->Duration.Fast = 0.3f;
			ProfileGuard.Profile->Duration.Medium = 0.7f;
			FSKKBTransition Transition;
			TestEqual(TEXT("fast"), Transition.GetSeconds(USKKBMotionProfile::Get()), 0.3f);
			Transition.Duration = ESKKBDurationToken::Medium;
			TestEqual(TEXT("medium"), Transition.GetSeconds(USKKBMotionProfile::Get()), 0.7f);
		});

		It("takes the override of the seconds before the token", [this]()
		{
			FSKKBMotionProfileTestGuard ProfileGuard;
			FSKKBTransition Transition;
			Transition.OverrideSeconds = 0.05f;
			TestEqual(TEXT("override off"), Transition.GetSeconds(USKKBMotionProfile::Get()), 0.12f);
			Transition.bOverrideSeconds = true;
			TestEqual(TEXT("override on"), Transition.GetSeconds(USKKBMotionProfile::Get()), 0.05f);
		});

		It("eases a share of the time with the curve of the easing token of the profile", [this]()
		{
			FSKKBMotionProfileTestGuard ProfileGuard;
			ProfileGuard.Profile->Easing.Out.Exponent = 2.f;
			FSKKBTransition Transition;
			TestEqual(TEXT("linear"), Transition.GetAlpha(USKKBMotionProfile::Get(), 0.4f), 0.4f);
			Transition.Easing = ESKKBEasingToken::Out;
			TestEqual(TEXT("out"), Transition.GetAlpha(USKKBMotionProfile::Get(), 0.5f), 0.75f, 1e-4f);
		});

		It("clamps the share to 0 and 1", [this]()
		{
			FSKKBMotionProfileTestGuard ProfileGuard;
			FSKKBTransition Transition;
			Transition.Easing = ESKKBEasingToken::Out;
			TestEqual(TEXT("below"), Transition.GetAlpha(USKKBMotionProfile::Get(), -1.f), 0.f);
			TestEqual(TEXT("above"), Transition.GetAlpha(USKKBMotionProfile::Get(), 2.f), 1.f);
		});
	});
}

#endif

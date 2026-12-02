#include "Misc/AutomationTest.h"

#include "Engine/World.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "ViewFlowLibrary.h"
#include "ViewFlowMath.h"
#include "ViewFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr float FrameSec60 = 1.f / 60.f;
	constexpr float FrameSec30 = 1.f / 30.f;
	constexpr float ParallaxTolerance = 1e-4f;
}

BEGIN_DEFINE_SPEC(FViewFlowParallaxSpec, "ViewFlow.Parallax",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UViewFlowAsset* Asset = nullptr;
	AViewFlowTestDirector* Director = nullptr;
	AViewFlowTestPawn* Pawn = nullptr;

	void Step(const int32 Count, const float DeltaSec)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Director->Advance(DeltaSec);
		}
	}

	void StepToEnd()
	{
		for (int32 Step = 0; Step < 40 && Director->IsTransitioning(); ++Step)
		{
			Director->Advance(0.0625f);
		}
	}

	void TestParallax(const TCHAR* What, const FVector2D& Expected, const double AllowedError = 1e-4)
	{
		TestEqual(*FString::Printf(TEXT("%s X"), What), Director->GetParallax().X, Expected.X, AllowedError);
		TestEqual(*FString::Printf(TEXT("%s Y"), What), Director->GetParallax().Y, Expected.Y, AllowedError);
	}

END_DEFINE_SPEC(FViewFlowParallaxSpec)

void FViewFlowParallaxSpec::Define()
{
	Describe("math", [this]()
	{
		It("covers the smoothing in one 60 fps frame", [this]()
		{
			TestEqual(TEXT("alpha"), ViewFlowMath::ParallaxStepAlpha(0.08f, FrameSec60), 0.08f, ParallaxTolerance);
		});

		It("covers 1 - 0.92^2 in one 30 fps frame", [this]()
		{
			TestEqual(TEXT("alpha"), ViewFlowMath::ParallaxStepAlpha(0.08f, FrameSec30), 1.f - 0.92f * 0.92f, ParallaxTolerance);
		});

		It("reaches the same value in two 60 fps frames as in one 30 fps frame", [this]()
		{
			const FVector2D Target(1.0, -0.5);
			FVector2D TwoFrames = ViewFlowMath::SmoothParallax(FVector2D::ZeroVector, Target, 0.08f, FrameSec60);
			TwoFrames = ViewFlowMath::SmoothParallax(TwoFrames, Target, 0.08f, FrameSec60);
			const FVector2D OneFrame = ViewFlowMath::SmoothParallax(FVector2D::ZeroVector, Target, 0.08f, FrameSec30);
			TestTrue(TEXT("equal"), TwoFrames.Equals(OneFrame, ParallaxTolerance));
		});

		It("converges to the target", [this]()
		{
			const FVector2D Target(1.0, -0.5);
			FVector2D Value = FVector2D::ZeroVector;
			for (int32 Frame = 0; Frame < 240; ++Frame)
			{
				Value = ViewFlowMath::SmoothParallax(Value, Target, 0.08f, FrameSec60);
			}
			TestTrue(TEXT("at the target"), Value.Equals(Target, 1e-3f));
		});

		It("keeps Y of the look", [this]()
		{
			const FVector2D Target = ViewFlowMath::ParallaxTarget(FVector2D(0.5, 0.25), true);
			TestEqual(TEXT("X"), Target.X, 0.5, 1e-4);
			TestEqual(TEXT("Y"), Target.Y, 0.25, 1e-4);
		});

		It("turns the camera look by the parallax times Camera times Cover", [this]()
		{
			const FQuat Look = ViewFlowMath::ParallaxCameraLook(FVector2D(0.5, -1.0), FVector2D(2.0, 1.2), 0.5f);
			TestTrue(*Look.Rotator().ToString(), Look.Equals(FRotator(0.6, 0.5, 0.0).Quaternion(), 1e-5f));
		});

		It("looks up for a negative parallax Y and down for a positive one", [this]()
		{
			TestTrue(TEXT("up"), ViewFlowMath::ParallaxCameraLook(FVector2D(0.0, -1.0), FVector2D(2.0, 1.2), 1.f).Rotator().Pitch > 0.0);
			TestTrue(TEXT("down"), ViewFlowMath::ParallaxCameraLook(FVector2D(0.0, 1.0), FVector2D(2.0, 1.2), 1.f).Rotator().Pitch < 0.0);
			TestEqual(TEXT("look +Y pitches -Camera.Y"), ViewFlowMath::ParallaxCameraLook(FVector2D(0.0, 1.0), FVector2D(2.0, 1.2), 1.f).Rotator().Pitch, -1.2, 1e-3);
		});

		It("is the identity at a cover of 0 or a parallax of 0", [this]()
		{
			TestTrue(TEXT("cover 0"), ViewFlowMath::ParallaxCameraLook(FVector2D(1.0, 1.0), FVector2D(2.0, 1.2), 0.f).Equals(FQuat::Identity, 1e-6f));
			TestTrue(TEXT("parallax 0"), ViewFlowMath::ParallaxCameraLook(FVector2D::ZeroVector, FVector2D(2.0, 1.2), 1.f).Equals(FQuat::Identity, 1e-6f));
		});

		It("targets zero while the look context is off", [this]()
		{
			TestTrue(TEXT("zero"), ViewFlowMath::ParallaxTarget(FVector2D(1.0, 1.0), false).IsNearlyZero());
		});
	});

	Describe("director", [this]()
	{
		BeforeEach([this]()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false);
			TestNotNull(TEXT("test world"), World);
			World->InitializeActorsForPlay(FURL());

			Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
			Asset->Views = {
				ViewFlowTest::MakeView(TEXT("main"), TEXT("gameplay"), 1.f, true),
				ViewFlowTest::MakeView(TEXT("gameplay"), TEXT("main"), 0.f),
			};
			Asset->StartView = TEXT("main");
			Asset->Defaults.DurationSec = 1.f;
			Asset->Defaults.Ease = EViewFlowEase::Linear;
			Asset->Defaults.CoverWindow = FVector2D(0.25, 0.75);
			Asset->Transitions.AddDefaulted_GetRef().From = TEXT("Any");
			Asset->Transitions[0].To = TEXT("Any");
			Asset->Parallax.LookAction = NewObject<UInputAction>(Asset);
			Asset->Parallax.LookContext = NewObject<UInputMappingContext>(Asset);

			Pawn = World->SpawnActor<AViewFlowTestPawn>();
			USceneComponent* Root = NewObject<USceneComponent>(Pawn);
			Root->SetMobility(EComponentMobility::Movable);
			Pawn->SetRootComponent(Root);
			Root->RegisterComponent();

			Director = World->SpawnActor<AViewFlowTestDirector>();
			Director->Flow = Asset;
			Director->TestSubject = Pawn;
		});

		AfterEach([this]()
		{
			if (World)
			{
				World->DestroyWorld(false);
			}
			World = nullptr;
			Director = nullptr;
			Pawn = nullptr;
			Asset = nullptr;
		});

		It("has the prototype's settings by default", [this]()
		{
			const UViewFlowAsset* Fresh = NewObject<UViewFlowAsset>(GetTransientPackage());
			TestEqual(TEXT("context priority"), Fresh->Parallax.ContextPriority, 2);
			TestEqual(TEXT("smoothing"), Fresh->Parallax.Smoothing, 0.08f);
			TestNull(TEXT("look action"), Fresh->Parallax.LookAction.Get());
			TestNull(TEXT("look context"), Fresh->Parallax.LookContext.Get());
			TestTrue(TEXT("active"), Director->IsParallaxActive());
		});

		It("moves 0.08 of the way in one 60 fps frame", [this]()
		{
			Director->TestLook = FVector2D(1.0, 0.0);
			Director->Snap(TEXT("main"));
			Step(1, FrameSec60);
			TestParallax(TEXT("one frame"), FVector2D(0.08, 0.0));
		});

		It("moves 1 - 0.92^2 of the way in one 30 fps frame", [this]()
		{
			Director->TestLook = FVector2D(1.0, 0.0);
			Director->Snap(TEXT("main"));
			Step(1, FrameSec30);
			TestParallax(TEXT("one frame"), FVector2D(1.f - 0.92f * 0.92f, 0.0));
		});

		It("converges to the look", [this]()
		{
			Director->TestLook = FVector2D(0.5, 0.25);
			Director->Snap(TEXT("main"));
			Step(240, FrameSec60);
			TestParallax(TEXT("converged"), FVector2D(0.5, 0.25), 1e-3f);
			TestTrue(TEXT("the library reads the same value"), UViewFlowLibrary::GetParallax(World).Equals(Director->GetParallax()));
		});

		It("stays 0 while the cover is 0 and never adds the context", [this]()
		{
			Director->TestLook = FVector2D(1.0, 1.0);
			Director->Snap(TEXT("gameplay"));
			Step(30, FrameSec60);
			TestParallax(TEXT("parallax"), FVector2D::ZeroVector);
			TestEqual(TEXT("context calls"), Director->LookContextCalls.Num(), 0);
		});

		It("adds the context once while the cover is above 0", [this]()
		{
			Director->Snap(TEXT("main"));
			Step(3, FrameSec60);
			TestTrue(TEXT("added once"), Director->LookContextCalls == TArray<bool>({ true }));
		});

		It("removes the context when the cover reaches 0 and adds it again when the cover returns", [this]()
		{
			Director->Snap(TEXT("main"));
			Step(1, FrameSec60);
			Director->GoTo(TEXT("gameplay"));
			StepToEnd();
			TestEqual(TEXT("cover"), Director->GetCover(), 0.f);
			TestTrue(TEXT("removed"), Director->LookContextCalls == TArray<bool>({ true, false }));

			Director->GoTo(TEXT("main"));
			StepToEnd();
			TestTrue(TEXT("added again as the cover returns"),Director->LookContextCalls == TArray<bool>({ true, false, true }));
		});

		It("keeps the context out while the parallax is inactive and adds it when it turns active", [this]()
		{
			UViewFlowLibrary::SetParallaxActive(World, false);
			TestFalse(TEXT("inactive"), Director->IsParallaxActive());
			Director->Snap(TEXT("main"));
			Step(3, FrameSec60);
			TestEqual(TEXT("context calls while inactive"), Director->LookContextCalls.Num(), 0);

			UViewFlowLibrary::SetParallaxActive(World, true);
			Step(1, FrameSec60);
			TestTrue(TEXT("added"), Director->LookContextCalls == TArray<bool>({ true }));
		});

		It("removes the context and decays to 0 after SetParallaxActive(false)", [this]()
		{
			Director->TestLook = FVector2D(1.0, 1.0);
			Director->Snap(TEXT("main"));
			Step(240, FrameSec60);
			TestParallax(TEXT("converged"), FVector2D(1.0, 1.0), 1e-3f);

			UViewFlowLibrary::SetParallaxActive(World, false);
			Step(1, FrameSec60);
			TestTrue(TEXT("removed"), Director->LookContextCalls == TArray<bool>({ true, false }));
			TestParallax(TEXT("one frame of decay"), FVector2D(0.92, 0.92));

			Step(240, FrameSec60);
			TestParallax(TEXT("decayed"), FVector2D::ZeroVector, 1e-3f);
		});

		It("stays 0 and adds no context without a look action or a look context", [this]()
		{
			Director->TestLook = FVector2D(1.0, 1.0);
			Asset->Parallax.LookAction = nullptr;
			Director->Snap(TEXT("main"));
			Step(10, FrameSec60);
			TestParallax(TEXT("no action"), FVector2D::ZeroVector);

			Asset->Parallax.LookAction = NewObject<UInputAction>(Asset);
			Asset->Parallax.LookContext = nullptr;
			Step(10, FrameSec60);
			TestParallax(TEXT("no context"), FVector2D::ZeroVector);
			TestEqual(TEXT("context calls"), Director->LookContextCalls.Num(), 0);
		});

		It("removes the context when it ends play", [this]()
		{
			Director->Snap(TEXT("main"));
			Step(1, FrameSec60);
			Director->EndPlayForTest();
			TestTrue(TEXT("removed"), Director->LookContextCalls == TArray<bool>({ true, false }));
		});

		It("gives the library no parallax and ignores the switch without a director", [this]()
		{
			UWorld* EmptyWorld = UWorld::CreateWorld(EWorldType::Game, false);
			TestTrue(TEXT("zero"), UViewFlowLibrary::GetParallax(EmptyWorld).IsNearlyZero());
			UViewFlowLibrary::SetParallaxActive(EmptyWorld, false);
			EmptyWorld->DestroyWorld(false);
		});
	});
}

#endif

#include "Misc/AutomationTest.h"

#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "ViewFlowMath.h"
#include "ViewFlowTestDoubles.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowCameraSpec, "ViewFlow.Camera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	const FVector2D ViewSizePx = FVector2D(1920.0, 1080.0);

	UWorld* World = nullptr;
	UViewFlowAsset* Asset = nullptr;
	AViewFlowTestDirector* Director = nullptr;
	AViewFlowTestPawn* Pawn = nullptr;
	AActor* MenuActor = nullptr;

	AActor* SpawnMovableActor()
	{
		AActor* Actor = World->SpawnActor<AActor>();
		USceneComponent* Root = NewObject<USceneComponent>(Actor);
		Root->SetMobility(EComponentMobility::Movable);
		Actor->SetRootComponent(Root);
		Root->RegisterComponent();
		return Actor;
	}

	/** The anchor of a Subject view with YawOnly, and of the menu scene while the subject is controlled. The pawn only yaws, so Full gives the same transform. */
	FTransform PawnAnchor() const
	{
		return ViewFlowMath::YawOnlyAnchor(Pawn->GetActorLocation(), Pawn->GetActorRotation());
	}

	/** A live camera on an orbit around Anchor, looking at it, with a FOV and an off-centre offset that no view of the asset uses. */
	FMinimalViewInfo MakeLivePOV(const FTransform& Anchor, const float AzimuthDeg, const float ElevationDeg, const float DistanceCm) const
	{
		FMinimalViewInfo POV;
		POV.Location = Anchor.TransformPosition(ViewFlowMath::OrbitPosition({ AzimuthDeg, ElevationDeg, DistanceCm }));
		POV.Rotation = ViewFlowMath::LookAtRotation(POV.Location, Anchor.GetLocation(), 0.f).Rotator();
		POV.FOV = 80.f;
		POV.OffCenterProjectionOffset = FVector2D(0.02, -0.01);
		return POV;
	}

	/** Moves the director's parallax to Parallax in one step; the cover must be above 0, so a settled orbit view with a cover. */
	void GiveParallax(const FVector2D& Parallax)
	{
		Asset->Parallax.LookAction = NewObject<UInputAction>(Asset);
		Asset->Parallax.LookContext = NewObject<UInputMappingContext>(Asset);
		Asset->Parallax.Smoothing = 1.f;
		Director->TestLook = Parallax;
		Director->Advance(1.f / 60.f);
	}

	FMinimalViewInfo Evaluate(FMinimalViewInfo POV) const
	{
		Director->EvaluateCamera(POV, ViewSizePx);
		return POV;
	}

	FVector ExpectedOrbitLocation(const FTransform& Anchor, const FViewFlowCamera& Camera) const
	{
		return Anchor.TransformPosition(Camera.TargetOffsetCm + ViewFlowMath::OrbitPosition({ Camera.AzimuthDeg, Camera.ElevationDeg, Camera.DistanceCm }));
	}

	const FViewFlowCamera& CameraOf(const TCHAR* ViewId) const
	{
		return Asset->FindView(FName(ViewId))->Camera;
	}

	/** The azimuth of a world location around Anchor, in degrees. */
	float AzimuthAround(const FTransform& Anchor, const FVector& WorldLocation) const
	{
		return ViewFlowMath::OrbitFromOffset(Anchor.InverseTransformPosition(WorldLocation)).AzimuthDeg;
	}

	void TestPOVEquals(const TCHAR* What, const FMinimalViewInfo& Actual, const FMinimalViewInfo& Expected, const double LocationTolerance = 0.01)
	{
		TestTrue(*FString::Printf(TEXT("%s: location %s vs %s"), What, *Actual.Location.ToString(), *Expected.Location.ToString()),
			Actual.Location.Equals(Expected.Location, LocationTolerance));
		TestTrue(*FString::Printf(TEXT("%s: rotation %s vs %s"), What, *Actual.Rotation.ToString(), *Expected.Rotation.ToString()),
			Actual.Rotation.Equals(Expected.Rotation, 0.01));
		TestEqual(*FString::Printf(TEXT("%s: FOV"), What), Actual.FOV, Expected.FOV, 1e-3f);
		TestTrue(*FString::Printf(TEXT("%s: off-centre"), What), Actual.OffCenterProjectionOffset.Equals(Expected.OffCenterProjectionOffset, 1e-5));
	}

END_DEFINE_SPEC(FViewFlowCameraSpec)

void FViewFlowCameraSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		World->InitializeActorsForPlay(FURL());

		FViewFlowView Live = ViewFlowTest::MakeView(TEXT("live"), TEXT(""), 0.f);

		FViewFlowView Menu = ViewFlowTest::MakeView(TEXT("orbit"), TEXT(""), 1.f, true);
		Menu.Anchor = EViewFlowAnchor::MenuScene;
		Menu.Camera.Source = EViewFlowCameraSource::Orbit;
		Menu.Camera.AzimuthDeg = 30.f;
		Menu.Camera.ElevationDeg = 20.f;
		Menu.Camera.DistanceCm = 1000.f;
		Menu.Camera.StageVerticalFovDeg = 40.f;
		Menu.Camera.ScreenOffset = FVector2D(0.1, 0.05);
		Menu.Camera.TargetOffsetCm = FVector(0.0, 0.0, 50.0);

		FViewFlowView Ending = ViewFlowTest::MakeView(TEXT("orbit2"), TEXT(""), 0.f);
		Ending.AnchorRotation = EViewFlowAnchorRotation::YawOnly;
		Ending.Camera.Source = EViewFlowCameraSource::Orbit;
		Ending.Camera.AzimuthDeg = 90.f;
		Ending.Camera.ElevationDeg = 10.f;
		Ending.Camera.DistanceCm = 2000.f;
		Ending.Camera.ScreenOffset = FVector2D(0.0, 0.11);

		Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
		Asset->Views = { Live, Menu, Ending };
		Asset->StartView = TEXT("live");
		Asset->Defaults.DurationSec = 1.f;
		Asset->Defaults.Ease = EViewFlowEase::Linear;
		FViewFlowTransition& Everything = Asset->Transitions.AddDefaulted_GetRef();
		Everything.From = TEXT("Any");
		Everything.To = TEXT("Any");

		Pawn = World->SpawnActor<AViewFlowTestPawn>();
		USceneComponent* Root = NewObject<USceneComponent>(Pawn);
		Root->SetMobility(EComponentMobility::Movable);
		Pawn->SetRootComponent(Root);
		Root->RegisterComponent();
		Pawn->SetActorLocationAndRotation(FVector(1000.0, 500.0, 0.0), FRotator(0.0, 90.0, 0.0));

		MenuActor = SpawnMovableActor();

		Director = World->SpawnActor<AViewFlowTestDirector>();
		Director->Flow = Asset;
		Director->TestSubject = Pawn;
		Director->TestMenuActors = { MenuActor };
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
		MenuActor = nullptr;
	});

	Describe("A settled view", [this]()
	{
		It("leaves the POV alone in a Live view", [this]()
		{
			Director->Snap(TEXT("live"));
			const FMinimalViewInfo Live = MakeLivePOV(PawnAnchor(), 20.f, 15.f, 800.f);
			const FMinimalViewInfo Result = Evaluate(Live);
			TestTrue(TEXT("location"), Result.Location == Live.Location);
			TestTrue(TEXT("rotation"), Result.Rotation == Live.Rotation);
			TestTrue(TEXT("FOV"), Result.FOV == Live.FOV);
			TestTrue(TEXT("off-centre"), Result.OffCenterProjectionOffset == Live.OffCenterProjectionOffset);
		});

		It("places the camera on the orbit around the menu anchor in an Orbit view", [this]()
		{
			Director->Snap(TEXT("orbit"));
			const FViewFlowCamera& Camera = CameraOf(TEXT("orbit"));
			const FTransform Anchor = PawnAnchor();

			const FMinimalViewInfo Result = Evaluate(MakeLivePOV(Anchor, 0.f, 0.f, 500.f));
			TestTrue(*Result.Location.ToString(), Result.Location.Equals(ExpectedOrbitLocation(Anchor, Camera), 0.01));
			TestEqual(TEXT("FOV"), Result.FOV, ViewFlowMath::StageHorizontalFov(Camera.StageVerticalFovDeg, ViewSizePx), 1e-3f);
			TestTrue(TEXT("off-centre"), Result.OffCenterProjectionOffset.Equals(ViewFlowMath::StageOffCenter(Camera.ScreenOffset, ViewSizePx), 1e-5));

			const FVector TargetWorld = Anchor.TransformPosition(Camera.TargetOffsetCm);
			TestTrue(TEXT("looks at the target"), Result.Rotation.Vector().Equals((TargetWorld - Result.Location).GetSafeNormal(), 1e-3));
		});

		It("does not depend on the live POV in an Orbit view", [this]()
		{
			Director->Snap(TEXT("orbit"));
			const FMinimalViewInfo A = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			const FMinimalViewInfo B = Evaluate(MakeLivePOV(PawnAnchor(), 170.f, 60.f, 5000.f));
			TestPOVEquals(TEXT("two live POVs"), A, B);
		});
	});

	Describe("The parallax look", [this]()
	{
		const FVector2D Parallax = FVector2D(0.5, -1.0);

		/** The rotation the look added to the camera, in the camera's local frame. */
		const auto AddedRotation = [](const FMinimalViewInfo& Before, const FMinimalViewInfo& After)
		{
			return Before.Rotation.Quaternion().Inverse() * After.Rotation.Quaternion();
		};

		It("turns the camera by the parallax times Camera times Cover and leaves the rest alone", [this, Parallax, AddedRotation]()
		{
			Director->Snap(TEXT("orbit"));
			const FMinimalViewInfo Reference = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			GiveParallax(Parallax);
			const FMinimalViewInfo Looking = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));

			TestTrue(TEXT("location"), Looking.Location.Equals(Reference.Location, 0.001));
			TestEqual(TEXT("FOV"), Looking.FOV, Reference.FOV, 1e-4f);
			TestTrue(TEXT("off-centre"), Looking.OffCenterProjectionOffset.Equals(Reference.OffCenterProjectionOffset, 1e-6));
			const FQuat Added = AddedRotation(Reference, Looking);
			TestTrue(*FString::Printf(TEXT("rotation %s"), *Added.Rotator().ToString()), Added.Equals(FRotator(1.2, 1.0, 0.0).Quaternion(), 1e-4f));
		});

		It("scales the look by the cover", [this, Parallax, AddedRotation]()
		{
			Asset->Views[1].Cover = 0.5f;
			Director->Snap(TEXT("orbit"));
			const FMinimalViewInfo Reference = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			GiveParallax(Parallax);
			const FMinimalViewInfo Looking = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			TestTrue(TEXT("half"), AddedRotation(Reference, Looking).Equals(FRotator(0.6, 0.5, 0.0).Quaternion(), 1e-4f));
		});

		It("adds nothing at a cover of 0", [this, Parallax]()
		{
			Director->Snap(TEXT("orbit2"));
			const FMinimalViewInfo Reference = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			Director->Snap(TEXT("orbit"));
			GiveParallax(Parallax);
			Director->Snap(TEXT("orbit2"));
			TestPOVEquals(TEXT("cover 0"), Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f)), Reference);
		});

		It("adds nothing once the parallax has decayed after it turned inactive", [this, Parallax]()
		{
			Director->Snap(TEXT("orbit"));
			const FMinimalViewInfo Reference = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			GiveParallax(Parallax);
			Director->SetParallaxActive(false);
			Director->Advance(1.f / 60.f);
			TestPOVEquals(TEXT("inactive"), Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f)), Reference);
		});

		It("eases the look back after the parallax turned inactive", [this, Parallax, AddedRotation]()
		{
			Director->Snap(TEXT("orbit"));
			const FMinimalViewInfo Reference = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			GiveParallax(Parallax);
			Asset->Parallax.Smoothing = 0.08f;
			Director->SetParallaxActive(false);

			float PreviousAngle = AddedRotation(Reference, Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f))).GetAngle();
			TestTrue(TEXT("non-zero right after deactivation"), PreviousAngle > 0.f);
			for (int32 Step = 0; Step < 3; ++Step)
			{
				Director->Advance(1.f / 60.f);
				const float Angle = AddedRotation(Reference, Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f))).GetAngle();
				TestTrue(*FString::Printf(TEXT("step %d shrinks"), Step), Angle < PreviousAngle && Angle > 0.f);
				PreviousAngle = Angle;
			}
		});

		It("leaves a settled Live view alone", [this, Parallax]()
		{
			Director->Snap(TEXT("orbit"));
			GiveParallax(Parallax);
			Director->Snap(TEXT("live"));
			const FMinimalViewInfo Live = MakeLivePOV(PawnAnchor(), 20.f, 15.f, 800.f);
			TestPOVEquals(TEXT("live"), Evaluate(Live), Live);
		});

		It("uses the Camera setting of the flow", [this, Parallax, AddedRotation]()
		{
			Asset->Parallax.Camera = FVector2D(4.0, 3.0);
			Director->Snap(TEXT("orbit"));
			const FMinimalViewInfo Reference = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			GiveParallax(Parallax);
			const FMinimalViewInfo Looking = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			TestTrue(TEXT("rotation"), AddedRotation(Reference, Looking).Equals(FRotator(3.0, 2.0, 0.0).Quaternion(), 1e-4f));
		});

		It("starts at 2 degrees by 1.2 degrees", [this]()
		{
			TestEqual(TEXT("camera"), NewObject<UViewFlowAsset>(GetTransientPackage())->Parallax.Camera, FVector2D(2.0, 1.2));
		});
	});

	Describe("Orbit to Live", [this]()
	{
		It("arrives on the live camera and stays continuous", [this]()
		{
			Director->Snap(TEXT("orbit"));
			Director->GoTo(TEXT("live"));
			const FMinimalViewInfo Live = MakeLivePOV(PawnAnchor(), 20.f, 15.f, 800.f);

			const FMinimalViewInfo Start = Evaluate(Live);
			ViewFlowTest::StepFrame(*Director, 0.99f);
			const FMinimalViewInfo Near = Evaluate(Live);
			ViewFlowTest::StepFrame(*Director, 0.0099f);
			const FMinimalViewInfo Last = Evaluate(Live);

			const double StartDistance = FVector::Dist(Start.Location, Live.Location);
			const double NearDistance = FVector::Dist(Near.Location, Live.Location);
			const double LastDistance = FVector::Dist(Last.Location, Live.Location);
			TestTrue(TEXT("the transition is still running"), Director->IsTransitioning());
			TestTrue(*FString::Printf(TEXT("u = 0.9999 is within 1 cm of the live camera (%f)"), LastDistance), LastDistance < 1.0);
			TestTrue(*FString::Printf(TEXT("FOV at u = 0.9999 is within 0.1 deg (%f)"), Last.FOV - Live.FOV), FMath::Abs(Last.FOV - Live.FOV) < 0.1f);
			TestTrue(TEXT("u = 0.99 is close to the end"), NearDistance <= 0.05 * StartDistance);
			TestTrue(TEXT("the distance shrinks"), LastDistance < NearDistance);

			ViewFlowTest::StepFrame(*Director, 0.5f);
			TestFalse(TEXT("arrived"), Director->IsTransitioning());
			TestPOVEquals(TEXT("settled"), Evaluate(Live), Live, 0.0);
		});
	});

	Describe("Live to Orbit", [this]()
	{
		BeforeEach([this]()
		{
			Asset->Transitions[0].CameraPath.bCaptureLiveAtStart = true;
			Director->Snap(TEXT("live"));
			Director->GoTo(TEXT("orbit2"));
		});

		It("starts on the captured camera and carries it with the start anchor", [this]()
		{
			const FMinimalViewInfo Captured = MakeLivePOV(PawnAnchor(), 20.f, 15.f, 800.f);
			TestPOVEquals(TEXT("u = 0"), Evaluate(Captured), Captured);

			const FVector Move(300.0, -100.0, 50.0);
			Pawn->SetActorLocation(Pawn->GetActorLocation() + Move);
			// A different live camera: a second evaluation must ignore it.
			const FMinimalViewInfo Followed = Evaluate(MakeLivePOV(PawnAnchor(), 120.f, 40.f, 3000.f));

			FMinimalViewInfo Expected = Captured;
			Expected.Location += Move;
			TestPOVEquals(TEXT("after the subject moved"), Followed, Expected);
		});

		It("captures again after a Snap and a new transition", [this]()
		{
			Evaluate(MakeLivePOV(PawnAnchor(), 20.f, 15.f, 800.f));

			Director->Snap(TEXT("live"));
			Director->GoTo(TEXT("orbit2"));
			const FMinimalViewInfo Second = MakeLivePOV(PawnAnchor(), -60.f, 5.f, 1200.f);
			TestPOVEquals(TEXT("new capture"), Evaluate(Second), Second);
		});
	});

	Describe("The azimuth delta", [this]()
	{
		BeforeEach([this]()
		{
			Director->Snap(TEXT("live"));
			Director->GoTo(TEXT("orbit2"));
		});

		It("decides the azimuth delta once and then tracks the ends", [this]()
		{
			const FTransform Anchor = PawnAnchor();
			ViewFlowTest::StepFrame(*Director, 0.5f);

			// From 0 to 90: the shortest way is +90, so the camera is at 45 halfway.
			const FMinimalViewInfo First = Evaluate(MakeLivePOV(Anchor, 0.f, 10.f, 2000.f));
			TestEqual(TEXT("first azimuth"), ViewFlowMath::ShortestAzimuthDelta(45.f, AzimuthAround(Anchor, First.Location)), 0.f, 0.01f);

			// The live end turns to 200: re-deciding would take -110 and give 145; tracking keeps going the same way (+250) and gives 325.
			const FMinimalViewInfo Second = Evaluate(MakeLivePOV(Anchor, 200.f, 10.f, 2000.f));
			const float Expected = 200.f + (250.f * 0.5f);
			TestEqual(TEXT("tracked azimuth"), ViewFlowMath::ShortestAzimuthDelta(Expected, AzimuthAround(Anchor, Second.Location)), 0.f, 0.01f);
		});
	});

	Describe("The Subject anchor", [this]()
	{
		It("falls back to the menu anchor when there is no subject", [this]()
		{
			Director->Snap(TEXT("orbit"));
			const FTransform MenuAnchor = PawnAnchor();
			Director->TestSubject.Reset();
			Director->Snap(TEXT("orbit2"));

			const FMinimalViewInfo Result = Evaluate(MakeLivePOV(MenuAnchor, 0.f, 0.f, 500.f));
			TestTrue(*Result.Location.ToString(), Result.Location.Equals(ExpectedOrbitLocation(MenuAnchor, CameraOf(TEXT("orbit2"))), 0.01));
		});

		It("follows the subject when there is one", [this]()
		{
			Director->Snap(TEXT("orbit2"));
			Pawn->SetActorLocationAndRotation(FVector(-400.0, 200.0, 80.0), FRotator(30.0, -45.0, 20.0));

			const FMinimalViewInfo Result = Evaluate(MakeLivePOV(PawnAnchor(), 0.f, 0.f, 500.f));
			TestTrue(*Result.Location.ToString(), Result.Location.Equals(ExpectedOrbitLocation(PawnAnchor(), CameraOf(TEXT("orbit2"))), 0.01));
		});
	});
}

#endif

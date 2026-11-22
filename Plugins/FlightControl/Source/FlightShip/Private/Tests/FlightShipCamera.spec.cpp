#include "Misc/AutomationTest.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "FlightChaseArmComponent.h"
#include "FlightControlTuning.h"
#include "FlightShipTestLogCapture.h"
#include "FlightShipTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipCameraSpec, "FlightControl.Ship.FlightShipCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;

	void TickShip(float Dt)
	{
		FlightShipTest::TickShip(Ship, Dt);
	}

	/** Ticks the ship, then its arm (the arm's own tick comes after its owner's in a running world). */
	void TickShipAndArm(float Dt)
	{
		TickShip(Dt);
		if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
		{
			Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		}
	}

	/** Gives the ship a tuning asset (its Tuning is protected) with the plugin's numbers and the chase camera set. */
	UFlightControlTuning* GiveTuning(bool bChaseCamera)
	{
		UFlightControlTuning* Tuning = NewObject<UFlightControlTuning>();
		Tuning->Control.bChaseCamera = bChaseCamera;
		FObjectProperty* TuningProperty = FindFProperty<FObjectProperty>(AFlightShipPawn::StaticClass(), TEXT("Tuning"));
		TuningProperty->SetObjectPropertyValue_InContainer(Ship, Tuning);
		return Tuning;
	}

	UFlightControlTuning* FramingTuning()
	{
		UFlightControlTuning* T = GiveTuning(true);
		auto& C = T->Control;
		C.ArmLength = 7; C.ArmLengthCruise = 9; C.ArmLengthBurn = 10; C.ArmLengthGate = 14;
		C.BaseFOV = 100; C.FOVCruise = 100; C.FOVBurn = 110; C.FOVGate = 115;
		C.CameraFramingGateSpeedMs = 432; C.bCameraFramingCurve = true;
		Ship->GetBody()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		return T;
	}

	void SetSpeed(double Speed)
	{
		const FVector Velocity(Speed * 100, 0, 0);
		Ship->GetBody()->SetPhysicsLinearVelocity(Velocity);
		TestTrue(TEXT("body physics velocity was set"), Ship->GetBody()->GetPhysicsLinearVelocity().Equals(Velocity, 0.01));
	}

	/** The camera's offset from the ship, cm. */
	FVector CameraOffset() const
	{
		const UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		return Camera->GetComponentLocation() - Ship->GetActorLocation();
	}

	/** The camera's view direction. */
	FVector CameraForward() const
	{
		return Ship->FindComponentByClass<UCameraComponent>()->GetForwardVector();
	}

	/** The angle between two directions, deg. */
	static double AngleDeg(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.GetSafeNormal() | B.GetSafeNormal(), -1.0, 1.0)));
	}

END_DEFINE_SPEC(FFlightShipCameraSpec)

void FFlightShipCameraSpec::Define()
{
	BeforeEach([this]()
	{
		World = FlightShipTest::CreateWorld();
		Ship = FlightShipTest::SpawnShip(World);
		TestNotNull(TEXT("ship spawned"), Ship);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
	});

	It("holds the chase camera's framing while any reason holds it, across ResetTo and TeleportTo", [this]()
	{
		if (!Ship) return;
		FramingTuning(); SetSpeed(120); TickShipAndArm(1.f);
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		Ship->HoldCameraFraming(TEXT("A")); Ship->HoldCameraFraming(TEXT("A")); Ship->HoldCameraFraming(TEXT("B"));
		Ship->ReleaseCameraFraming(TEXT("A")); TickShipAndArm(1.f);
		TestTrue(TEXT("B holds"), Ship->IsCameraFramingHeld() && Arm->GetChaseCamera().bFramingHeld);
		const double HeldDistance = (Arm->GetChaseCamera().LocationCm - Ship->GetActorLocation()).Size();
		Ship->ResetTo(FTransform::Identity); TickShipAndArm(1.f);
		TestEqual(TEXT("distance after reset"), (Arm->GetChaseCamera().LocationCm-Ship->GetActorLocation()).Size(), HeldDistance, 1.0);
		Ship->TeleportTo(FTransform(FVector(1000, 0, 0))); TickShipAndArm(1.f);
		TestEqual(TEXT("distance after teleport"), (Arm->GetChaseCamera().LocationCm-Ship->GetActorLocation()).Size(), HeldDistance, 1.0);
		TestTrue(TEXT("hold survives resets"), Ship->IsCameraFramingHeld() && Arm->GetChaseCamera().bFramingHeld);
		Ship->ReleaseCameraFraming(TEXT("B")); TickShipAndArm(1.f);
		TestFalse(TEXT("released"), Ship->IsCameraFramingHeld() || Arm->GetChaseCamera().bFramingHeld);
	});

	It("logs a release of a framing reason that is not held once per reason", [this]()
	{
		if (!Ship) return;
		const FName A = FlightShipTest::UniqueReason(TEXT("MissingA"));
		const FName B = FlightShipTest::UniqueReason(TEXT("MissingB"));
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));
		Ship->ReleaseCameraFraming(A); Ship->ReleaseCameraFraming(A); Ship->ReleaseCameraFraming(B);
		for (FName Reason : {A, B})
		{
			const FString Line = FString::Printf(TEXT("ReleaseCameraFraming: no camera framing hold for reason '%s'"), *Reason.ToString());
			TestEqual(TEXT("one log per reason"), Capture.LinesContaining(ELogVerbosity::Log, Line).Num(), 1);
		}
	});

	It("keeps the boom while held as the speed rises", [this]()
	{
		if (!Ship) return;
		FramingTuning(); SetSpeed(120); TickShipAndArm(1.f);
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		const double Before = (Arm->GetChaseCamera().PreviousBoomPointCm - Ship->GetActorLocation()).Size();
		Ship->HoldCameraFraming(TEXT("Aim")); TickShipAndArm(1.f);
		for (double Speed : {216.0, 432.0}) { SetSpeed(Speed); TickShipAndArm(1.f); TestEqual(TEXT("held boom"), (Arm->GetChaseCamera().PreviousBoomPointCm - Ship->GetActorLocation()).Size(), Before, 1.0); }
		Ship->ReleaseCameraFraming(TEXT("Aim")); for (int32 I=0; I<180; ++I) TickShipAndArm(1.f/60);
		TestEqual(TEXT("actual distance reaches gate key"), (Arm->GetChaseCamera().LocationCm - Ship->GetActorLocation()).Size(), FMath::Sqrt(FMath::Square(1400.0)+FMath::Square(500.0)), 1.0);
	});

	It("steps the FOV with the boom's framing sample", [this]()
	{
		if (!Ship) return;
		auto* T = FramingTuning(); T->Control.FOVInterpSpeed = 0;
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>(); auto* Camera = Ship->FindComponentByClass<UCameraComponent>();
		SetSpeed(120); TickShipAndArm(1.f); TickShip(1.f); SetSpeed(216); Arm->TickComponent(1.f, LEVELTICK_All, nullptr);
		TestEqual(TEXT("same frame burn FOV"), Camera->FieldOfView, T->Control.FOVBurn, 0.1f);
		SetSpeed(120); TickShipAndArm(1.f); Ship->HoldCameraFraming(TEXT("Aim")); TickShipAndArm(1.f);
		SetSpeed(432); TickShipAndArm(1.f); TestEqual(TEXT("held FOV"), Camera->FieldOfView, T->Control.FOVCruise, 0.1f);
		Ship->ReleaseCameraFraming(TEXT("Aim")); TickShipAndArm(1.f); TestEqual(TEXT("released FOV"), Camera->FieldOfView, T->Control.FOVGate, 0.1f);
		T->Control.FOVInterpSpeed = 4; Ship->SetFOVOverride(TEXT("Aim"), 80); TickShipAndArm(0.1f);
		TestTrue(TEXT("override eases"), Camera->FieldOfView < T->Control.FOVGate && Camera->FieldOfView > 80);
	});

	It("drives only the pawn camera even beneath an intermediate component", [this]()
	{
		if (!Ship) return;
		auto* T = FramingTuning(); T->Control.FOVInterpSpeed = 0;
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		auto* Camera = Ship->FindComponentByClass<UCameraComponent>();
		auto* Intermediate = NewObject<USceneComponent>(Ship); Intermediate->RegisterComponent(); Intermediate->AttachToComponent(Arm, FAttachmentTransformRules::KeepRelativeTransform);
		Camera->AttachToComponent(Intermediate, FAttachmentTransformRules::KeepRelativeTransform);
		auto* Other = NewObject<UCameraComponent>(Ship); Other->RegisterComponent(); Other->AttachToComponent(Arm, FAttachmentTransformRules::KeepRelativeTransform); Other->SetFieldOfView(63);
		SetSpeed(216); TickShipAndArm(1.f);
		TestEqual(TEXT("pawn camera FOV"), Camera->FieldOfView, 110.f, .1f);
		TestEqual(TEXT("other camera unchanged"), Other->FieldOfView, 63.f, .1f);
	});

	It("feeds the body's velocity to the chase camera", [this]()
	{
		if (!Ship) return;
		FramingTuning(); SetSpeed(216); TickShipAndArm(1.f);
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		TestTrue(TEXT("velocity fed"), Arm->GetChaseCamera().ShipVelocityCmS.Equals(Ship->GetBody()->GetPhysicsLinearVelocity(), 0.01));
	});

	It("moves the ship-frame spring's state with a world origin shift", [this]()
	{
		if (!Ship) return;
		auto* T = FramingTuning(); T->Control.bCameraFollowInShipFrame = true; T->Control.FOVInterpSpeed = 0;
		SetSpeed(120); TickShipAndArm(1.f);
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>(); auto* Camera = Ship->FindComponentByClass<UCameraComponent>();
		const auto Before = Arm->GetChaseCamera(); const FVector Offset(1000, -2000, 300); const FVector BoomOffset = Before.LocationCm - Ship->GetActorLocation(); const float FOV = Camera->FieldOfView;
		Ship->ApplyWorldOffset(Offset, false);
		const auto& After = Arm->GetChaseCamera();
		TestTrue(TEXT("previous ship shifted once"), After.PreviousShipCm.Equals(Before.PreviousShipCm + Offset, 1e-6));
		TestTrue(TEXT("location shifted once"), After.LocationCm.Equals(Before.LocationCm + Offset, 1e-6));
		TestTrue(TEXT("boom shifted once"), After.PreviousBoomPointCm.Equals(Before.PreviousBoomPointCm + Offset, 1e-6));
		TickShipAndArm(1.f);
		TestTrue(TEXT("no boom jump"), (Arm->GetChaseCamera().LocationCm - Ship->GetActorLocation()).Equals(BoomOffset, 1));
		TestEqual(TEXT("no FOV jump"), Camera->FieldOfView, FOV, 0.1f);
	});

	It("keeps the lead rate across a world origin shift in a steady turn", [this]()
	{
		if (!Ship) return;
		auto* T = FramingTuning(); T->Control.CameraLookAheadSec = .28f; T->Control.bCameraLookAheadFromVelocity = true;
		auto* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>(); const float Dt=1.f/60;
		for (int32 I=0; I<240; ++I) { Ship->GetBody()->SetPhysicsLinearVelocity(FRotator(0,I,0).Vector()*12000); TickShipAndArm(Dt); }
		const FVector Before = Arm->GetChaseCamera().LeadRate;
		TestTrue(TEXT("turn has lead rate"), Before.Size() > .1);
		TestTrue(TEXT("origin shifted"), World->SetNewWorldOrigin(FIntVector(1000,-2000,300)));
		Ship->GetBody()->SetPhysicsLinearVelocity(FRotator(0,240,0).Vector()*12000); TickShipAndArm(Dt);
		TestTrue(TEXT("lead rate unchanged"), Arm->GetChaseCamera().LeadRate.Equals(Before, 1e-4));
	});

	It("keeps the spring arm without bChaseCamera: 14 m back, 2.5 m up, looking along the nose", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("the ship's arm is the chase arm"), Arm))
		{
			return;
		}
		TickShipAndArm(1.f / 60.f);
		TestFalse(TEXT("not chasing"), Arm->IsChasing());
		TestTrue(*FString::Printf(TEXT("offset %s"), *CameraOffset().ToString()), CameraOffset().Equals(FVector(-1400.0, 0.0, 250.0), 1e-2));
		TestEqual(TEXT("the spring arm looks along the nose"), AngleDeg(CameraForward(), Ship->GetFlightForward()), 0.0, 1e-3);
	});

	It("flies the chase camera with bChaseCamera: 14 m back, 2.5 m up, looking at the ship", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		TestTrue(TEXT("chasing"), Arm->IsChasing());
		TestTrue(*FString::Printf(TEXT("offset %s"), *CameraOffset().ToString()), CameraOffset().Equals(FVector(-1400.0, 0.0, 250.0), 1e-2));
		// At rest there is no tilt: the ship is dead centre, the view 10.1 deg down at it.
		TestEqual(TEXT("looks at the ship"), AngleDeg(CameraForward(), -CameraOffset()), 0.0, 1e-3);
		TestEqual(TEXT("10.1 deg down"), CameraForward().Rotation().Pitch, -FMath::RadiansToDegrees(FMath::Atan2(250.0, 1400.0)), 1e-3);
	});

	It("adds the shake to what the camera shows, along its right and up, and keeps it out of the lagged location", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!TestNotNull(TEXT("chase arm"), Arm) || !TestNotNull(TEXT("cube mesh"), Cube))
		{
			return;
		}
		// The arm reads the speed from the body, which needs a physics body to have a velocity.
		Ship->GetBody()->SetStaticMesh(Cube);
		UFlightControlTuning* Tuning = GiveTuning(true);
		Tuning->Control.CameraShakeAmplitude = 0.5f;
		Ship->GetBody()->SetPhysicsLinearVelocity(FVector(21600.0, 0.0, 0.0)); // the plugin's afterburner top speed, 216 m/s
		TickShipAndArm(1.f / 60.f);

		const UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		const FVector Shake = Camera->GetComponentQuat().UnrotateVector(Camera->GetComponentLocation() - Arm->GetChaseCamera().LocationCm);
		TestEqual(TEXT("nothing along the view"), Shake.X, 0.0, 1e-3);
		TestEqual(TEXT("right: 50 cm x sin(7.1 / 60)"), Shake.Y, 5.903, 1e-2);
		TestEqual(TEXT("up: 50 cm x sin(11.3 / 60)"), Shake.Z, 9.361, 1e-2);
		TestTrue(*FString::Printf(TEXT("the lagged location stays on the boom point: %s"), *(Arm->GetChaseCamera().LocationCm - Ship->GetActorLocation()).ToString()),
			(Arm->GetChaseCamera().LocationCm - Ship->GetActorLocation()).Equals(FVector(-1400.0, 0.0, 250.0), 1e-2));
	});

	It("snaps the chase camera to the new pose on ResetTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		Ship->ResetTo(FTransform(FRotator(0.0, 90.0, 0.0), FVector(100000.0, 0.0, 0.0)));
		TickShipAndArm(1.f / 60.f);
		TestTrue(*FString::Printf(TEXT("14 m behind the turned nose at once: %s"), *CameraOffset().ToString()),
			CameraOffset().Equals(FVector(0.0, -1400.0, 250.0), 1e-2));
		TestEqual(TEXT("looks at the ship"), AngleDeg(CameraForward(), -CameraOffset()), 0.0, 1e-3);
	});

	It("goes back to the spring arm when bChaseCamera is turned off", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		UFlightControlTuning* Tuning = GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		Tuning->Control.bChaseCamera = false;
		TickShipAndArm(1.f / 60.f);
		TestFalse(TEXT("not chasing"), Arm->IsChasing());
		TestFalse(TEXT("the chase camera resets, so turning it on again snaps"), Arm->GetChaseCamera().bStarted);
		TestEqual(TEXT("the spring arm looks along the nose again"), AngleDeg(CameraForward(), Ship->GetFlightForward()), 0.0, 1e-3);
	});

	It("snaps the spring arm onto the ship when bChaseCamera is turned off after the ship has moved", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// While chasing, the spring arm's own lag state is never updated: turning the switch off must not ease the camera
		// in from wherever the spring arm last ran (here the spawn, 1 km behind).
		UFlightControlTuning* Tuning = GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		Ship->ResetTo(FTransform(FVector(100000.0, 0.0, 0.0)));
		TickShipAndArm(1.f / 60.f);
		Tuning->Control.bChaseCamera = false;
		TickShipAndArm(1.f / 60.f);
		TestTrue(*FString::Printf(TEXT("the spring arm's 14 m back, 2.5 m up at once: %s"), *CameraOffset().ToString()),
			CameraOffset().Equals(FVector(-1400.0, 0.0, 250.0), 1.0));
		TestEqual(TEXT("looking along the nose"), AngleDeg(CameraForward(), Ship->GetFlightForward()), 0.0, 1e-2);
		// And it lags again from the next frame: a 1 m move is only partly followed.
		const FVector Before = Ship->GetActorLocation();
		Ship->SetActorLocation(Before + FVector(100.0, 0.0, 0.0));
		TickShipAndArm(1.f / 60.f);
		TestTrue(*FString::Printf(TEXT("lagging again: %s"), *CameraOffset().ToString()), CameraOffset().X < -1400.0 - 1.0);
	});

	It("turns the chase camera's boom with the free look", [this]()
	{
		if (!Ship)
		{
			return;
		}
		GiveTuning(true);
		// Full right stick for 90 / FreeLookStickRate s: the free look's yaw is 90 deg, and the camera swings to the left.
		FFlightRawInput Raw;
		Raw.LookStick = FVector2D(1.0, 0.0);
		const float Dt = 90.f / Ship->GetControlParams().FreeLookStickRate;
		FlightShipTest::Input(Ship, Raw, Dt);
		if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
		{
			Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		}
		TestTrue(*FString::Printf(TEXT("on the left, still 2.5 m up: %s"), *CameraOffset().ToString()),
			CameraOffset().Equals(FVector(0.0, -1400.0, 250.0), 0.5));
		TestEqual(TEXT("looks at the ship"), AngleDeg(CameraForward(), -CameraOffset()), 0.0, 1e-2);
	});

	It("turns the chase camera all the way round with free look limits of 180", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightControlTuning* Tuning = GiveTuning(true);
		Tuning->Control.FreeLookYawLimit = 180.f;
		Tuning->Control.FreeLookPitchLimit = 180.f;
		// Full right stick for 270 / FreeLookStickRate s: 270 deg right is 90 left, and the camera ends on the right.
		FFlightRawInput Raw;
		Raw.LookStick = FVector2D(1.0, 0.0);
		const float Dt = 270.f / Ship->GetControlParams().FreeLookStickRate;
		FlightShipTest::Input(Ship, Raw, Dt);
		if (USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>())
		{
			Arm->TickComponent(Dt, LEVELTICK_All, nullptr);
		}
		TestEqual(TEXT("the free look reads -90"), Ship->GetTelemetry().FreeLookOffset.X, -90.0, 1e-2);
		TestTrue(*FString::Printf(TEXT("on the right, still 2.5 m up: %s"), *CameraOffset().ToString()),
			CameraOffset().Equals(FVector(0.0, 1400.0, 250.0), 0.5));
		TestEqual(TEXT("looks at the ship"), AngleDeg(CameraForward(), -CameraOffset()), 0.0, 1e-2);
	});

	It("snaps the chase camera to the new pose on TeleportTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		Ship->TeleportTo(FTransform(FRotator(0.0, 180.0, 0.0), FVector(-50000.0, 0.0, 0.0)));
		TickShipAndArm(1.f / 60.f);
		TestTrue(*FString::Printf(TEXT("14 m behind the reversed nose at once: %s"), *CameraOffset().ToString()),
			CameraOffset().Equals(FVector(1400.0, 0.0, 250.0), 1e-2));
	});

	It("moves the chase camera with a world origin shift", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		const FVector Before = Arm->GetChaseCamera().LocationCm;
		const FVector BoomBefore = Arm->GetChaseCamera().PreviousBoomPointCm;
		const FVector CameraBefore = Arm->GetChaseCamera().CameraLocationCm;
		TestTrue(TEXT("the first update set the spring's target"), BoomBefore.Equals(Before, 1e-6));
		Arm->ApplyWorldOffset(FVector(1000.0, -2000.0, 300.0), false);
		TestTrue(TEXT("the lagged location moves with the world"),
			Arm->GetChaseCamera().LocationCm.Equals(Before + FVector(1000.0, -2000.0, 300.0), 1e-6));
		TestTrue(TEXT("so does the spring's target, or the shift would read as a huge speed"),
			Arm->GetChaseCamera().PreviousBoomPointCm.Equals(BoomBefore + FVector(1000.0, -2000.0, 300.0), 1e-6));
		TestTrue(TEXT("and the camera's own, free-looked location"),
			Arm->GetChaseCamera().CameraLocationCm.Equals(CameraBefore + FVector(1000.0, -2000.0, 300.0), 1e-6));
	});

	It("eases the camera FOV toward the last override and back to the flight's own FOV", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("camera"), Camera))
		{
			return;
		}

		Ship->SetFOVOverride(TEXT("Aim"), 75.f);
		TickShip(2.f);
		TestEqual(TEXT("eased to the aim override"), Camera->FieldOfView, 75.f, 0.5f);

		Ship->SetFOVOverride(TEXT("Boost"), 120.f);
		float OverrideFOV = 0.f;
		TestTrue(TEXT("boost active"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("boost value"), OverrideFOV, 120.f);

		Ship->SetFOVOverride(TEXT("Aim"), 75.f);
		TestTrue(TEXT("aim active again"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("setting a reason again makes it the last one"), OverrideFOV, 75.f);

		Ship->ClearFOVOverride(TEXT("Aim"));
		TestTrue(TEXT("boost active after the aim is cleared"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("boost value after the aim is cleared"), OverrideFOV, 120.f);

		Ship->ClearFOVOverride(TEXT("Boost"));
		TestFalse(TEXT("no override left"), Ship->GetFOVOverride(OverrideFOV));
		// Clearing a reason that is not set is not an error and changes nothing.
		Ship->ClearFOVOverride(TEXT("Aim"));
		TestFalse(TEXT("still no override"), Ship->GetFOVOverride(OverrideFOV));
		TickShip(2.f);
		TestEqual(TEXT("back to the flight's own FOV"), Camera->FieldOfView, Ship->GetControlParams().BaseFOV, 0.5f);
	});

	It("keeps the overrides across ResetTo and TeleportTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UCameraComponent* Camera = Ship->FindComponentByClass<UCameraComponent>();
		if (!TestNotNull(TEXT("camera"), Camera))
		{
			return;
		}
		Ship->SetFOVOverride(TEXT("Aim"), 75.f);

		Ship->ResetTo(FTransform::Identity);
		float OverrideFOV = 0.f;
		TestTrue(TEXT("kept across ResetTo"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("value after ResetTo"), OverrideFOV, 75.f);
		// The kept override must also reach the view, not only be reported.
		TickShip(2.f);
		TestEqual(TEXT("the component FOV after ResetTo"), Camera->FieldOfView, 75.f, 0.5f);

		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.f, 0.f, 0.f)));
		TestTrue(TEXT("kept across TeleportTo"), Ship->GetFOVOverride(OverrideFOV));
		TestEqual(TEXT("value after TeleportTo"), OverrideFOV, 75.f);
	});

	It("flies the chase camera without inertia while any reason blocks it, across ResetTo and TeleportTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UFlightChaseArmComponent* Arm = Ship->FindComponentByClass<UFlightChaseArmComponent>();
		if (!TestNotNull(TEXT("chase arm"), Arm))
		{
			return;
		}
		GiveTuning(true);
		TickShipAndArm(1.f / 60.f);
		TestFalse(TEXT("inertia by default"), Arm->GetChaseCamera().bInertiaBlocked);

		// Aim twice: one unblock lifts it, as for the other reasons.
		Ship->BlockCameraInertia(TEXT("Aim"));
		Ship->BlockCameraInertia(TEXT("Menu"));
		Ship->BlockCameraInertia(TEXT("Aim"));
		TickShipAndArm(1.f / 60.f);
		TestTrue(TEXT("blocked"), Ship->IsCameraInertiaBlocked());
		TestTrue(TEXT("the chase camera flies without inertia"), Arm->GetChaseCamera().bInertiaBlocked);

		Ship->ResetTo(FTransform::Identity);
		Ship->TeleportTo(FTransform(FRotator::ZeroRotator, FVector(1000.f, 0.f, 0.f)));
		TickShipAndArm(1.f / 60.f);
		TestTrue(TEXT("kept across ResetTo and TeleportTo"), Arm->GetChaseCamera().bInertiaBlocked);

		Ship->UnblockCameraInertia(TEXT("Aim"));
		TickShipAndArm(1.f / 60.f);
		TestTrue(TEXT("still blocked by the other reason"), Arm->GetChaseCamera().bInertiaBlocked);

		Ship->UnblockCameraInertia(TEXT("Menu"));
		TickShipAndArm(1.f / 60.f);
		TestFalse(TEXT("unblocked"), Ship->IsCameraInertiaBlocked());
		TestFalse(TEXT("the chase camera has its inertia back"), Arm->GetChaseCamera().bInertiaBlocked);
	});

	It("logs an unblock of a camera inertia reason that is not set once per reason, and nothing for an active one", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		const FString TypoLine = FString::Printf(TEXT("UnblockCameraInertia: no camera inertia block for reason '%s'"), *Typo.ToString());
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->UnblockCameraInertia(Typo);
		Ship->UnblockCameraInertia(Typo);
		TestEqual(TEXT("two unblocks of the same unknown reason log one line"), Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->BlockCameraInertia(TEXT("Aim"));
		Ship->UnblockCameraInertia(TEXT("Aim"));
		TestEqual(TEXT("lifting an active block logs nothing"), Capture.LinesContaining(ELogVerbosity::Log, TEXT("UnblockCameraInertia:")).Num(), 1);
		TestFalse(TEXT("no block left"), Ship->IsCameraInertiaBlocked());
	});

	It("logs a clear of a reason that is not set once per reason, naming the reason", [this]()
	{
		if (!Ship)
		{
			return;
		}
		// A clear of a reason nobody set changes nothing and says so the first time, so a typo in the reason shows up in
		// the log while a clear that runs every frame does not flood it. The log remembers reasons for the whole process,
		// so these two are unique to this run.
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		const FName OtherTypo = FlightShipTest::UniqueReason(TEXT("OtherTypo"));
		const FString TypoLine = FString::Printf(TEXT("ClearFOVOverride: no FOV override for reason '%s'"), *Typo.ToString());
		const FString OtherTypoLine = FString::Printf(TEXT("ClearFOVOverride: no FOV override for reason '%s'"), *OtherTypo.ToString());
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));

		Ship->ClearFOVOverride(Typo);
		TestEqual(TEXT("the first clear logs the line"), Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->ClearFOVOverride(Typo);
		Ship->ClearFOVOverride(Typo);
		TestEqual(TEXT("a second and third clear of the same reason log nothing more"),
			Capture.LinesContaining(ELogVerbosity::Log, TypoLine).Num(), 1);

		Ship->ClearFOVOverride(OtherTypo);
		TestEqual(TEXT("another reason logs its own line"), Capture.LinesContaining(ELogVerbosity::Log, OtherTypoLine).Num(), 1);
		TestEqual(TEXT("two lines in all"), Capture.LinesContaining(ELogVerbosity::Log, TEXT("ClearFOVOverride:")).Num(), 2);
		float OverrideFOV = 0.f;
		TestFalse(TEXT("no override"), Ship->GetFOVOverride(OverrideFOV));
	});

	It("says nothing when a clear lifts an active override", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetFOVOverride(TEXT("Aim"), 75.f);
		const FName Typo = FlightShipTest::UniqueReason(TEXT("Typo"));
		FlightShipTest::FLogCapture Capture(TEXT("LogFlightControl"));
		Ship->ClearFOVOverride(TEXT("Aim"));
		// The unknown clear after it is the positive control: the capture works, and the active clear wrote no
		// ClearFOVOverride line at all — not merely none naming its reason. A success log in another wording fails. Its
		// reason is unique to this run, because the log says each unknown reason once per process.
		Ship->ClearFOVOverride(Typo);
		const TArray<FlightShipTest::FLogCapture::FLine> Clears =
			Capture.LinesContaining(ELogVerbosity::Log, TEXT("ClearFOVOverride:"));
		TestEqual(TEXT("only the unknown reason wrote a ClearFOVOverride line"), Clears.Num(), 1);
		TestTrue(TEXT("the one line is the unknown reason's"),
			Clears.Num() == 1 && Clears[0].Text.Contains(FString::Printf(TEXT("reason '%s'"), *Typo.ToString())));
		float OverrideFOV = 0.f;
		TestFalse(TEXT("no override left"), Ship->GetFOVOverride(OverrideFOV));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

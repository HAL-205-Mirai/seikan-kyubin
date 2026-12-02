#include "Misc/AutomationTest.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoLaunchModule.h"
#include "Cargo/CargoRing.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Ship/SKKBShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoRingSpec, "SKKB.Cargo.Ring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	/** A bare test world does not begin play on its own, so the ring's BeginPlay is dispatched here. */
	ACargoRing* SpawnRing(const int32 InitialCount, const int32 Capacity = 5)
	{
		ACargoRing* Ring = World->SpawnActor<ACargoRing>(FVector(300.0, -200.0, 50.0), FRotator(0.0, 30.0, 0.0));
		Ring->InitialCount = InitialCount;
		Ring->Capacity = Capacity;
		Ring->OrbitSpeedDegS = 0.f;
		Ring->DispatchBeginPlay();
		return Ring;
	}

	float AngleOf(const ACargoRing* Ring, const int32 Index)
	{
		float Deg = -1.f;
		TestTrue(FString::Printf(TEXT("slot %d is valid"), Index), Ring->GetSlotAngleDeg(Index, Deg));
		return Deg;
	}

	void FinishRespace(ACargoRing* Ring)
	{
		Ring->StepRing(Ring->RespaceS + 0.01f);
	}

	/** The world direction of AngleDeg in the ring's tilted orbit plane, before the spin. */
	FVector GetRingDirection(const ACargoRing* Ring, const float AngleDeg) const
	{
		const float AngleRad = FMath::DegreesToRadians(AngleDeg);
		const FQuat Plane = Ring->GetActorQuat() * Ring->OrbitPlaneRotation.Quaternion();
		return Plane.RotateVector(FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.0));
	}

	FVector GetAimAtRingDeg(const ACargoRing* Ring, const float AngleDeg) const
	{
		return Ring->GetOrbitRoot()->GetComponentLocation() + GetRingDirection(Ring, AngleDeg) * 5000.0;
	}

	FVector GetDirectionFromCentre(const ACargoRing* Ring, const ACargoActor* Cargo) const
	{
		return (Cargo->GetActorLocation() - Ring->GetOrbitRoot()->GetComponentLocation()).GetSafeNormal();
	}

	void TestAngle(const TCHAR* What, const float Actual, const float Expected)
	{
		TestTrue(FString::Printf(TEXT("%s: %.3f is %.3f"), What, Actual, Expected),
			FMath::Abs(FMath::FindDeltaAngleDegrees(Actual, Expected)) < 0.01f);
	}

	ASKKBShipPawn* Ship = nullptr;
	static constexpr float ShipYawDeg = 45.f;

	ACargoRing* SetRingLags(const float PositionSpringHz, const float PitchLagS, const float RollLagS)
	{
		ACargoRing* Ring = Ship->GetCargoRing();
		Ring->PositionSpringHz = PositionSpringHz;
		Ring->PositionDampingRatio = 0.6f;
		Ring->PitchLagS = PitchLagS;
		Ring->RollLagS = RollLagS;
		return Ring;
	}

	/** The ring's rotation against the ship's flight direction. */
	FRotator GetRingTilt(const ACargoRing* Ring) const
	{
		return (Ship->GetActorQuat().Inverse() * Ring->GetActorQuat()).Rotator();
	}

	FVector GetPointLocation() const
	{
		return Ship->GetAttachPoint(ESKKBAttachPoint::CargoRing)->GetComponentLocation();
	}

	double GetRingDistanceFromPoint(const ACargoRing* Ring) const
	{
		return FVector::Dist(Ring->GetActorLocation(), GetPointLocation());
	}

	/**
	 * Flies the ship at Velocity for Frames frames of 1/60 s, stepping the ring after each; 0 frames only steps the ring
	 * once with no time. The test world never steps physics, so the ship moves by hand at the velocity its body reports.
	 * Returns the ring's farthest distance from its point.
	 */
	double FlyShip(ACargoRing* Ring, const FVector& Velocity, const int32 Frames)
	{
		// The bare ship's body has no mesh and so no physics body to hold a velocity; the engine's cube gives it one.
		if (!Ship->GetBody()->HasValidPhysicsState())
		{
			Ship->GetBody()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		}
		Ship->GetBody()->SetPhysicsLinearVelocity(Velocity);
		TestTrue(FString::Printf(TEXT("ship velocity %s"), *Ship->GetVelocity().ToString()), Ship->GetVelocity().Equals(Velocity, 0.01));
		if (Frames == 0)
		{
			Ring->StepRing(0.f);
			return GetRingDistanceFromPoint(Ring);
		}
		double Farthest = 0.0;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Ship->AddActorWorldOffset(Velocity / 60.0);
			Ring->StepRing(1.f / 60.f);
			Farthest = FMath::Max(Farthest, GetRingDistanceFromPoint(Ring));
		}
		return Farthest;
	}

	/** A free cargo at Location, twice the default size, tumbled off its held rotation. */
	ACargoActor* SpawnFreeCargo(const FVector& Location)
	{
		ACargoActor* Free = World->SpawnActor<ACargoActor>(Location, FRotator::ZeroRotator);
		Free->SetDefinition(nullptr, 2.f);
		FCargoOrbit StayHere;
		StayHere.CentreCm = Location;
		FCargoSpin Tumble;
		Tumble.SpinAxis = FVector::ForwardVector;
		Tumble.SpinDeg = 70.f;
		Free->StartFloating(StayHere, Tumble);
		return Free;
	}

	TArray<AActor*> FindCargoInBox(const FVector& Centre, const double HalfEdgeCm) const
	{
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Centre, FQuat::Identity,
			FCollisionObjectQueryParams(ACargoActor::CollisionChannel), FCollisionShape::MakeBox(FVector(HalfEdgeCm)));
		TArray<AActor*> Found;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			Found.AddUnique(Overlap.GetActor());
		}
		return Found;
	}

END_DEFINE_SPEC(FCargoRingSpec)

void FCargoRingSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	Describe("count", [this]()
	{
		It("clamps InitialCount above Capacity to Capacity", [this]()
		{
			TestEqual(TEXT("held"), SpawnRing(9, 5)->GetHeldCount(), 5);
		});

		It("clamps a negative InitialCount to zero", [this]()
		{
			TestEqual(TEXT("held"), SpawnRing(-3)->GetHeldCount(), 0);
		});

		It("adds only up to Capacity and returns how many were added", [this]()
		{
			ACargoRing* Ring = SpawnRing(3, 5);
			TestEqual(TEXT("added"), Ring->AddCargo(4), 2);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 5);
			TestEqual(TEXT("added when full"), Ring->AddCargo(1), 0);
		});
	});

	Describe("slot angles", [this]()
	{
		It("spreads three cargo at 0, 120 and 240 degrees", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			TestAngle(TEXT("slot 0"), AngleOf(Ring, 0), 0.f);
			TestAngle(TEXT("slot 1"), AngleOf(Ring, 1), 120.f);
			TestAngle(TEXT("slot 2"), AngleOf(Ring, 2), 240.f);
		});

		It("re-spaces the rest to 0 and 180 degrees after the middle one leaves", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			TestTrue(TEXT("removed"), Ring->RemoveCargoAt(1));
			TestAngle(TEXT("slot 1 before the slide"), AngleOf(Ring, 1), 240.f);
			FinishRespace(Ring);
			TestAngle(TEXT("slot 0"), AngleOf(Ring, 0), 0.f);
			TestAngle(TEXT("slot 1"), AngleOf(Ring, 1), 180.f);
		});

		It("continues from the drawn angle when a cargo leaves in the middle of a slide", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			Ring->RemoveCargoAt(3);
			Ring->StepRing(Ring->RespaceS * 0.5f);
			const float Slot2Drawn = AngleOf(Ring, 2);
			TestTrue(TEXT("slot 2 is between 180 and 240"), Slot2Drawn > 180.f && Slot2Drawn < 240.f);

			Ring->RemoveCargoAt(0);
			TestAngle(TEXT("the same cargo, now slot 1, right after"), AngleOf(Ring, 1), Slot2Drawn);
			FinishRespace(Ring);
			TestAngle(TEXT("slot 1 at the end"), AngleOf(Ring, 1), 180.f);
		});

		It("turns the short way across 0 degrees", [this]()
		{
			TestEqual(TEXT("350 to 10"), ACargoRing::GetShortestTargetDeg(350.f, 10.f), 370.f, 0.01f);
			TestEqual(TEXT("10 to 350"), ACargoRing::GetShortestTargetDeg(10.f, 350.f), -10.f, 0.01f);
		});

		It("puts each cargo at its angle on the radius, unturned and unscaled", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			const ACargoActor* Cargo = Ring->GetCargoAt(1);
			TestNotNull(TEXT("cargo 1"), Cargo);
			TestTrue(TEXT("on the orbit root"), Cargo->GetRootComponent()->GetAttachParent() == Ring->GetOrbitRoot());
			const FTransform Relative = Cargo->GetRootComponent()->GetRelativeTransform();
			TestTrue(TEXT("at 90 degrees on the radius"), Relative.GetLocation().Equals(FVector(0.0, Ring->RadiusCm, 0.0), 0.01));
			TestTrue(TEXT("unturned"), Relative.GetRotation().Equals(FQuat::Identity));
			TestTrue(TEXT("unscaled"), Relative.GetScale3D().Equals(FVector::OneVector));
		});
	});

	Describe("invalid index", [this]()
	{
		It("refuses to remove below 0 or past the last cargo and changes nothing", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			TestFalse(TEXT("remove -1"), Ring->RemoveCargoAt(-1));
			TestFalse(TEXT("remove 3"), Ring->RemoveCargoAt(3));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 3);
			TestAngle(TEXT("slot 2"), AngleOf(Ring, 2), 240.f);
		});

		It("has no angle and no cargo for an invalid index", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			float Deg = 0.f;
			TestFalse(TEXT("angle -1"), Ring->GetSlotAngleDeg(-1, Deg));
			TestFalse(TEXT("angle 2"), Ring->GetSlotAngleDeg(2, Deg));
			TestNull(TEXT("cargo 2"), Ring->GetCargoAt(2));
		});
	});

	Describe("spin", [this]()
	{
		It("turns the orbit root, not the slots, and only the cargo's mesh spins", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->OrbitSpeedDegS = 90.f;
			Ring->StepRing(0.5f);
			TestEqual(TEXT("orbit yaw"), Ring->GetOrbitRoot()->GetRelativeRotation().Yaw, 45.0, 0.01);
			TestAngle(TEXT("slot 1 keeps its angle"), AngleOf(Ring, 1), 180.f);

			ACargoActor* Cargo = Ring->GetCargoAt(0);
			static_cast<AActor*>(Cargo)->Tick(0.5f);
			TestFalse(TEXT("mesh turned"), Cargo->GetMesh()->GetRelativeRotation().IsNearlyZero());
			TestTrue(TEXT("actor unturned"), Cargo->GetRootComponent()->GetRelativeRotation().IsNearlyZero());
		});

		It("turns the other way for a negative speed", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->OrbitSpeedDegS = -90.f;
			Ring->StepRing(0.5f);
			TestEqual(TEXT("orbit yaw"), Ring->GetOrbitRoot()->GetRelativeRotation().Yaw, -45.0, 0.01);
		});
	});

	Describe("tuning", [this]()
	{
		It("moves the held cargo to a new radius on the next step", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			Ring->RadiusCm = 300.f;
			Ring->StepRing(0.01f);
			const FVector Location = Ring->GetCargoAt(1)->GetRootComponent()->GetRelativeLocation();
			TestTrue(*FString::Printf(TEXT("cargo 1 at %s"), *Location.ToString()), Location.Equals(FVector(0.0, 300.0, 0.0), 0.01));
		});

		It("scales the cargo's edge by CargoScale", [this]()
		{
			ACargoRing* Ring = World->SpawnActor<ACargoRing>();
			Ring->InitialCount = 1;
			Ring->CargoScale = 2.f;
			Ring->DispatchBeginPlay();
			const UStaticMeshComponent* Mesh = Ring->GetCargoAt(0)->GetMesh();
			const double LongestSideCm = Mesh->GetStaticMesh()->GetBoundingBox().GetSize().GetMax() * Mesh->GetComponentScale().GetMax();
			TestEqual(TEXT("longest side"), LongestSideCm, 100.0, 0.01);
		});

		It("re-applies a changed CargoScale to the held cargo on the next step", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->CargoScale = 3.f;
			Ring->StepRing(0.01f);
			const UStaticMeshComponent* Mesh = Ring->GetCargoAt(1)->GetMesh();
			const double LongestSideCm = Mesh->GetStaticMesh()->GetBoundingBox().GetSize().GetMax() * Mesh->GetComponentScale().GetMax();
			TestEqual(TEXT("longest side"), LongestSideCm, 150.0, 0.01);
		});
	});

	Describe("destroyed cargo", [this]()
	{
		It("drops a cargo destroyed from outside and re-spaces the rest instead of crashing", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			Ring->GetCargoAt(1)->Destroy();
			Ring->StepRing(0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);
			FinishRespace(Ring);
			TestAngle(TEXT("slot 1"), AngleOf(Ring, 1), 180.f);
		});
	});

	Describe("launch", [this]()
	{
		const UCargoDefinition* Numbers = GetDefault<UCargoDefinition>();

		It("flies a held cargo straight at the aim point at LaunchSpeed, off the ring", [this, Numbers]()
		{
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>(FVector(100.0, 0.0, 0.0), FRotator::ZeroRotator);
			const FVector AimPoint(100.0, 5000.0, 300.0);
			const FVector Direction = (AimPoint - Cargo->GetActorLocation()).GetSafeNormal();
			TestTrue(TEXT("launched"), Cargo->Launch(AimPoint, FVector::ZeroVector));
			TestTrue(TEXT("flying"), Cargo->GetState() == ECargoState::Flying);
			TestTrue(TEXT("simulating"), Cargo->GetRootComponent()->IsSimulatingPhysics());
			TestTrue(FString::Printf(TEXT("velocity %s"), *Cargo->GetVelocity().ToString()),
				Cargo->GetVelocity().Equals(Direction * Numbers->LaunchSpeed, 1.0));
		});

		It("keeps only the ship's velocity along the aim line", [this, Numbers]()
		{
			const FVector AimPoint(5000.0, 0.0, 0.0);
			ACargoActor* Sideways = World->SpawnActor<ACargoActor>();
			Sideways->Launch(AimPoint, FVector(0.0, 3000.0, 0.0));
			TestTrue(TEXT("sideways ship velocity is dropped"), Sideways->GetVelocity().Equals(FVector(Numbers->LaunchSpeed, 0.0, 0.0), 1.0));

			ACargoActor* Forward = World->SpawnActor<ACargoActor>();
			Forward->Launch(AimPoint, FVector(1000.0, 3000.0, 0.0));
			TestTrue(TEXT("forward ship velocity is added"), Forward->GetVelocity().Equals(FVector(Numbers->LaunchSpeed + 1000.0, 0.0, 0.0), 1.0));

			ACargoActor* Backward = World->SpawnActor<ACargoActor>();
			Backward->Launch(AimPoint, FVector(-1.e5, 0.0, 0.0));
			TestTrue(TEXT("never below MinimumLaunchSpeed"), Backward->GetVelocity().Equals(FVector(Numbers->MinimumLaunchSpeed, 0.0, 0.0), 1.0));
		});

		It("refuses a second launch and an aim point on the cargo", [this]()
		{
			ACargoActor* Cargo = World->SpawnActor<ACargoActor>();
			TestFalse(TEXT("aim on the cargo"), Cargo->Launch(Cargo->GetActorLocation(), FVector::ZeroVector));
			TestTrue(TEXT("still held"), Cargo->GetState() == ECargoState::Held);
			TestTrue(TEXT("first launch"), Cargo->Launch(FVector(5000.0, 0.0, 0.0), FVector::ZeroVector));
			TestFalse(TEXT("second launch"), Cargo->Launch(FVector(5000.0, 0.0, 0.0), FVector::ZeroVector));
		});

		It("launches the cargo on the aim's side from a still ring and keeps it alive off the ring", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			ACargoActor* Ahead = Ring->GetCargoAt(0);
			Ring->QueueLaunch(Ring->GetActorLocation() + Ring->GetActorForwardVector() * 5000.0);
			Ring->StepRing(0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);
			TestTrue(TEXT("the cargo at 0 degrees left"), IsValid(Ahead) && Ahead->GetState() == ECargoState::Flying);
			TestNull(TEXT("off the ring"), Ahead->GetRootComponent()->GetAttachParent());
			FinishRespace(Ring);
			TestAngle(TEXT("the rest re-space"), AngleOf(Ring, 1), 180.f);
		});

		It("launches the cargo nearest the aim's direction from where it is", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			Ring->OrbitSpeedDegS = 90.f;
			ACargoActor* Nearest = Ring->GetCargoAt(0);
			Ring->QueueLaunch(GetAimAtRingDeg(Ring, 30.f));
			Ring->StepRing(0.f);
			TestTrue(TEXT("the cargo at 0 degrees left"), Nearest->GetState() == ECargoState::Flying);
			TestTrue(TEXT("from where it was"), GetDirectionFromCentre(Ring, Nearest).Equals(GetRingDirection(Ring, 0.f), 1.e-3));
		});

		It("measures the aim's direction in the tilted orbit plane", [this]()
		{
			// Unturned by the actor alone, the 60 degree tilt would read the aim at 40 degrees as 59, nearer slot 1.
			ACargoRing* Ring = SpawnRing(4);
			Ring->OrbitSpeedDegS = 90.f;
			Ring->OrbitPlaneRotation = FRotator(60.0, 0.0, 0.0);
			ACargoActor* Nearest = Ring->GetCargoAt(0);
			Ring->QueueLaunch(GetAimAtRingDeg(Ring, 40.f));
			Ring->StepRing(0.f);
			TestTrue(TEXT("the cargo at 0 degrees left"), Nearest->GetState() == ECargoState::Flying);
			TestTrue(TEXT("from the tilted ring"), GetDirectionFromCentre(Ring, Nearest).Equals(GetRingDirection(Ring, 0.f), 1.e-3));
		});

		It("breaks a tie towards the cargo the spin carries to the aim's direction", [this]()
		{
			// The aim at 45 degrees is as near slot 0 (0) as slot 1 (90).
			ACargoRing* Clockwise = SpawnRing(4);
			Clockwise->OrbitSpeedDegS = 90.f;
			ACargoActor* Left = Clockwise->GetCargoAt(0);
			Clockwise->QueueLaunch(GetAimAtRingDeg(Clockwise, 45.f));
			Clockwise->StepRing(0.f);
			TestTrue(TEXT("clockwise launches slot 0"), Left->GetState() == ECargoState::Flying);

			ACargoRing* Anticlockwise = SpawnRing(4);
			Anticlockwise->OrbitSpeedDegS = -90.f;
			ACargoActor* Right = Anticlockwise->GetCargoAt(1);
			Anticlockwise->QueueLaunch(GetAimAtRingDeg(Anticlockwise, 45.f));
			Anticlockwise->StepRing(0.f);
			TestTrue(TEXT("anticlockwise launches slot 1"), Right->GetState() == ECargoState::Flying);
		});

		It("launches from behind the ship for an aim behind it, away from the ship", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			Ring->OrbitSpeedDegS = 90.f;
			ACargoActor* Behind = Ring->GetCargoAt(2);
			Ring->QueueLaunch(GetAimAtRingDeg(Ring, 180.f));
			Ring->StepRing(0.f);
			TestTrue(TEXT("the cargo behind left"), Behind->GetState() == ECargoState::Flying);
			TestTrue(TEXT("flies away from the ship"), FVector::DotProduct(Behind->GetVelocity(), Ring->GetActorForwardVector()) < 0.0);
		});

		It("merges requests in one step and drops requests during the cooldown", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			Ring->LaunchCooldownS = 0.3f;
			const FVector AimPoint = Ring->GetActorLocation() + Ring->GetActorForwardVector() * 5000.0;
			Ring->QueueLaunch(AimPoint);
			Ring->QueueLaunch(AimPoint);
			Ring->StepRing(0.01f);
			TestEqual(TEXT("one launch for two requests"), Ring->GetHeldCount(), 3);

			Ring->QueueLaunch(AimPoint);
			Ring->StepRing(0.1f);
			TestEqual(TEXT("dropped during the cooldown"), Ring->GetHeldCount(), 3);
			Ring->StepRing(0.25f);
			TestEqual(TEXT("not kept for after the cooldown"), Ring->GetHeldCount(), 3);

			Ring->QueueLaunch(AimPoint);
			Ring->StepRing(0.01f);
			TestEqual(TEXT("launches after the cooldown"), Ring->GetHeldCount(), 2);
		});

		It("launches one cargo per volley aim point on one step, under one cooldown", [this]()
		{
			ACargoRing* Ring = SpawnRing(4);
			Ring->LaunchCooldownS = 0.3f;
			const FVector Forward = Ring->GetActorLocation() + Ring->GetActorForwardVector() * 5000.0;
			const FVector Right = Ring->GetActorLocation() + Ring->GetActorRightVector() * 5000.0;
			Ring->QueueVolley({ Forward, Right, Forward });
			Ring->StepRing(0.01f);
			TestEqual(TEXT("three launched at once"), Ring->GetHeldCount(), 1);

			Ring->QueueVolley({ Forward });
			Ring->StepRing(0.1f);
			TestEqual(TEXT("the volley's cooldown drops the next request"), Ring->GetHeldCount(), 1);
		});

		It("drops volley aim points past the held count", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			const FVector AimPoint = Ring->GetActorLocation() + Ring->GetActorForwardVector() * 5000.0;
			Ring->QueueVolley({ AimPoint, AimPoint, AimPoint });
			Ring->StepRing(0.01f);
			TestEqual(TEXT("both held cargo launched"), Ring->GetHeldCount(), 0);
		});

		It("does nothing on an empty ring", [this]()
		{
			ACargoRing* Ring = SpawnRing(0);
			Ring->QueueLaunch(FVector(5000.0, 0.0, 0.0));
			Ring->StepRing(0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
		});
	});

	Describe("pickup", [this]()
	{
		It("blends a free cargo into the last slot, the held size and the held spin while the ring spins", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->OrbitSpeedDegS = 90.f;
			const FVector HeldScale = Ring->GetCargoAt(0)->GetMesh()->GetRelativeScale3D();
			const FVector Start(3000.0, 0.0, 0.0);
			ACargoActor* Free = SpawnFreeCargo(Start);
			TestFalse(TEXT("starts larger than held"), Free->GetMesh()->GetRelativeScale3D().Equals(HeldScale));

			TestTrue(TEXT("picked up"), Ring->PickUp(*Free));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 3);
			TestTrue(TEXT("held state"), Free->GetState() == ECargoState::Held);
			TestFalse(TEXT("glow hidden once held"), Free->GetGlowShell()->IsVisible());
			TestTrue(TEXT("on the orbit root"), Free->GetRootComponent()->GetAttachParent() == Ring->GetOrbitRoot());
			TestTrue(TEXT("no jump on pickup"), Free->GetActorLocation().Equals(Start, 0.01));

			constexpr int32 Frames = 60;
			const float StepS = (FMath::Max(Ring->PickupBlendS, Ring->RespaceS) + 0.1f) / Frames;
			static_cast<AActor*>(Free)->Tick(StepS);
			Ring->StepRing(StepS);
			const double FirstStepCm = FVector::Dist(Free->GetActorLocation(), Start);
			TestTrue(FString::Printf(TEXT("first step %.2f cm is a small part of the way"), FirstStepCm), FirstStepCm < 100.0);
			for (int32 Frame = 1; Frame < Frames; ++Frame)
			{
				static_cast<AActor*>(Free)->Tick(StepS);
				Ring->StepRing(StepS);
			}

			const FTransform Relative = Free->GetRootComponent()->GetRelativeTransform();
			const double AngleRad = FMath::DegreesToRadians(240.0);
			const FVector Slot(Ring->RadiusCm * FMath::Cos(AngleRad), Ring->RadiusCm * FMath::Sin(AngleRad), 0.0);
			TestTrue(FString::Printf(TEXT("at slot 2: %s"), *Relative.GetLocation().ToString()), Relative.GetLocation().Equals(Slot, 0.01));
			TestTrue(TEXT("actor unturned on the ring"), Relative.GetRotation().Equals(FQuat::Identity, 1.e-4));
			TestTrue(TEXT("held size"), Free->GetMesh()->GetRelativeScale3D().Equals(HeldScale, 1.e-4));
			const FRotator MeshRotation = Free->GetMesh()->GetRelativeRotation();
			TestTrue(FString::Printf(TEXT("held spin only: %s"), *MeshRotation.ToString()),
				FMath::IsNearlyZero(MeshRotation.Pitch, 0.01) && FMath::IsNearlyZero(MeshRotation.Roll, 0.01));
			TestFalse(TEXT("the ring kept spinning"), Ring->GetOrbitRoot()->GetRelativeRotation().IsNearlyZero());
		});

		It("leaves a free cargo floating when the ring is full", [this]()
		{
			ACargoRing* Ring = SpawnRing(5, 5);
			ACargoActor* Free = SpawnFreeCargo(FVector(3000.0, 0.0, 0.0));
			TestTrue(TEXT("full"), Ring->IsFull());
			TestFalse(TEXT("refused"), Ring->PickUp(*Free));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 5);
			TestTrue(TEXT("still floating"), Free->GetState() == ECargoState::Floating);
			TestNull(TEXT("not attached"), Free->GetRootComponent()->GetAttachParent());
		});

		It("finds floating cargo with a Cargo object query, and not once it is held", [this]()
		{
			ACargoRing* Ring = SpawnRing(1);
			const FVector At(3000.0, 0.0, 0.0);
			ACargoActor* Free = SpawnFreeCargo(At);
			TestTrue(TEXT("floating cargo found"), FindCargoInBox(At, 100.0).Contains(Free));
			TestEqual(TEXT("held cargo not found"), FindCargoInBox(Ring->GetCargoAt(0)->GetActorLocation(), 100.0).Num(), 0);
			Ring->PickUp(*Free);
			TestFalse(TEXT("picked-up cargo not found"), FindCargoInBox(At, 100.0).Contains(Free));
		});
	});

#if !UE_BUILD_SHIPPING
	Describe("console", [this]()
	{
		It("adds and removes cargo from skkb.CargoAdd and skkb.CargoRemoveAt", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			TestTrue(TEXT("add ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.CargoAdd 2"), *GLog, World));
			TestEqual(TEXT("held after add"), Ring->GetHeldCount(), 5);
			TestTrue(TEXT("remove ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.CargoRemoveAt 1"), *GLog, World));
			TestEqual(TEXT("held after remove"), Ring->GetHeldCount(), 4);
		});

		It("launches from skkb.CargoLaunch only for a ring on a ship with a CargoLaunchModule", [this]()
		{
			ACargoRing* Loose = SpawnRing(3);
			const FTransform At(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 500.0, -200.0));
			ASKKBShipPawn* Launcher = World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), At);
			Launcher->CargoRingClass = ACargoRing::StaticClass();
			Launcher->FinishSpawning(At);
			Launcher->DispatchBeginPlay();
			NewObject<UCargoLaunchModule>(Launcher)->RegisterComponent();
			ACargoRing* OnShip = Launcher->GetCargoRing();
			OnShip->AddCargo(3);

			TestTrue(TEXT("launch ran"), IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.CargoLaunch"), *GLog, World));
			Loose->StepRing(0.01f);
			OnShip->StepRing(0.01f);
			TestEqual(TEXT("the loose ring keeps its cargo"), Loose->GetHeldCount(), 3);
			TestEqual(TEXT("the ship's ring launched one"), OnShip->GetHeldCount(), 2);
		});

		It("changes nothing for a malformed or out-of-range command", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			for (const TCHAR* Command : { TEXT("skkb.CargoAdd 1x"), TEXT("skkb.CargoAdd 1 2"),
				TEXT("skkb.CargoRemoveAt"), TEXT("skkb.CargoRemoveAt 9"), TEXT("skkb.CargoRemoveAt -1") })
			{
				IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, World);
				TestEqual(*FString::Printf(TEXT("held after: %s"), Command), Ring->GetHeldCount(), 3);
			}
		});
	});
#endif

	Describe("on the ship", [this]()
	{
		It("sits at the CargoRing attach point's origin and leaves with the ship", [this]()
		{
			// Without initialised actors, RouteEndPlay skips EndPlay, so Destroy would not take the ring with the ship.
			World->InitializeActorsForPlay(FURL());
			ASKKBShipPawn* Ship = World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(),
				FTransform(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 500.0, -200.0)));
			Ship->CargoRingClass = ACargoRing::StaticClass();
			Ship->FinishSpawning(FTransform(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 500.0, -200.0)));
			Ship->DispatchBeginPlay();

			ACargoRing* Ring = Ship->GetCargoRing();
			TestNotNull(TEXT("ring"), Ring);
			if (!Ring)
			{
				return;
			}
			const USceneComponent* Point = Ship->GetAttachPoint(ESKKBAttachPoint::CargoRing);
			TestTrue(TEXT("on the attach point"), Ring->GetRootComponent()->GetAttachParent() == Point);
			TestTrue(TEXT("identity relative"), Ring->GetRootComponent()->GetRelativeTransform().Equals(FTransform::Identity));
			TestTrue(TEXT("world matches the point"), Ring->GetActorTransform().Equals(Point->GetComponentTransform(), 0.01));

			const TWeakObjectPtr<ACargoActor> Cargo = Ring->GetCargoAt(0);
			Ship->Destroy();
			TestTrue(TEXT("ring gone"), !IsValid(Ring));
			TestTrue(TEXT("cargo gone"), !Cargo.IsValid());
		});

		Describe("lag", [this]()
		{
			const FRotator Tilt(20.0, 0.0, 60.0);
			const float OneOverE = FMath::Exp(-1.f);

			BeforeEach([this]()
			{
				const FTransform At(FRotator(0.0, ShipYawDeg, 0.0), FVector(1000.0, 500.0, -200.0));
				Ship = World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), At);
				Ship->CargoRingClass = ACargoRing::StaticClass();
				Ship->FinishSpawning(At);
				Ship->DispatchBeginPlay();
			});

			It("follows the attach point at once when every lag is 0", [this, Tilt]()
			{
				ACargoRing* Ring = SetRingLags(0.f, 0.f, 0.f);
				Ship->GetVisualRoot()->SetRelativeRotation(Tilt);
				Ring->StepRing(0.1f);
				const USceneComponent* Point = Ship->GetAttachPoint(ESKKBAttachPoint::CargoRing);
				TestTrue(TEXT("world rotation matches the point"), Ring->GetActorQuat().Equals(Point->GetComponentQuat(), 1.e-4f));
				TestTrue(TEXT("on the point"), GetRingDistanceFromPoint(Ring) < 0.01);
			});

			It("starts aligned instead of swinging in", [this, Tilt]()
			{
				Ship->GetVisualRoot()->SetRelativeRotation(Tilt);
				ACargoRing* Ring = SetRingLags(2.f, 1.f, 1.f);
				Ring->StepRing(0.1f);
				TestAngle(TEXT("pitch"), GetRingTilt(Ring).Pitch, Tilt.Pitch);
				TestAngle(TEXT("roll"), GetRingTilt(Ring).Roll, Tilt.Roll);
				TestTrue(TEXT("on the point"), GetRingDistanceFromPoint(Ring) < 0.01);
			});

			It("lags the roll alone", [this, Tilt, OneOverE]()
			{
				ACargoRing* Ring = SetRingLags(0.f, 0.f, 1.f);
				Ring->StepRing(0.f);
				Ship->GetVisualRoot()->SetRelativeRotation(Tilt);
				Ring->StepRing(1.f);
				TestAngle(TEXT("pitch"), GetRingTilt(Ring).Pitch, Tilt.Pitch);
				TestAngle(TEXT("roll"), GetRingTilt(Ring).Roll, Tilt.Roll * (1.f - OneOverE));
			});

			It("lags the pitch alone", [this, Tilt, OneOverE]()
			{
				ACargoRing* Ring = SetRingLags(0.f, 1.f, 0.f);
				Ring->StepRing(0.f);
				Ship->GetVisualRoot()->SetRelativeRotation(Tilt);
				Ring->StepRing(1.f);
				TestAngle(TEXT("pitch"), GetRingTilt(Ring).Pitch, Tilt.Pitch * (1.f - OneOverE));
				TestAngle(TEXT("roll"), GetRingTilt(Ring).Roll, Tilt.Roll);
			});

			It("stays on the point at a steady velocity", [this]()
			{
				const FVector Velocity(1000.0, 500.0, 0.0);
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, Velocity, 0);
				const double Farthest = FlyShip(Ring, Velocity, 120);
				TestTrue(FString::Printf(TEXT("farthest from the point: %.3f cm"), Farthest), Farthest < 0.1);
			});

			It("stays on the point when the ship moves further in a frame than its velocity says, as whole physics steps do", [this]()
			{
				const FVector Velocity(20000.0, 0.0, 0.0);
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, Velocity, 0);
				FlyShip(Ring, Velocity, 10);
				Ship->AddActorWorldOffset(FVector(500.0, 0.0, 0.0));
				Ring->StepRing(1.f / 120.f);
				TestTrue(FString::Printf(TEXT("from the point: %.3f cm"), GetRingDistanceFromPoint(Ring)), GetRingDistanceFromPoint(Ring) < 0.1);
			});

			It("falls behind a ship that speeds up and comes back to the point", [this]()
			{
				const FVector Velocity(1000.0, 0.0, 0.0);
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, FVector::ZeroVector, 0);
				FlyShip(Ring, Velocity, 1);
				const FVector Behind = Ring->GetActorLocation() - GetPointLocation();
				TestTrue(FString::Printf(TEXT("behind after one frame: %s"), *Behind.ToString()), Behind.X < -1.0);
				FlyShip(Ring, Velocity, 400);
				TestTrue(FString::Printf(TEXT("settled: %.3f cm"), GetRingDistanceFromPoint(Ring)), GetRingDistanceFromPoint(Ring) < 1.0);
			});

			It("runs ahead of a ship that slows and comes back to the point", [this]()
			{
				const FVector Velocity(1000.0, 0.0, 0.0);
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, Velocity, 0);
				FlyShip(Ring, FVector::ZeroVector, 1);
				const FVector Ahead = Ring->GetActorLocation() - GetPointLocation();
				TestTrue(FString::Printf(TEXT("ahead after one frame: %s"), *Ahead.ToString()), Ahead.X > 1.0);
				FlyShip(Ring, FVector::ZeroVector, 400);
				TestTrue(FString::Printf(TEXT("settled: %.3f cm"), GetRingDistanceFromPoint(Ring)), GetRingDistanceFromPoint(Ring) < 1.0);
			});

			It("swings to the outside of a turn", [this]()
			{
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, Ship->GetActorForwardVector() * 10000.0, 0);
				// One second of a right turn at 60 degrees a second.
				for (int32 Frame = 0; Frame < 60; ++Frame)
				{
					Ship->AddActorWorldRotation(FRotator(0.0, 1.0, 0.0));
					FlyShip(Ring, Ship->GetActorForwardVector() * 10000.0, 1);
				}
				const FVector OffOnShip = Ship->GetActorQuat().UnrotateVector(Ring->GetActorLocation() - GetPointLocation());
				TestTrue(FString::Printf(TEXT("off the point on the ship: %s"), *OffOnShip.ToString()), OffOnShip.Y < -30.0);
			});

			It("eases across when the ship's side velocity reverses, and passes the point a little", [this]()
			{
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, FVector(0.0, -500.0, 0.0), 0);
				FlyShip(Ring, FVector(0.0, -500.0, 0.0), 60);
				FlyShip(Ring, FVector(0.0, 500.0, 0.0), 1);
				const double FirstFrameCm = GetRingDistanceFromPoint(Ring);
				TestTrue(FString::Printf(TEXT("moved in the first frame: %.2f cm"), FirstFrameCm), FirstFrameCm < 20.0);
				double FarthestSideCm = 0.0;
				double FarthestPastCm = 0.0;
				for (int32 Frame = 0; Frame < 120; ++Frame)
				{
					FlyShip(Ring, FVector(0.0, 500.0, 0.0), 1);
					const double TowardOldVelocityCm = GetPointLocation().Y - Ring->GetActorLocation().Y;
					FarthestSideCm = FMath::Max(FarthestSideCm, TowardOldVelocityCm);
					FarthestPastCm = FMath::Max(FarthestPastCm, -TowardOldVelocityCm);
				}
				TestTrue(FString::Printf(TEXT("swung toward the old velocity: %.2f cm"), FarthestSideCm), FarthestSideCm > 30.0);
				TestTrue(FString::Printf(TEXT("passed the point: %.2f cm"), FarthestPastCm), FarthestPastCm > 1.0);
			});

			It("is at most MaxPositionLagCm off the point and still comes back", [this]()
			{
				const FVector Velocity(1.e5, 0.0, 0.0);
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, FVector::ZeroVector, 0);
				const double Farthest = FlyShip(Ring, Velocity, 30);
				// The spring pulls the ring back from the limit within the frame that reached it.
				TestTrue(FString::Printf(TEXT("farthest: %.2f cm"), Farthest),
					Farthest <= Ring->MaxPositionLagCm + 0.01 && Farthest > Ring->MaxPositionLagCm - 5.0);
				FlyShip(Ring, Velocity, 400);
				TestTrue(FString::Printf(TEXT("back: %.3f cm"), GetRingDistanceFromPoint(Ring)), GetRingDistanceFromPoint(Ring) < 1.0);
			});

			It("stays on the point through a teleport", [this]()
			{
				ACargoRing* Ring = SetRingLags(2.f, 0.f, 0.f);
				FlyShip(Ring, FVector::ZeroVector, 0);
				Ship->AddActorWorldOffset(FVector(100000.0, 0.0, 0.0));
				Ring->StepRing(1.f / 60.f);
				TestTrue(FString::Printf(TEXT("from the point: %.3f cm"), GetRingDistanceFromPoint(Ring)), GetRingDistanceFromPoint(Ring) < 0.1);
			});
		});

		It("aims a launch 50 m ahead of the visual nose, with its pitch, when not aiming", [this]()
		{
			const FTransform At(FRotator(0.0, 45.0, 0.0), FVector(1000.0, 500.0, -200.0));
			ASKKBShipPawn* Launcher = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), At);
			Launcher->GetVisualRoot()->SetRelativeRotation(FRotator(20.0, 0.0, 30.0));
			UCargoLaunchModule* Module = NewObject<UCargoLaunchModule>(Launcher);
			Module->RegisterComponent();
			const USceneComponent* Visual = Launcher->GetVisualRoot();
			TestFalse(TEXT("the visual nose is not the body's"), Visual->GetForwardVector().Equals(Launcher->GetActorForwardVector(), 1.e-3));
			const FVector Expected = Visual->GetComponentLocation() + Visual->GetForwardVector() * 5000.0;
			TestTrue(FString::Printf(TEXT("aim point %s"), *Module->GetAimPoint().ToString()), Module->GetAimPoint().Equals(Expected, 0.01));
		});

		It("spawns no ring without a CargoRingClass", [this]()
		{
			ASKKBShipPawn* Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass());
			Ship->DispatchBeginPlay();
			TestNull(TEXT("ring"), Ship->GetCargoRing());
		});
	});
}

#endif

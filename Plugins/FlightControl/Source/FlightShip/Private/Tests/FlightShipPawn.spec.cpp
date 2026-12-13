#include "Misc/AutomationTest.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "FlightShipTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipPawnSpec, "FlightControl.Ship.FlightShipPawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;

	void TickShip(float Dt)
	{
		FlightShipTest::TickShip(Ship, Dt);
	}

	void Input(const FFlightRawInput& Raw, float Seconds)
	{
		FlightShipTest::Input(Ship, Raw, Seconds);
	}

END_DEFINE_SPEC(FFlightShipPawnSpec)

void FFlightShipPawnSpec::Define()
{
	BeforeEach([this]()
	{
		// A bare game world: no game mode, no controller, and a ship without a mesh (so no physics body).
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

	It("shows the ship through a collision-free visual mesh", [this]()
	{
		if (!Ship)
		{
			return;
		}
		UStaticMeshComponent* Visual = Ship->GetVisualMesh();
		UStaticMeshComponent* Body = Ship->GetBody();
		if (!TestNotNull(TEXT("visual mesh"), Visual) || !TestNotNull(TEXT("body"), Body))
		{
			return;
		}
		TestTrue(TEXT("visual mesh under the visual root"), Visual->GetAttachParent() == Ship->GetVisualRoot());
		TestTrue(TEXT("visual root on the body"), Ship->GetVisualRoot()->GetAttachParent() == Body);
		TestEqual(TEXT("no collision"), Visual->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestTrue(TEXT("body hidden in game"), Body->bHiddenInGame);
		TestFalse(TEXT("visual shown"), Visual->bHiddenInGame);
		TestEqual(TEXT("body keeps its collision"), Body->GetCollisionProfileName(), UCollisionProfile::PhysicsActor_ProfileName);
	});

	It("tilts the model with the left stick, standing still", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.Turn = 1.f;
		Raw.Pitch = 1.f;
		Input(Raw, 1.f);
		TestEqual(TEXT("roll"), Ship->GetTelemetry().VisualRollDeg, Ship->GetControlParams().MaxVisualRoll, 0.5f);
		TestEqual(TEXT("pitch"), Ship->GetTelemetry().VisualPitchDeg, 20.f, 0.5f);
		TestFalse(TEXT("mesh turned"), Ship->GetVisualRoot()->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-3));
		Input(FFlightRawInput(), 1.f);
		TestEqual(TEXT("released: roll back"), Ship->GetTelemetry().VisualRollDeg, 0.f, 0.5f);
	});

	It("applies the rules: steering without thrust, level-off on a centred pitch", [this]()
	{
		if (!Ship)
		{
			return;
		}
		FFlightRawInput Raw;
		Raw.Pitch = 1.f;
		Input(Raw, 0.1f);
		TestFalse(TEXT("no thrust, pitch held: steering"), Ship->GetTelemetry().bAutoLevel);
		Raw.Pitch = 0.f;
		Raw.Turn = 1.f;
		Input(Raw, 0.1f);
		TestTrue(TEXT("turning, pitch centred: levelling"), Ship->GetTelemetry().bAutoLevel);
	});

	It("uses the code's tuning without a tuning asset", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestEqual(TEXT("active"), Ship->GetControlParams().TurnRate, 60.f);
		FFlightControlParams Effective;
		Ship->GetEffectiveControlParams(Effective);
		TestEqual(TEXT("effective"), Effective.MaxVisualRoll, FFlightControlParams().MaxVisualRoll);
	});

	It("tilts whatever hangs under the visual root, never the body or the camera", [this]()
	{
		if (!Ship)
		{
			return;
		}
		USceneComponent* Part = NewObject<USceneComponent>(Ship);
		Part->SetupAttachment(Ship->GetVisualRoot());
		Part->RegisterComponent();
		FFlightRawInput Raw;
		Raw.Turn = 1.f;
		Input(Raw, 1.f);
		TestFalse(TEXT("part tilted"), Part->GetComponentQuat().Equals(Ship->GetBody()->GetComponentQuat(), 1e-3));
		TestTrue(TEXT("body level"), Ship->GetBody()->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-6));
		TestTrue(TEXT("camera arm on the body"), Ship->FindComponentByClass<USpringArmComponent>()->GetAttachParent() == Ship->GetBody());
	});

	It("never lets the engine pull the body down", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TestFalse(TEXT("no engine gravity"), Ship->GetBody()->BodyInstance.bEnableGravity);
	});

	It("reports the pitch rate it flies at", [this]()
	{
		if (!Ship)
		{
			return;
		}
		TickShip(0.01f);
		TestEqual(TEXT("MaxPitchRateDeg"), Ship->GetTelemetry().MaxPitchRateDeg, 65.f);
	});

	It("scales the top speed, the afterburner and both turn rates over the tuning, and 1 restores them", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FFlightControlParams Base = Ship->GetControlParams();
		Ship->SetControlScale(1.5f, 1.2f, 2.f);
		const FFlightControlParams& Scaled = Ship->GetControlParams();
		TestEqual(TEXT("TopSpeed"), Scaled.TopSpeed, Base.TopSpeed * 1.5f);
		TestEqual(TEXT("boost cap follows both speed scales"), Scaled.TopSpeed * Scaled.AfterburnerMultiplier,
			FMath::CeilToFloat(Base.TopSpeed * 1.5f * Base.AfterburnerMultiplier * 1.2f - 0.01f), 1e-3f);
		TestEqual(TEXT("TurnRate"), Scaled.TurnRate, Base.TurnRate * 2.f);
		TestEqual(TEXT("PitchRate"), Scaled.PitchRate, Base.PitchRate * 2.f);
		TestEqual(TEXT("Acceleration follows both speed scales"), Scaled.Acceleration, Base.Acceleration * 1.5f * 1.2f);
		TestEqual(TEXT("Deceleration follows both speed scales"), Scaled.Deceleration, Base.Deceleration * 1.5f * 1.2f);
		TestEqual(TEXT("DriftMaxSpeed follows the top speed"), Scaled.DriftMaxSpeed, Base.DriftMaxSpeed * 1.5f);
		TestEqual(TEXT("DriftBoostSpeed follows the top speed"), Scaled.DriftBoostSpeed, Base.DriftBoostSpeed * 1.5f);
		TestEqual(TEXT("the unscaled tuning keeps TopSpeed"), Ship->GetUnscaledControlParams().TopSpeed, Base.TopSpeed);
		FFlightControlParams Effective;
		Ship->GetEffectiveControlParams(Effective);
		TestEqual(TEXT("the flown tuning is scaled"), Effective.TopSpeed, Base.TopSpeed * 1.5f);
		TickShip(0.01f);
		TestEqual(TEXT("the flight uses the scaled pitch rate"), Ship->GetTelemetry().MaxPitchRateDeg, Base.PitchRate * 2.f);

		Ship->SetControlScale(1.f, 1.f, 1.f);
		TestEqual(TEXT("TopSpeed restored"), Ship->GetControlParams().TopSpeed, Base.TopSpeed);
		TestEqual(TEXT("TurnRate restored"), Ship->GetControlParams().TurnRate, Base.TurnRate);
	});

	It("rounds the scaled speed caps up to whole m/s", [this]()
	{
		if (!Ship)
		{
			return;
		}
		const FFlightControlParams Base = Ship->GetControlParams();
		Ship->SetControlScale(1.15f, 1.1f, 1.f);
		const FFlightControlParams& Scaled = Ship->GetControlParams();
		TestEqual(TEXT("TopSpeed 69"), Scaled.TopSpeed, FMath::CeilToFloat(Base.TopSpeed * 1.15f - 0.01f));
		const float ExpectedBoostCap = FMath::CeilToFloat(Scaled.TopSpeed * Base.AfterburnerMultiplier * 1.1f - 0.01f);
		TestEqual(TEXT("whole boost cap"), Scaled.TopSpeed * Scaled.AfterburnerMultiplier, ExpectedBoostCap, 1e-3f);
		TestEqual(TEXT("DriftMaxSpeed whole"), Scaled.DriftMaxSpeed, FMath::RoundToFloat(Scaled.DriftMaxSpeed));
		TestEqual(TEXT("DriftBoostSpeed whole"), Scaled.DriftBoostSpeed, FMath::RoundToFloat(Scaled.DriftBoostSpeed));
		if (Base.TopSpeed == 60.f && FMath::IsNearlyEqual(Base.AfterburnerMultiplier, 100.f / 60.f))
		{
			TestEqual(TEXT("126.5 becomes 127"), ExpectedBoostCap, 127.f);
		}
		Ship->SetControlScale(1.f, 1.f, 1.f);
	});

	It("follows the camera collision setting from construction and OnConstruction on", [this]()
	{
		if (!Ship)
		{
			return;
		}
		USpringArmComponent* Arm = Ship->FindComponentByClass<USpringArmComponent>();
		if (!TestNotNull(TEXT("spring arm"), Arm))
		{
			return;
		}
		// The arm must not wait for the first tick to follow the tuning: it is off by default, and the hard-set the
		// constructor and OnConstruction used to do turned it on before any camera update could correct it.
		const bool bCollisionTest = FFlightControlParams().bCameraCollisionTest;
		TestTrue(TEXT("after construction: follows bCameraCollisionTest"), Arm->bDoCollisionTest == bCollisionTest);
		Ship->ExecuteConstruction(Ship->GetActorTransform(), nullptr, nullptr);
		TestTrue(TEXT("after OnConstruction: follows bCameraCollisionTest"), Arm->bDoCollisionTest == bCollisionTest);
	});
}

#endif

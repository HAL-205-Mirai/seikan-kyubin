#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "FlightCoreMath.h"
#include "FlightShipTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFlightShipVisualRotationOffsetSpec, "FlightControl.Ship.VisualRotationOffset",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	AFlightShipPawn* Ship = nullptr;
	AFlightShipPawn* ReferenceShip = nullptr;

	static FFlightRawInput Stick(float Turn, float Pitch)
	{
		FFlightRawInput Raw;
		Raw.Turn = Turn;
		Raw.Pitch = Pitch;
		return Raw;
	}

	static FQuat VisualRotation(const AFlightShipPawn* Pawn)
	{
		return Pawn->GetVisualRoot()->GetRelativeRotation().Quaternion();
	}

	/** Roll right by Deg about the control frame's nose (roll right is negative about it). */
	static FQuat RollRight(double Deg)
	{
		return FQuat(FVector::ForwardVector, FMath::DegreesToRadians(-Deg));
	}

END_DEFINE_SPEC(FFlightShipVisualRotationOffsetSpec)

void FFlightShipVisualRotationOffsetSpec::Define()
{
	BeforeEach([this]()
	{
		World = FlightShipTest::CreateWorld();
		Ship = FlightShipTest::SpawnShip(World);
		ReferenceShip = FlightShipTest::SpawnShip(World);
		TestNotNull(TEXT("ship spawned"), Ship);
		TestNotNull(TEXT("reference ship spawned"), ReferenceShip);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		ReferenceShip = nullptr;
	});

	It("leaves the model rotation as before with an identity offset", [this]()
	{
		if (!Ship || !ReferenceShip)
		{
			return;
		}
		Ship->SetVisualRotationOffset(FQuat::Identity);
		FlightShipTest::Input(Ship, Stick(1.f, 0.f), 1.f / 60.f);
		FlightShipTest::Input(ReferenceShip, Stick(1.f, 0.f), 1.f / 60.f);
		TestFalse(TEXT("the stick tilts the model"), VisualRotation(ReferenceShip).Equals(FQuat::Identity, 1e-4));
		TestTrue(TEXT("same as a ship without an offset"), VisualRotation(Ship).Equals(VisualRotation(ReferenceShip), 1e-5));
	});

	It("shows a roll offset on the visual root after a tick, after the tilt", [this]()
	{
		if (!Ship || !ReferenceShip)
		{
			return;
		}
		const FQuat Offset = RollRight(90.0);
		Ship->SetVisualRotationOffset(Offset);
		FlightShipTest::Input(Ship, Stick(1.f, 0.f), 1.f / 60.f);
		FlightShipTest::Input(ReferenceShip, Stick(1.f, 0.f), 1.f / 60.f);
		const FQuat MeshFromControl = FlightCoreMath::MeshFromControl(Ship->GetBodyParams());
		const FQuat OffsetInMeshFrame = MeshFromControl * Offset * MeshFromControl.Inverse();
		TestTrue(TEXT("the tilt, then the offset"), VisualRotation(Ship).Equals(VisualRotation(ReferenceShip) * OffsetInMeshFrame, 1e-4));
	});

	It("clears the offset on ResetTo", [this]()
	{
		if (!Ship)
		{
			return;
		}
		Ship->SetVisualRotationOffset(RollRight(90.0));
		FlightShipTest::Input(Ship, FFlightRawInput(), 1.f / 60.f);
		TestFalse(TEXT("the offset shows before the reset"), VisualRotation(Ship).Equals(FQuat::Identity, 1e-4));

		Ship->ResetTo(FTransform::Identity);
		TestTrue(TEXT("level at once"), VisualRotation(Ship).Equals(FQuat::Identity, 1e-4));
		FlightShipTest::Input(Ship, FFlightRawInput(), 1.f / 60.f);
		TestTrue(TEXT("still level after a tick"), VisualRotation(Ship).Equals(FQuat::Identity, 1e-4));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

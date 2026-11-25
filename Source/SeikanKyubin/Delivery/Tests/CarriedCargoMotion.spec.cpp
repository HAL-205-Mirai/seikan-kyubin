#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CarriedCargoMotion.h"
#include "Delivery/Ship/CarriedCargoVisualComponent.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCarriedCargoMotionSpec, "SKKB.Delivery.CarriedCargoMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UCarriedCargoMotion* Motion = nullptr;
	const FVector LookOffset = FVector(0.0, 0.0, 170.0);
	const float FrameS = 1.f / 60.f;

	/** Follows a ship model at the given rotation for Seconds and returns the last rotation. */
	FQuat RollFor(TOptional<float>& RollDeg, const FQuat& ModelRotation, float Seconds) const
	{
		FQuat Rotation = FQuat::Identity;
		for (float ElapsedS = 0.f; ElapsedS < Seconds; ElapsedS += FrameS)
		{
			Rotation = CarriedCargoMotion::FollowRoll(*Motion, RollDeg, FQuat::Identity, ModelRotation, FrameS);
		}
		return Rotation;
	}

END_DEFINE_SPEC(FCarriedCargoMotionSpec)

void FCarriedCargoMotionSpec::Define()
{
	BeforeEach([this]()
	{
		Motion = NewObject<UCarriedCargoMotion>(GetTransientPackage());
		Motion->FloatBelowSpeedMs = 40.f;
		Motion->DragAboveSpeedMs = 120.f;
		Motion->BobHeightCm = 12.f;
		Motion->BobPeriodS = 2.f;
		Motion->SwayDeg = 4.f;
		Motion->SwayPeriodS = 4.f;
		Motion->DragOffset = FVector(-60.0, 0.0, -40.0);
		Motion->RollLagS = 0.5f;
	});

	AfterEach([this]()
	{
		Motion = nullptr;
	});

	It("floats fully at and below the float speed, is dragged fully at and above the drag speed, and blends between", [this]()
	{
		TestEqual(TEXT("still"), CarriedCargoMotion::GetFloatShare(*Motion, 0.f), 1.f);
		TestEqual(TEXT("at the float speed"), CarriedCargoMotion::GetFloatShare(*Motion, 4000.f), 1.f);
		TestEqual(TEXT("halfway"), CarriedCargoMotion::GetFloatShare(*Motion, 8000.f), 0.5f);
		TestEqual(TEXT("at the drag speed"), CarriedCargoMotion::GetFloatShare(*Motion, 12000.f), 0.f);
		TestEqual(TEXT("faster"), CarriedCargoMotion::GetFloatShare(*Motion, 20000.f), 0.f);
	});

	It("bobs about the Look offset while floating and sits at the drag offset, still, while dragged", [this]()
	{
		TestTrue(TEXT("floating place"), CarriedCargoMotion::GetPlaceOnShip(*Motion, LookOffset, 1.f).Equals(LookOffset, 0.01));
		TestEqual(TEXT("floating, top of the bob"), CarriedCargoMotion::GetBobCm(*Motion, 1.f, 0.5f), 12.f);
		TestEqual(TEXT("floating, bottom of the bob"), CarriedCargoMotion::GetBobCm(*Motion, 1.f, 1.5f), -12.f);
		TestTrue(TEXT("dragged place"), CarriedCargoMotion::GetPlaceOnShip(*Motion, LookOffset, 0.f).Equals(FVector(-60.0, 0.0, 130.0), 0.01));
		TestEqual(TEXT("dragged, at the bob's top time"), CarriedCargoMotion::GetBobCm(*Motion, 0.f, 0.5f), 0.f);
	});

	It("sways only while floating", [this]()
	{
		TestTrue(TEXT("floating roll at a quarter of the sway period"),
			FMath::IsNearlyEqual(CarriedCargoMotion::GetSwayDeg(*Motion, 1.f, 1.f).Y, 4.0, 0.01));
		TestTrue(TEXT("dragged"), CarriedCargoMotion::GetSwayDeg(*Motion, 0.f, 1.f).IsNearlyZero());
	});

	It("follows the model's pitch and yaw at once and its roll late", [this]()
	{
		TOptional<float> RollDeg;
		// The first step starts on the model's roll, so start level to see the roll lag on the bank.
		RollFor(RollDeg, FQuat::Identity, FrameS);
		const FQuat Banked = FRotator(20.0, 30.0, 40.0).Quaternion();
		const FRotator Followed = RollFor(RollDeg, Banked, FrameS).Rotator();
		TestTrue(TEXT("pitch at once"), FMath::IsNearlyEqual(Followed.Pitch, 20.0, 0.01));
		TestTrue(TEXT("yaw at once"), FMath::IsNearlyEqual(Followed.Yaw, 30.0, 0.01));
		TestTrue(TEXT("roll on its way"), Followed.Roll > 1.0 && Followed.Roll < 39.0);
		TestTrue(TEXT("arrived"), RollFor(RollDeg, Banked, 5.f).Rotator().Equals(Banked.Rotator(), 0.1));
	});

	It("starts on the model's roll", [this]()
	{
		TOptional<float> RollDeg;
		const FQuat Banked = FRotator(10.0, 30.0, 40.0).Quaternion();
		TestTrue(TEXT("the model's rotation"), RollFor(RollDeg, Banked, FrameS).Equals(Banked, 0.001));
	});

	It("turns its place with the roll it has followed, not the model's own", [this]()
	{
		TOptional<float> RollDeg;
		RollFor(RollDeg, FQuat::Identity, FrameS);
		// A model already rolled a quarter turn; one frame later the cargo has turned a few degrees, not ninety.
		const FQuat FullyRolled = FRotator(0.0, 0.0, 90.0).Quaternion();
		const FVector Place = RollFor(RollDeg, FullyRolled, FrameS).RotateVector(FVector(0.0, 0.0, 170.0));
		TestTrue(TEXT("still near the place"), Place.Z > 150.0 && FMath::Abs(Place.X) < 20.0);
	});

	Describe("on a carrier", [this]()
	{
		It("moves a mesh whose type has a carry motion, and leaves one without it where the Look puts it", [this]()
		{
			UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
			AActor* Carrier = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
			USceneComponent* Root = NewObject<USceneComponent>(Carrier);
			Carrier->SetRootComponent(Root);
			Root->RegisterComponent();
			UCarriedCargoVisualComponent* Visual = NewObject<UCarriedCargoVisualComponent>(Carrier);
			Visual->RegisterComponent();

			const auto MakeItem = [this](const int32 ItemValue, const bool bWithMotion)
			{
				UCargoTypeDefinition* Type = NewObject<UCargoTypeDefinition>(GetTransientPackage());
				Type->Look.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
				Type->Look.RelativeOffset = LookOffset;
				Type->CarryMotion = bWithMotion ? Motion : nullptr;
				FCargoItem Item;
				Item.Id = FCargoItemId{ ItemValue };
				Item.Type = Type;
				return Item;
			};
			const FDeliveryPlaceRef Place = DeliveryTest::MakePlace(TEXT("planet-0"));
			Visual->AttachCargo(MakeItem(1, true), Place);
			Visual->AttachCargo(MakeItem(2, false), Place);
			// A quarter of the bob period: the floating cargo is at the top of its bob.
			for (int32 Frame = 0; Frame < 30; ++Frame)
			{
				Visual->AdvanceCarryMotion(FrameS);
			}
			TArray<UStaticMeshComponent*> Meshes;
			Carrier->GetComponents<UStaticMeshComponent>(Meshes);
			if (TestEqual(TEXT("meshes"), Meshes.Num(), 2))
			{
				TestTrue(TEXT("with a motion: at the top of its bob"),
					Meshes[0]->GetRelativeLocation().Equals(LookOffset + FVector(0.0, 0.0, 12.0), 0.5));
				TestTrue(TEXT("without a motion: on the Look offset"), Meshes[1]->GetRelativeLocation().Equals(LookOffset));
			}
			World->DestroyWorld(false);
		});
	});
}

#endif

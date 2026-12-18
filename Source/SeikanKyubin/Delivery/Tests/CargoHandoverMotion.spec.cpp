#include "Misc/AutomationTest.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Components/StaticMeshComponent.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Presentation/CargoHandoverFxComponent.h"
#include "Delivery/Presentation/CargoHandoverMotionComponent.h"
#include "Delivery/Presentation/SpinHandoverMotion.h"
#include "Delivery/Tests/DeliveryTestWorld.h"
#include "Engine/StaticMesh.h"
#include "FlightCoreMath.h"
#include "GameFramework/WorldSettings.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Progression/SKKBRewardFx.h"
#include "Score/Tests/ScoreTestWorld.h"
#include "Ship/SKKBShipPawn.h"
#include "Stellar/Planet.h"
#include "Tests/SKKBNiagaraTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoHandoverMotionSpec, "SKKB.Delivery.CargoHandoverMotion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	ASKKBShipPawn* Ship = nullptr;
	UCargoHandoverMotionComponent* MotionComponent = nullptr;
	const FVector CargoOffset = FVector(0.0, 0.0, 200.0);
	const FVector CargoScale = FVector(2.0, 2.0, 2.0);
	const float PlanetRadiusCm = 400.f;

	UStaticMeshComponent* AttachCargoMesh() const
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(Ship);
		Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Mesh->SetupAttachment(Ship->GetVisualRoot());
		Mesh->SetRelativeLocation(CargoOffset);
		Mesh->SetRelativeScale3D(CargoScale);
		Mesh->RegisterComponent();
		return Mesh;
	}

	/** The visual root's control frame as the model shows it now. */
	FQuat VisualControlFrame() const
	{
		return FlightCoreMath::ControlToWorld(Ship->GetVisualRoot()->GetComponentQuat(), Ship->GetBodyParams());
	}

	FVector ShipLocation() const
	{
		return Ship->GetVisualRoot()->GetComponentLocation();
	}

	APlanet* SpawnPlanetAt(const FVector& Direction) const
	{
		return SKKBScoreTest::SpawnScoreTestPlanet(World, ShipLocation() + Direction * 5000.0, PlanetRadiusCm);
	}

	/** Lets the ship show the offset the motion set: the plugin applies it in its Tick. */
	void TickShip() const
	{
		static_cast<AActor*>(Ship)->Tick(1.f / 60.f);
	}

	FVector SurfacePointToward(const APlanet& Planet, const FVector& Location) const
	{
		const FVector Centre = Planet.GetActorLocation();
		return Centre + (Location - Centre).GetSafeNormal() * Planet.GetBodyRadiusCm();
	}

	/** What one event of the motion carried; the fields its kind does not carry stay at their defaults. */
	struct FRecordedEvent
	{
		FString Kind;
		const USpinHandoverMotion* Motion = nullptr;
		HandoverMotion::FSpinPlan Plan;
		FVector Location = FVector::ZeroVector;
		APlanet* Planet = nullptr;
		FVector Normal = FVector::ZeroVector;
	};

	TArray<FRecordedEvent> Events;
	UNiagaraSystem* StandInEffect = nullptr;
	/** The effects live when a delivery with all three effects has landed. */
	TArray<TWeakObjectPtr<UNiagaraComponent>> LiveAtLanding;

	void RecordEvents()
	{
		MotionComponent->OnSpinStarted.AddLambda([this](const USpinHandoverMotion& Motion, const HandoverMotion::FSpinPlan& Plan, APlanet* Planet)
		{
			Events.Add({ TEXT("SpinStarted"), &Motion, Plan, FVector::ZeroVector, Planet, FVector::ZeroVector });
		});
		MotionComponent->OnCargoLeft.AddLambda([this](const USpinHandoverMotion& Motion, const FVector& Location, APlanet* Planet)
		{
			Events.Add({ TEXT("CargoLeft"), &Motion, HandoverMotion::FSpinPlan(), Location, Planet, FVector::ZeroVector });
		});
		MotionComponent->OnCargoArrived.AddLambda([this](const USpinHandoverMotion& Motion, const FVector& Location, APlanet* Planet, const FVector& Normal, TOptional<float>, FGameplayTag)
		{
			Events.Add({ TEXT("CargoArrived"), &Motion, HandoverMotion::FSpinPlan(), Location, Planet, Normal });
		});
		MotionComponent->OnCancelled.AddLambda([this]()
		{
			Events.Add({ TEXT("Cancelled") });
		});
	}

	FString EventOrder() const
	{
		TArray<FString> Kinds;
		for (const FRecordedEvent& Event : Events)
		{
			Kinds.Add(Event.Kind);
		}
		return FString::Join(Kinds, TEXT(","));
	}

	USpinHandoverMotion* MakeMotionWithEffects(ECargoTravel Travel) const
	{
		USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(Travel);
		Motion->SpinEffect = StandInEffect;
		Motion->CargoLeftEffect = StandInEffect;
		Motion->CargoArrivedEffect = StandInEffect;
		return Motion;
	}

	FVector OutwardNormal(const APlanet& Planet, const FVector& Location) const
	{
		return (Location - Planet.GetActorLocation()).GetSafeNormal();
	}

END_DEFINE_SPEC(FCargoHandoverMotionSpec)

void FCargoHandoverMotionSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		World->InitializeActorsForPlay(FURL());
		// A bare ship has no collision sphere, so planet contact logs this; the spec does not use contact.
		AddExpectedError(TEXT("planet contact disabled"), EAutomationExpectedMessageFlags::Contains, -1);
		Ship = World->SpawnActor<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
		if (!TestNotNull(TEXT("ship"), Ship))
		{
			return;
		}
		Ship->DispatchBeginPlay();
		Ship->SetDebugInputOverride(true, FFlightRawInput());
		MotionComponent = Ship->CargoHandoverMotion;
		TestNotNull(TEXT("handover motion"), MotionComponent);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Ship = nullptr;
		MotionComponent = nullptr;
		Events.Reset();
		StandInEffect = nullptr;
		LiveAtLanding.Reset();
	});

	It("rolls the model's up onto a planet to the right at a quarter turn and leaves the model level when the motion ends", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		const FQuat ControlFrame = VisualControlFrame();
		APlanet* Planet = SpawnPlanetAt(ControlFrame.GetRightVector());
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), AttachCargoMesh(), Planet);
		TestTrue(TEXT("playing"), MotionComponent->IsPlaying());

		MotionComponent->Advance(0.25f);
		TickShip();
		const FQuat QuarterTurn = VisualControlFrame();
		TestTrue(TEXT("nose kept"), QuarterTurn.GetForwardVector().Equals(ControlFrame.GetForwardVector(), 1e-3));
		TestTrue(TEXT("up onto the planet"), QuarterTurn.GetUpVector().Equals(ControlFrame.GetRightVector(), 1e-3));

		MotionComponent->Advance(0.85f);
		TestFalse(TEXT("ended"), MotionComponent->IsPlaying());
		TickShip();
		TestTrue(TEXT("level"), Ship->GetVisualRoot()->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-4));
	});

	It("pitches the nose down toward a planet ahead", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		const FQuat ControlFrame = VisualControlFrame();
		APlanet* Planet = SpawnPlanetAt(ControlFrame.GetForwardVector());
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface), AttachCargoMesh(), Planet);
		MotionComponent->Advance(0.25f);
		TickShip();
		const FQuat QuarterTurn = VisualControlFrame();
		TestTrue(TEXT("right kept"), QuarterTurn.GetRightVector().Equals(ControlFrame.GetRightVector(), 1e-3));
		TestTrue(TEXT("up onto the planet"), QuarterTurn.GetUpVector().Equals(ControlFrame.GetForwardVector(), 1e-3));
	});

	It("turns the model's up onto a planet diagonal ahead-left at a quarter turn", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		const FQuat ControlFrame = VisualControlFrame();
		const FVector TargetDirection = (ControlFrame.GetForwardVector() - ControlFrame.GetRightVector()).GetSafeNormal();
		APlanet* Planet = SpawnPlanetAt(TargetDirection);
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), AttachCargoMesh(), Planet);
		MotionComponent->Advance(0.25f);
		TickShip();
		TestTrue(TEXT("up onto the planet"), VisualControlFrame().GetUpVector().Equals(TargetDirection, 1e-3));
	});

	It("rolls right toward a planet straight below", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		const FQuat ControlFrame = VisualControlFrame();
		APlanet* Planet = SpawnPlanetAt(-ControlFrame.GetUpVector());
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), AttachCargoMesh(), Planet);
		MotionComponent->Advance(0.25f);
		TickShip();
		const FQuat QuarterTurn = VisualControlFrame();
		TestTrue(TEXT("nose kept"), QuarterTurn.GetForwardVector().Equals(ControlFrame.GetForwardVector(), 1e-3));
		TestTrue(TEXT("up to the right"), QuarterTurn.GetUpVector().Equals(ControlFrame.GetRightVector(), 1e-3));

		MotionComponent->Advance(0.25f);
		TickShip();
		TestTrue(TEXT("upside down half way"), VisualControlFrame().GetUpVector().Equals(-ControlFrame.GetUpVector(), 1e-3));
	});

	It("winds up away from a planet to the side, then throws the cargo when the forward swing passes 0 degrees", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		// Trigger 90 - 90 = 0 deg, reached at 0.3 + 60 / 420 s on the -60 to 360 forward swing.
		const FQuat ControlFrame = VisualControlFrame();
		APlanet* Planet = SpawnPlanetAt(ControlFrame.GetRightVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
		Motion->bWindUp = true;
		Motion->WindUpDeg = 60.f;
		Motion->WindUpDurationS = 0.3f;
		Motion->ReleaseLeadDeg = 90.f;
		MotionComponent->Play(*Motion, Cargo, Planet);

		MotionComponent->Advance(0.15f);
		TickShip();
		TestNotNull(TEXT("on the ship during the wind-up"), Cargo->GetAttachParent());
		TestTrue(TEXT("up turned away from the planet"), FVector::DotProduct(VisualControlFrame().GetUpVector(), ControlFrame.GetRightVector()) < -0.4);

		MotionComponent->Advance(0.15f);
		TickShip();
		TestNotNull(TEXT("on the ship at the wind-up's end"), Cargo->GetAttachParent());
		TestEqual(TEXT("wound up 60 degrees"), FVector::DotProduct(VisualControlFrame().GetUpVector(), ControlFrame.GetRightVector()), -FMath::Sin(FMath::DegreesToRadians(60.0)), 1e-3);

		MotionComponent->Advance(0.14f);
		TestNotNull(TEXT("on the ship just before 0 degrees"), Cargo->GetAttachParent());
		MotionComponent->Advance(0.01f);
		TestNull(TEXT("off the ship just after 0 degrees"), Cargo->GetAttachParent());

		MotionComponent->Advance(0.86f);
		TestFalse(TEXT("ended"), MotionComponent->IsPlaying());
		TickShip();
		TestTrue(TEXT("level"), Ship->GetVisualRoot()->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-4));
	});

	It("starts the cargo's travel when the spin reaches the trigger angle", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Cargo, Planet);
		MotionComponent->Advance(0.45f);
		TestNotNull(TEXT("on the ship before 180 degrees"), Cargo->GetAttachParent());
		MotionComponent->Advance(0.1f);
		TestNull(TEXT("off the ship after 180 degrees"), Cargo->GetAttachParent());
	});

	It("releases a ToSurface cargo ReleaseLeadDeg before it faces the planet", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
		Motion->ReleaseLeadDeg = 90.f;
		MotionComponent->Play(*Motion, Cargo, Planet);
		MotionComponent->Advance(0.24f);
		TestNotNull(TEXT("on the ship before 90 degrees"), Cargo->GetAttachParent());
		MotionComponent->Advance(0.02f);
		TestNull(TEXT("off the ship after 90 degrees"), Cargo->GetAttachParent());
	});

	It("moves a ToSurface cargo to the surface, plays the impulse there and destroys the cargo", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Cargo, Planet);
		MotionComponent->Advance(0.5f);
		const FVector Start = Cargo->GetComponentLocation();
		const FVector StartScale = Cargo->GetComponentScale();
		const FVector Surface = SurfacePointToward(*Planet, Start);

		MotionComponent->Advance(0.25f);
		TestTrue(TEXT("half way"), Cargo->GetComponentLocation().Equals(FMath::Lerp(Start, Surface, 0.5), 1.0));
		TestTrue(TEXT("scale kept"), Cargo->GetComponentScale().Equals(StartScale, 1e-4));
		TestFalse(TEXT("no impulse before the surface"), Planet->ImpulseShell->IsVisible());

		MotionComponent->Advance(0.25f);
		TestTrue(TEXT("impulse shown"), Planet->ImpulseShell->IsVisible());
		const TArray<float>& Data = Planet->ImpulseShell->GetCustomPrimitiveData().Data;
		const FVector HitDirection = (Surface - Planet->GetActorLocation()).GetSafeNormal();
		if (TestTrue(TEXT("impulse data"), Data.Num() >= 3))
		{
			TestTrue(TEXT("hit direction"), FVector(Data[0], Data[1], Data[2]).Equals(HitDirection, 1e-3));
		}
		TestFalse(TEXT("cargo destroyed"), IsValid(Cargo));

		MotionComponent->Advance(0.5f);
		TestFalse(TEXT("ended"), MotionComponent->IsPlaying());
	});

	It("raises a FromSurface cargo the travel time before the trigger, so it reaches its place on the ship at the trigger", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		// The planet is opposite the cargo: the trigger is at 180 degrees, 0.5 s, so a 0.2 s rise starts at 0.3 s.
		APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		USceneComponent* AttachParent = Cargo->GetAttachParent();
		USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
		Motion->CargoTravelDurationS = 0.2f;
		MotionComponent->Play(*Motion, Cargo, Planet);
		TestFalse(TEXT("hidden at the start"), Cargo->IsVisible());
		MotionComponent->Advance(0.299f);
		TestFalse(TEXT("hidden before the rise"), Cargo->IsVisible());

		MotionComponent->Advance(0.002f);
		TestTrue(TEXT("shown at the start of the rise"), Cargo->IsVisible());
		TestTrue(TEXT("on the surface under the ship"),
			Cargo->GetComponentLocation().Equals(SurfacePointToward(*Planet, ShipLocation()), 1.0));

		MotionComponent->Advance(0.197f);
		TestFalse(TEXT("still rising just before the trigger"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1.0));

		MotionComponent->Advance(0.004f);
		TestTrue(TEXT("on the ship just after the trigger"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1e-3));
		TestTrue(TEXT("spin still playing"), MotionComponent->IsPlaying());

		MotionComponent->Advance(0.51f);
		TestFalse(TEXT("ended"), MotionComponent->IsPlaying());
		TestTrue(TEXT("same parent"), Cargo->GetAttachParent() == AttachParent);
		TestTrue(TEXT("relative location"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1e-3));
		TestTrue(TEXT("relative rotation"), Cargo->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-4));
		TestTrue(TEXT("relative scale"), Cargo->GetRelativeScale3D().Equals(CargoScale, 1e-4));
	});

	It("raises a FromSurface cargo at once when the trigger comes sooner than the travel takes", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		// The planet is a quarter turn away: the trigger is at 0.25 s, sooner than the 0.5 s travel.
		APlanet* Planet = SpawnPlanetAt(VisualControlFrame().GetRightVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface), Cargo, Planet);
		MotionComponent->Advance(0.01f);
		TestTrue(TEXT("shown at once"), Cargo->IsVisible());
		TestTrue(TEXT("on the surface under the ship"),
			Cargo->GetComponentLocation().Equals(SurfacePointToward(*Planet, ShipLocation()), 1.0));

		MotionComponent->Advance(0.48f);
		TestFalse(TEXT("still rising before the full travel"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1.0));

		MotionComponent->Advance(0.02f);
		TestTrue(TEXT("on the ship after the full travel"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1e-3));
	});

	It("hides and shows a FromSurface cargo together with what is attached to it", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		USceneComponent* Attached = NewObject<USceneComponent>(Ship);
		Attached->SetupAttachment(Cargo);
		Attached->RegisterComponent();
		USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
		Motion->CargoTravelDurationS = 0.2f;

		MotionComponent->Play(*Motion, Cargo, Planet);
		TestFalse(TEXT("hidden while the cargo waits"), Attached->IsVisible());
		MotionComponent->Advance(0.301f);
		TestTrue(TEXT("shown when the cargo rises"), Attached->IsVisible());

		MotionComponent->Play(*Motion, Cargo, Planet);
		TestFalse(TEXT("hidden by the next pickup"), Attached->IsVisible());
		MotionComponent->Cancel();
		TestTrue(TEXT("shown when the motion is cancelled"), Attached->IsVisible());
	});

	Describe("on the ship's reset", [this]()
	{
		It("destroys a ToSurface cargo in flight and levels the model", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Cargo, Planet);
			MotionComponent->Advance(0.6f);
			Ship->OnReset.Broadcast();
			TestFalse(TEXT("cancelled"), MotionComponent->IsPlaying());
			TestFalse(TEXT("cargo destroyed"), IsValid(Cargo));
			TickShip();
			TestTrue(TEXT("level"), Ship->GetVisualRoot()->GetRelativeRotation().Quaternion().Equals(FQuat::Identity, 1e-4));
		});

		It("puts a waiting FromSurface cargo back on the ship and shows it", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
			Motion->CargoTravelDurationS = 0.2f;
			MotionComponent->Play(*Motion, Cargo, Planet);
			MotionComponent->Advance(0.2f);
			TestFalse(TEXT("waiting hidden"), Cargo->IsVisible());
			Ship->OnReset.Broadcast();
			TestFalse(TEXT("cancelled"), MotionComponent->IsPlaying());
			TestTrue(TEXT("shown"), Cargo->IsVisible());
			TestTrue(TEXT("relative location"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1e-3));
		});
	});

	It("cancels when the planet is destroyed, putting a rising cargo on the ship", [this]()
	{
		if (!MotionComponent)
		{
			return;
		}
		APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
		UStaticMeshComponent* Cargo = AttachCargoMesh();
		MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface), Cargo, Planet);
		MotionComponent->Advance(0.3f);
		TestFalse(TEXT("rising"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1.0));
		Planet->Destroy();
		MotionComponent->Advance(0.01f);
		TestFalse(TEXT("cancelled"), MotionComponent->IsPlaying());
		TestTrue(TEXT("shown"), Cargo->IsVisible());
		TestTrue(TEXT("relative location"), Cargo->GetRelativeLocation().Equals(CargoOffset, 1e-3));
	});

	Describe("when a new motion plays over a ToSurface one", [this]()
	{
		It("lets a cargo in flight reach the surface and play the impulse", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Delivered = AttachCargoMesh();
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Delivered, Planet);
			MotionComponent->Advance(0.6f);
			UStaticMeshComponent* PickedUp = AttachCargoMesh();
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface), PickedUp, Planet);
			TestTrue(TEXT("first cargo still flying"), IsValid(Delivered));
			TestFalse(TEXT("no impulse yet"), Planet->ImpulseShell->IsVisible());

			MotionComponent->Advance(0.51f);
			TestFalse(TEXT("first cargo destroyed on the surface"), IsValid(Delivered));
			TestTrue(TEXT("impulse shown"), Planet->ImpulseShell->IsVisible());
			TestTrue(TEXT("new motion still playing"), MotionComponent->IsPlaying());

			MotionComponent->Advance(0.6f);
			TestFalse(TEXT("ended"), MotionComponent->IsPlaying());
			TestTrue(TEXT("picked up cargo on the ship"), PickedUp->GetRelativeLocation().Equals(CargoOffset, 1e-3));
		});

		It("sends a cargo that still waits on the ship to the surface at once", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Delivered = AttachCargoMesh();
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Delivered, Planet);
			MotionComponent->Advance(0.1f);
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface), AttachCargoMesh(), Planet);
			TestTrue(TEXT("first cargo kept"), IsValid(Delivered));
			TestNull(TEXT("first cargo off the ship"), Delivered->GetAttachParent());

			MotionComponent->Advance(0.51f);
			TestFalse(TEXT("first cargo destroyed on the surface"), IsValid(Delivered));
			TestTrue(TEXT("impulse shown"), Planet->ImpulseShell->IsVisible());
		});

		It("destroys the cargo in flight on the ship's reset", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Delivered = AttachCargoMesh();
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Delivered, Planet);
			MotionComponent->Advance(0.6f);
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface), AttachCargoMesh(), Planet);
			Ship->OnReset.Broadcast();
			TestFalse(TEXT("first cargo destroyed"), IsValid(Delivered));
			TestFalse(TEXT("cancelled"), MotionComponent->IsPlaying());
		});
	});

	Describe("events", [this]()
	{
		BeforeEach([this]()
		{
			if (MotionComponent)
			{
				RecordEvents();
			}
		});

		It("tells a delivery's start, the cargo leaving the ship and its landing, in that order", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			const USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			MotionComponent->Play(*Motion, Cargo, Planet);
			TestEqual(TEXT("started"), EventOrder(), TEXT("SpinStarted"));
			if (Events.Num() != 1)
			{
				return;
			}
			TestTrue(TEXT("start: motion"), Events[0].Motion == Motion);
			TestTrue(TEXT("start: planet"), Events[0].Planet == Planet);
			TestTrue(TEXT("start: plan axis"), Events[0].Plan.Axis.Equals(MotionComponent->GetSpinPlan().Axis, 1e-4));
			TestEqual(TEXT("start: trigger angle"), Events[0].Plan.TriggerAngleDeg, 180.f, 1e-3f);

			MotionComponent->Advance(0.4f);
			TestEqual(TEXT("nothing before the release"), EventOrder(), TEXT("SpinStarted"));

			const FVector Start = Cargo->GetComponentLocation();
			MotionComponent->Advance(0.2f);
			TestEqual(TEXT("released"), EventOrder(), TEXT("SpinStarted,CargoLeft"));
			if (Events.Num() != 2)
			{
				return;
			}
			TestTrue(TEXT("release: motion"), Events[1].Motion == Motion);
			TestTrue(TEXT("release: planet"), Events[1].Planet == Planet);
			TestTrue(TEXT("release: where the cargo left the ship"), Events[1].Location.Equals(Start, 1e-3));

			MotionComponent->Advance(0.5f);
			TestEqual(TEXT("landed"), EventOrder(), TEXT("SpinStarted,CargoLeft,CargoArrived"));
			if (Events.Num() != 3)
			{
				return;
			}
			TestTrue(TEXT("landing: motion"), Events[2].Motion == Motion);
			TestTrue(TEXT("landing: planet"), Events[2].Planet == Planet);
			TestTrue(TEXT("landing: on the surface"), Events[2].Location.Equals(SurfacePointToward(*Planet, Start), 1e-2));
			TestTrue(TEXT("landing: the surface normal"), Events[2].Normal.Equals(OutwardNormal(*Planet, Start), 1e-4));
		});

		It("tells a pickup's start, the cargo rising from the surface and its attach, in that order", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::FromSurface);
			Motion->CargoTravelDurationS = 0.2f;
			MotionComponent->Play(*Motion, Cargo, Planet);
			MotionComponent->Advance(0.299f);
			TestEqual(TEXT("nothing before the rise"), EventOrder(), TEXT("SpinStarted"));

			MotionComponent->Advance(0.002f);
			TestEqual(TEXT("rising"), EventOrder(), TEXT("SpinStarted,CargoLeft"));
			if (Events.Num() != 2)
			{
				return;
			}
			TestTrue(TEXT("rise: motion"), Events[1].Motion == Motion);
			TestTrue(TEXT("rise: planet"), Events[1].Planet == Planet);
			TestTrue(TEXT("rise: the surface under the ship"), Events[1].Location.Equals(SurfacePointToward(*Planet, ShipLocation()), 1e-2));

			MotionComponent->Advance(0.21f);
			TestEqual(TEXT("attached"), EventOrder(), TEXT("SpinStarted,CargoLeft,CargoArrived"));
			if (Events.Num() != 3)
			{
				return;
			}
			TestTrue(TEXT("attach: motion"), Events[2].Motion == Motion);
			TestTrue(TEXT("attach: planet"), Events[2].Planet == Planet);
			TestTrue(TEXT("attach: its place on the ship"), Events[2].Location.Equals(Cargo->GetComponentLocation(), 1e-2));
			TestTrue(TEXT("attach: from the planet to the ship"), Events[2].Normal.Equals(OutwardNormal(*Planet, ShipLocation()), 1e-4));
		});

		It("lets a delivery's cargo leave when EndSpin ends the spin early, and land later", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), Cargo, Planet);
			MotionComponent->Advance(0.1f);
			const FVector Start = Cargo->GetComponentLocation();
			MotionComponent->EndSpin();
			TestEqual(TEXT("left at once"), EventOrder(), TEXT("SpinStarted,CargoLeft"));
			TestFalse(TEXT("no spin any more"), MotionComponent->IsSpinning());
			if (Events.Num() == 2)
			{
				TestTrue(TEXT("where the cargo left the ship"), Events[1].Location.Equals(Start, 1e-3));
			}

			MotionComponent->Advance(0.5f);
			TestEqual(TEXT("landed later"), EventOrder(), TEXT("SpinStarted,CargoLeft,CargoArrived"));
		});

		It("tells the cancel and lets no cargo land after it", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), AttachCargoMesh(), Planet);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("cargo in flight"), EventOrder(), TEXT("SpinStarted,CargoLeft"));

			MotionComponent->Cancel();
			TestEqual(TEXT("cancelled"), EventOrder(), TEXT("SpinStarted,CargoLeft,Cancelled"));
			MotionComponent->Advance(1.f);
			TestEqual(TEXT("no landing after the cancel"), EventOrder(), TEXT("SpinStarted,CargoLeft,Cancelled"));
		});

		It("tells the cancel when the ship resets", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			Ship->OnReset.Broadcast();
			TestEqual(TEXT("cancelled"), EventOrder(), TEXT("Cancelled"));
		});

		It("exposes the spin angle, which stays at its last value after the spin and is 0 after a cancel", [this]()
		{
			if (!MotionComponent)
			{
				return;
			}
			TestEqual(TEXT("0 before a spin"), MotionComponent->GetSpinAngleDeg(), 0.f);
			TestFalse(TEXT("not spinning"), MotionComponent->IsSpinning());
			APlanet* Planet = SpawnPlanetAt(VisualControlFrame().GetRightVector());
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), AttachCargoMesh(), Planet);
			TestTrue(TEXT("spinning"), MotionComponent->IsSpinning());
			TestTrue(TEXT("plan axis, control frame"), MotionComponent->GetSpinPlan().Axis.Equals(-FVector::ForwardVector, 1e-4));

			MotionComponent->Advance(0.25f);
			TestEqual(TEXT("a quarter turn"), MotionComponent->GetSpinAngleDeg(), 90.f, 1e-2f);

			MotionComponent->Advance(0.85f);
			TestFalse(TEXT("spin over"), MotionComponent->IsSpinning());
			TestEqual(TEXT("the full turn stays"), MotionComponent->GetSpinAngleDeg(), 360.f, 1e-3f);

			MotionComponent->Cancel();
			TestEqual(TEXT("0 after a cancel"), MotionComponent->GetSpinAngleDeg(), 0.f);
		});
	});

	Describe("effects", [this]()
	{
		BeforeEach([this]()
		{
			StandInEffect = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FX/Speed/NS_SpeedDust.NS_SpeedDust"));
			TestNotNull(TEXT("stand-in effect"), StandInEffect);
		});

		It("plays the spin effect around the ship from the start of the spin, with its swing and end times", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			if (!TestNotNull(TEXT("fx component"), Fx))
			{
				return;
			}
			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::ToSurface), AttachCargoMesh(), SpawnPlanetAt(-VisualControlFrame().GetUpVector()));
			TestEqual(TEXT("one effect"), Fx->GetLiveEffectCount(), 1);
			UNiagaraComponent* Spin = Fx->GetSpinEffect();
			if (!TestNotNull(TEXT("spin effect"), Spin))
			{
				return;
			}
			TestTrue(TEXT("on the visual root"), Spin->GetAttachParent() == Ship->GetVisualRoot());
			TestTrue(TEXT("absolute rotation"), Spin->IsUsingAbsoluteRotation());
			TestTrue(TEXT("solo"), Spin->GetForceSolo());
			TestEqual(TEXT("swing starts at 0"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SwingStartDeg), 0.f);
			TestEqual(TEXT("ends at 1 s"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SpinEndS), 1.f, 1e-4f);
			TestEqual(TEXT("swing starts at 0 s"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SwingStartS), 0.f);
		});

		It("gives the swing's start angle and the spin's end time of a wind-up", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			USpinHandoverMotion* Motion = MakeMotionWithEffects(ECargoTravel::ToSurface);
			Motion->bWindUp = true;
			Motion->WindUpDeg = 60.f;
			Motion->WindUpDurationS = 0.3f;
			MotionComponent->Play(*Motion, AttachCargoMesh(), SpawnPlanetAt(-VisualControlFrame().GetUpVector()));
			UNiagaraComponent* Spin = Ship->CargoHandoverFx->GetSpinEffect();
			if (TestNotNull(TEXT("spin effect"), Spin))
			{
				TestEqual(TEXT("swing starts at -60"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SwingStartDeg), -60.f, 1e-4f);
				TestEqual(TEXT("ends at 1.3 s"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SpinEndS), 1.3f, 1e-4f);
				TestEqual(TEXT("swing starts after the 0.3 s wind-up"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SwingStartS), 0.3f, 1e-4f);
			}
		});

		It("writes the spin angle each refresh, and the final angle once the spin is over", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::ToSurface), AttachCargoMesh(), SpawnPlanetAt(-VisualControlFrame().GetUpVector()));
			UNiagaraComponent* Spin = Fx->GetSpinEffect();
			if (!TestNotNull(TEXT("spin effect"), Spin))
			{
				return;
			}
			MotionComponent->Advance(0.25f);
			Fx->Refresh();
			TestEqual(TEXT("a quarter turn"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SpinAngleDeg), 90.f, 1e-2f);

			MotionComponent->Advance(0.85f);
			Fx->Refresh();
			TestEqual(TEXT("the full turn"), SKKBNiagaraTest::FloatParam(Spin, CargoHandoverFxParams::SpinAngleDeg), 360.f, 1e-3f);
		});

		It("lays the spin plane across the spin axis and keeps its zero angle toward the port wing tip, with no camera", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			const FQuat ControlFrame = VisualControlFrame();
			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::ToSurface), AttachCargoMesh(), SpawnPlanetAt(ControlFrame.GetRightVector()));
			UNiagaraComponent* Spin = Fx->GetSpinEffect();
			if (!TestNotNull(TEXT("spin effect"), Spin))
			{
				return;
			}
			const FVector Axis = ControlFrame.RotateVector(MotionComponent->GetSpinPlan().Axis);
			const FVector PortTip = Ship->GetAttachPointTransform(ESKKBAttachPoint::WingTipLeft).GetLocation() - ShipLocation();
			const FVector Reference = PortTip.IsNearlyZero() ? ControlFrame.GetUpVector() : PortTip;
			const FVector ZeroAngle = (Reference - Axis * FVector::DotProduct(Reference, Axis)).GetSafeNormal();
			TestTrue(TEXT("zero angle toward the port wing tip before the spin"), Spin->GetComponentQuat().GetForwardVector().Equals(ZeroAngle, 1e-3));

			MotionComponent->Advance(0.25f);
			TickShip();
			Fx->Refresh();
			const FQuat Rotation = Spin->GetComponentQuat();
			TestTrue(TEXT("normal along the spin axis"), Rotation.GetUpVector().Equals(Axis, 1e-3));
			TestTrue(TEXT("zero angle stays on the rest position while the model turns"), Rotation.GetForwardVector().Equals(ZeroAngle, 1e-3));
		});

		It("starts the ring at the model point farthest from the spin axis and gives the ring that point's radius", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			const FQuat ControlFrame = VisualControlFrame();
			// A cube hull, so the model has a nose; the port wing tip is 200 cm out.
			Ship->ShipModelMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			Ship->GetAttachPoint(ESKKBAttachPoint::WingTipLeft)->SetWorldLocation(ShipLocation() - ControlFrame.GetRightVector() * 200.0);
			const USpinHandoverMotion* Motion = MakeMotionWithEffects(ECargoTravel::ToSurface);

			MotionComponent->Play(*Motion, AttachCargoMesh(), SpawnPlanetAt(ControlFrame.GetRightVector()));
			UNiagaraComponent* Roll = Fx->GetSpinEffect();
			if (TestNotNull(TEXT("roll: spin effect"), Roll))
			{
				TestTrue(TEXT("roll: zero angle toward the port wing tip"), Roll->GetComponentQuat().GetForwardVector().Equals(-ControlFrame.GetRightVector(), 1e-3));
				TestEqual(TEXT("roll: the tip's radius"), SKKBNiagaraTest::FloatParam(Roll, CargoHandoverFxParams::RingRadiusCm), 200.f, 1e-2f);
			}
			MotionComponent->Cancel();

			MotionComponent->Play(*Motion, AttachCargoMesh(), SpawnPlanetAt(ControlFrame.GetForwardVector()));
			UNiagaraComponent* Pitch = Fx->GetSpinEffect();
			if (!TestNotNull(TEXT("pitch: spin effect"), Pitch))
			{
				return;
			}
			TestTrue(TEXT("pitch: zero angle toward the nose"), Pitch->GetComponentQuat().GetForwardVector().Equals(ControlFrame.GetForwardVector(), 1e-3));
			const float NoseCm = static_cast<float>(Ship->GetModelBox().Max.X);
			TestTrue(TEXT("pitch: the model has a nose"), NoseCm > 1.f);
			TestEqual(TEXT("pitch: the nose's radius"), SKKBNiagaraTest::FloatParam(Pitch, CargoHandoverFxParams::RingRadiusCm), NoseCm, 1e-2f);

			MotionComponent->Advance(0.25f);
			TickShip();
			Fx->Refresh();
			TestTrue(TEXT("pitch: zero angle stays where the nose was while the model turns"), Pitch->GetComponentQuat().GetForwardVector().Equals(ControlFrame.GetForwardVector(), 1e-3));
		});

		It("runs every live effect in real seconds under the frame's own dilation, not the world setting that is already the next frame's", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::ToSurface), AttachCargoMesh(), SpawnPlanetAt(-VisualControlFrame().GetUpVector()));
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("spin effect and release effect"), Fx->GetLiveEffectCount(), 2);

			World->DeltaRealTimeSeconds = 1.f / 60.f;
			World->DeltaTimeSeconds = 0.25f / 60.f;
			World->GetWorldSettings()->SetTimeDilation(0.25f);
			Fx->Refresh();
			for (const UNiagaraComponent* Effect : Fx->GetLiveEffects())
			{
				TestEqual(TEXT("custom dilation 1 / 0.25"), Effect->GetCustomTimeDilation(), 4.f, 1e-3f);
			}
			World->DeltaTimeSeconds = 0.5f / 60.f;
			Fx->Refresh();
			for (const UNiagaraComponent* Effect : Fx->GetLiveEffects())
			{
				TestEqual(TEXT("the frame still dilated by 0.5 while the setting is 0.25"), Effect->GetCustomTimeDilation(), 2.f, 1e-3f);
			}
			World->GetWorldSettings()->SetTimeDilation(1.f);
			World->DeltaTimeSeconds = 1.f / 60.f;
			Fx->Refresh();
			for (const UNiagaraComponent* Effect : Fx->GetLiveEffects())
			{
				TestEqual(TEXT("custom dilation back to 1"), Effect->GetCustomTimeDilation(), 1.f, 1e-3f);
			}
		});

		It("plays a delivery's release effect on the ship and its landing effect on the planet, one each", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::ToSurface), Cargo, Planet);
			MotionComponent->Advance(0.4f);
			TestEqual(TEXT("the spin effect only"), Fx->GetLiveEffectCount(), 1);

			const FVector Start = Cargo->GetComponentLocation();
			MotionComponent->Advance(0.2f);
			if (!TestEqual(TEXT("the release effect added"), Fx->GetLiveEffectCount(), 2))
			{
				return;
			}
			const UNiagaraComponent* Release = Fx->GetLiveEffects().Last();
			TestTrue(TEXT("release: on the ship"), Release->GetAttachParent() == Ship->GetVisualRoot());
			TestTrue(TEXT("release: where the cargo left"), Release->GetComponentLocation().Equals(Start, 1e-2));
			TestTrue(TEXT("release: absolute rotation"), Release->IsUsingAbsoluteRotation());
			TestTrue(TEXT("release: absolute scale"), Release->IsUsingAbsoluteScale());
			TestTrue(TEXT("release: solo"), Release->GetForceSolo());
			TestTrue(TEXT("release: surface normal"),
				FVector(SKKBNiagaraTest::VectorParam(Release, CargoHandoverFxParams::SurfaceNormal)).Equals(OutwardNormal(*Planet, Start), 1e-4));
			TestEqual(TEXT("release: no camera, full size"), SKKBNiagaraTest::FloatParam(Release, CargoHandoverFxParams::ViewDistanceScale), 1.f);

			MotionComponent->Advance(0.5f);
			if (!TestEqual(TEXT("the landing effect added"), Fx->GetLiveEffectCount(), 3))
			{
				return;
			}
			const UNiagaraComponent* Landing = Fx->GetLiveEffects().Last();
			const FVector Normal = OutwardNormal(*Planet, Start);
			TestTrue(TEXT("landing: on the planet"), Landing->GetAttachParent() == Planet->GetRootComponent());
			TestTrue(TEXT("landing: on the surface"), Landing->GetComponentLocation().Equals(SurfacePointToward(*Planet, Start), 1e-2));
			TestTrue(TEXT("landing: its up along the normal"), Landing->GetComponentQuat().GetUpVector().Equals(Normal, 1e-4));
			TestTrue(TEXT("landing: surface normal"),
				FVector(SKKBNiagaraTest::VectorParam(Landing, CargoHandoverFxParams::SurfaceNormal)).Equals(Normal, 1e-4));
			TestEqual(TEXT("landing: no camera, full size"), SKKBNiagaraTest::FloatParam(Landing, CargoHandoverFxParams::ViewDistanceScale), 1.f);
			TestEqual(TEXT("the spin effect has the landing's time in the spin"),
				SKKBNiagaraTest::FloatParam(Fx->GetSpinEffect(), CargoHandoverFxParams::AccentS), 1.1f, 1e-3f);
		});

		It("gives the new spin effect no arrival time when an earlier delivery lands", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			const USpinHandoverMotion* Motion = MakeMotionWithEffects(ECargoTravel::ToSurface);
			MotionComponent->Play(*Motion, AttachCargoMesh(), Planet);
			MotionComponent->Advance(0.6f);
			MotionComponent->Play(*Motion, AttachCargoMesh(), Planet);
			MotionComponent->Advance(0.5f);
			TestEqual(TEXT("the earlier landing's effect and the new release's added"), Fx->GetLiveEffectCount(), 5);
			TestEqual(TEXT("not written by the earlier landing"),
				SKKBNiagaraTest::FloatParam(Fx->GetSpinEffect(), CargoHandoverFxParams::AccentS), -1.f);
			MotionComponent->Advance(0.5f);
			TestEqual(TEXT("its own landing's time"),
				SKKBNiagaraTest::FloatParam(Fx->GetSpinEffect(), CargoHandoverFxParams::AccentS), 1.f, 1e-3f);
		});

		It("plays a pickup's rise effect on the planet and its attach effect on the ship, one each", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			UStaticMeshComponent* Cargo = AttachCargoMesh();
			USpinHandoverMotion* Motion = MakeMotionWithEffects(ECargoTravel::FromSurface);
			Motion->CargoTravelDurationS = 0.2f;
			MotionComponent->Play(*Motion, Cargo, Planet);
			TestEqual(TEXT("the spin effect has the time the cargo is due on the ship"),
				SKKBNiagaraTest::FloatParam(Fx->GetSpinEffect(), CargoHandoverFxParams::AccentDueS), 0.5f, 1e-3f);
			MotionComponent->Advance(0.301f);
			if (!TestEqual(TEXT("the rise effect added"), Fx->GetLiveEffectCount(), 2))
			{
				return;
			}
			const UNiagaraComponent* Rise = Fx->GetLiveEffects().Last();
			TestTrue(TEXT("rise: on the planet"), Rise->GetAttachParent() == Planet->GetRootComponent());
			TestTrue(TEXT("rise: on the surface under the ship"), Rise->GetComponentLocation().Equals(SurfacePointToward(*Planet, ShipLocation()), 1e-2));
			TestTrue(TEXT("rise: its up along the normal"), Rise->GetComponentQuat().GetUpVector().Equals(OutwardNormal(*Planet, ShipLocation()), 1e-4));

			MotionComponent->Advance(0.21f);
			if (!TestEqual(TEXT("the attach effect added"), Fx->GetLiveEffectCount(), 3))
			{
				return;
			}
			const UNiagaraComponent* Attach = Fx->GetLiveEffects().Last();
			TestTrue(TEXT("attach: on the ship"), Attach->GetAttachParent() == Ship->GetVisualRoot());
			TestTrue(TEXT("attach: its place on the ship"), Attach->GetComponentLocation().Equals(Cargo->GetComponentLocation(), 1e-2));
			TestTrue(TEXT("attach: from the planet to the ship"),
				FVector(SKKBNiagaraTest::VectorParam(Attach, CargoHandoverFxParams::SurfaceNormal)).Equals(OutwardNormal(*Planet, ShipLocation()), 1e-4));
			TestEqual(TEXT("the spin effect has the attach's time in the spin"),
				SKKBNiagaraTest::FloatParam(Fx->GetSpinEffect(), CargoHandoverFxParams::AccentS), 0.511f, 1e-3f);
		});

		It("plays nothing for an effect field that is empty", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			MotionComponent->Play(*DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface), AttachCargoMesh(), Planet);
			MotionComponent->Advance(1.6f);
			TestEqual(TEXT("no effect for a whole delivery"), Fx->GetLiveEffectCount(), 0);
			TestNull(TEXT("no spin effect"), Fx->GetSpinEffect());

			USpinHandoverMotion* OnlyLanding = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			OnlyLanding->CargoArrivedEffect = StandInEffect;
			MotionComponent->Play(*OnlyLanding, AttachCargoMesh(), Planet);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("no spin and release effects"), Fx->GetLiveEffectCount(), 0);
			MotionComponent->Advance(1.f);
			TestEqual(TEXT("the landing effect only"), Fx->GetLiveEffectCount(), 1);
		});

		It("leaves an earlier spin effect to finish and gives it no more angles", [this]()
		{
			if (!MotionComponent || !StandInEffect)
			{
				return;
			}
			UCargoHandoverFxComponent* Fx = Ship->CargoHandoverFx;
			APlanet* Planet = SpawnPlanetAt(-VisualControlFrame().GetUpVector());
			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::FromSurface), AttachCargoMesh(), Planet);
			UNiagaraComponent* First = Fx->GetSpinEffect();
			MotionComponent->Advance(0.25f);
			Fx->Refresh();
			TestEqual(TEXT("first at a quarter turn"), SKKBNiagaraTest::FloatParam(First, CargoHandoverFxParams::SpinAngleDeg), 90.f, 1e-2f);

			MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::FromSurface), AttachCargoMesh(), Planet);
			UNiagaraComponent* Second = Fx->GetSpinEffect();
			TestTrue(TEXT("a new spin effect"), Second != nullptr && Second != First);
			TestTrue(TEXT("the first stays"), IsValid(First));
			MotionComponent->Advance(0.1f);
			Fx->Refresh();
			TestEqual(TEXT("second follows the new spin"), SKKBNiagaraTest::FloatParam(Second, CargoHandoverFxParams::SpinAngleDeg), 36.f, 1e-2f);
			TestEqual(TEXT("first keeps its last angle"), SKKBNiagaraTest::FloatParam(First, CargoHandoverFxParams::SpinAngleDeg), 90.f, 1e-2f);
		});

		Describe("destroys every live effect at once", [this]()
		{
			BeforeEach([this]()
			{
				LiveAtLanding.Reset();
				if (!MotionComponent || !StandInEffect)
				{
					return;
				}
				MotionComponent->Play(*MakeMotionWithEffects(ECargoTravel::ToSurface), AttachCargoMesh(), SpawnPlanetAt(-VisualControlFrame().GetUpVector()));
				MotionComponent->Advance(0.6f);
				MotionComponent->Advance(0.5f);
				for (UNiagaraComponent* Effect : Ship->CargoHandoverFx->GetLiveEffects())
				{
					LiveAtLanding.Add(Effect);
				}
				TestEqual(TEXT("the spin, release and landing effects live"), LiveAtLanding.Num(), 3);
			});

			It("on a cancel", [this]()
			{
				if (LiveAtLanding.IsEmpty())
				{
					return;
				}
				MotionComponent->Cancel();
				TestEqual(TEXT("no live effect"), Ship->CargoHandoverFx->GetLiveEffectCount(), 0);
				TestNull(TEXT("no spin effect"), Ship->CargoHandoverFx->GetSpinEffect());
				for (const TWeakObjectPtr<UNiagaraComponent>& Effect : LiveAtLanding)
				{
					TestFalse(TEXT("effect destroyed"), Effect.IsValid());
				}
			});

			It("on the ship's reset", [this]()
			{
				if (LiveAtLanding.IsEmpty())
				{
					return;
				}
				Ship->OnReset.Broadcast();
				TestEqual(TEXT("no live effect"), Ship->CargoHandoverFx->GetLiveEffectCount(), 0);
				for (const TWeakObjectPtr<UNiagaraComponent>& Effect : LiveAtLanding)
				{
					TestFalse(TEXT("effect destroyed"), Effect.IsValid());
				}
			});
		});
	});

	Describe("hull rim", [this]()
	{
		const float FadeS = 0.2f;

		const auto HullRim = [this]()
		{
			const TArray<float>& Data = Ship->GetPartComponent(ESKKBShipPart::Hull)->GetCustomPrimitiveData().Data;
			return Data.IsValidIndex(SKKBRewardFx::HullRimDataIndex) ? Data[SKKBRewardFx::HullRimDataIndex] : 0.f;
		};

		const auto PlayWithRims = [this, FadeS](float OnCargoLeft, float OnCargoArrived)
		{
			USpinHandoverMotion* Motion = DeliveryTest::MakeSpinMotion(ECargoTravel::ToSurface);
			Motion->HullRimOnCargoLeft = OnCargoLeft;
			Motion->HullRimOnCargoArrived = OnCargoArrived;
			Motion->HullRimFadeS = FadeS;
			MotionComponent->Play(*Motion, AttachCargoMesh(), SpawnPlanetAt(-VisualControlFrame().GetUpVector()));
		};

		const auto RefreshAfterRealSeconds = [this](float DeltaRealS)
		{
			World->DeltaRealTimeSeconds = DeltaRealS;
			Ship->CargoHandoverFx->Refresh();
		};

		It("lights the hull to the strength on the cargo leaving and fades it over the fade time in real seconds", [this, HullRim, PlayWithRims, RefreshAfterRealSeconds]()
		{
			if (!MotionComponent)
			{
				return;
			}
			PlayWithRims(0.3f, 0.5f);
			TestEqual(TEXT("dark before the cargo leaves"), HullRim(), 0.f);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("on the accent"), HullRim(), 0.3f);
			RefreshAfterRealSeconds(0.05f);
			TestEqual(TEXT("the accent's own frame stays full"), HullRim(), 0.3f);
			RefreshAfterRealSeconds(0.05f);
			TestEqual(TEXT("a quarter of the fade"), HullRim(), 0.225f, 1e-4f);
			RefreshAfterRealSeconds(0.05f);
			TestEqual(TEXT("half way"), HullRim(), 0.15f, 1e-4f);
			for (int32 Step = 0; Step < 4; ++Step)
			{
				RefreshAfterRealSeconds(0.05f);
			}
			TestEqual(TEXT("after the fade"), HullRim(), 0.f);
		});

		It("lights the hull to its own strength on the cargo's arrival", [this, HullRim, PlayWithRims]()
		{
			if (!MotionComponent)
			{
				return;
			}
			PlayWithRims(0.f, 0.4f);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("nothing on the leaving"), HullRim(), 0.f);
			MotionComponent->Advance(0.5f);
			TestEqual(TEXT("on the arrival"), HullRim(), 0.4f);
		});

		It("shows the larger of the two running accents", [this, HullRim, PlayWithRims, RefreshAfterRealSeconds]()
		{
			if (!MotionComponent)
			{
				return;
			}
			PlayWithRims(0.6f, 0.4f);
			MotionComponent->Advance(0.6f);
			MotionComponent->Advance(0.5f);
			TestEqual(TEXT("the leaving's is larger"), HullRim(), 0.6f);
			RefreshAfterRealSeconds(0.05f);
			RefreshAfterRealSeconds(0.1f);
			TestEqual(TEXT("the leaving's, half faded, still wins over the arrival's"), HullRim(), 0.3f, 1e-4f);
			RefreshAfterRealSeconds(0.1f);
			TestEqual(TEXT("both gone"), HullRim(), 0.f);
		});

		It("keeps the accent of another source while its own is gone, and lights the larger of the two", [this, HullRim, PlayWithRims]()
		{
			if (!MotionComponent)
			{
				return;
			}
			Ship->SetHullGlow(TEXT("OtherSource"), { 0.35f, 0.1f });
			PlayWithRims(0.3f, 0.5f);
			TestEqual(TEXT("the other source alone"), HullRim(), 0.35f);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("the other source is larger"), HullRim(), 0.35f);
			MotionComponent->Cancel();
			TestEqual(TEXT("the cancel takes only the handover's accents"), HullRim(), 0.35f);
			Ship->SetHullGlow(TEXT("OtherSource"), {});
			TestEqual(TEXT("dark"), HullRim(), 0.f);
		});

		It("writes the flash gold on every part, and a flashing source's colour wins over it", [this, PlayWithRims]()
		{
			if (!MotionComponent)
			{
				return;
			}
			const auto ColourOf = [this](const ESKKBShipPart Part)
			{
				const TArray<float>& Data = Ship->GetPartComponent(Part)->GetCustomPrimitiveData().Data;
				const int32 First = SKKBRewardFx::HullFlashColourDataIndex;
				return Data.IsValidIndex(First + 2) ? FLinearColor(Data[First], Data[First + 1], Data[First + 2]) : FLinearColor(-1.f, -1.f, -1.f);
			};
			PlayWithRims(0.3f, 0.5f);
			MotionComponent->Advance(0.6f);
			for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
			{
				TestTrue(FString::Printf(TEXT("part %d is gold"), Index),
					ColourOf(static_cast<ESKKBShipPart>(Index)).Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
			}
			const FLinearColor Blue(0.f, 0.f, 1.f);
			Ship->SetHullGlow(TEXT("Flashing"), { 0.f, 0.2f, Blue });
			TestTrue(TEXT("the flashing source's colour"), ColourOf(ESKKBShipPart::Hull).Equals(Blue, 1e-5f));
			TestEqual(TEXT("the handover's rim still shows"), Ship->GetPartComponent(ESKKBShipPart::Hull)->GetCustomPrimitiveData().Data[SKKBRewardFx::HullRimDataIndex], 0.3f);
			Ship->SetHullGlow(TEXT("Flashing"), {});
			TestTrue(TEXT("flash gold again"), ColourOf(ESKKBShipPart::Hull).Equals(SKKBRewardFx::HullFlashGold, 1e-5f));
		});

		It("clears on a cancel and on the ship's reset", [this, HullRim, PlayWithRims]()
		{
			if (!MotionComponent)
			{
				return;
			}
			PlayWithRims(0.3f, 0.5f);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("lit"), HullRim(), 0.3f);
			MotionComponent->Cancel();
			TestEqual(TEXT("cancelled"), HullRim(), 0.f);

			PlayWithRims(0.3f, 0.5f);
			MotionComponent->Advance(0.6f);
			TestEqual(TEXT("lit again"), HullRim(), 0.3f);
			Ship->OnReset.Broadcast();
			TestEqual(TEXT("reset"), HullRim(), 0.f);
		});
	});

	Describe("handover assets", [this]()
	{
		It("exposes the user parameters the fx component writes to a spin effect", [this]()
		{
			const FNiagaraTypeDefinition Float = FNiagaraTypeDefinition::GetFloatDef();
			const TCHAR* SpinSystems[] = {
				TEXT("/Game/FX/Handover/NS_HandoverPickupSpin.NS_HandoverPickupSpin"),
				TEXT("/Game/FX/Handover/NS_HandoverDeliverySpin.NS_HandoverDeliverySpin") };
			for (const TCHAR* Path : SpinSystems)
			{
				const UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path);
				if (!TestNotNull(Path, System))
				{
					continue;
				}
				for (const FName& Param : { CargoHandoverFxParams::SpinAngleDeg, CargoHandoverFxParams::SwingStartDeg, CargoHandoverFxParams::SpinEndS,
					CargoHandoverFxParams::SwingStartS, CargoHandoverFxParams::AccentS, CargoHandoverFxParams::AccentDueS,
					CargoHandoverFxParams::RingRadiusCm })
				{
					TestTrue(*FString::Printf(TEXT("%s exposes %s"), Path, *Param.ToString()), SKKBNiagaraTest::Exposes(System, Float, Param));
				}
			}
		});

		It("exposes the user parameters the fx component writes to a cargo effect", [this]()
		{
			const TCHAR* CargoSystems[] = {
				TEXT("/Game/FX/Handover/NS_HandoverPickupLaunch.NS_HandoverPickupLaunch"),
				TEXT("/Game/FX/Handover/NS_HandoverPickupAttach.NS_HandoverPickupAttach"),
				TEXT("/Game/FX/Handover/NS_HandoverDeliveryRelease.NS_HandoverDeliveryRelease"),
				TEXT("/Game/FX/Handover/NS_HandoverDeliveryContact.NS_HandoverDeliveryContact") };
			for (const TCHAR* Path : CargoSystems)
			{
				const UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, Path);
				if (!TestNotNull(Path, System))
				{
					continue;
				}
				TestTrue(*FString::Printf(TEXT("%s exposes %s"), Path, *CargoHandoverFxParams::SurfaceNormal.ToString()),
					SKKBNiagaraTest::Exposes(System, FNiagaraTypeDefinition::GetVec3Def(), CargoHandoverFxParams::SurfaceNormal));
				TestTrue(*FString::Printf(TEXT("%s exposes %s"), Path, *CargoHandoverFxParams::ViewDistanceScale.ToString()),
					SKKBNiagaraTest::Exposes(System, FNiagaraTypeDefinition::GetFloatDef(), CargoHandoverFxParams::ViewDistanceScale));
			}
		});

		It("has both special handover motions playing their cargo effects", [this]()
		{
			const USpinHandoverMotion* Pickup = LoadObject<USpinHandoverMotion>(nullptr, TEXT("/Game/Delivery/DA_HandoverMotion_SpecialPickup.DA_HandoverMotion_SpecialPickup"));
			const USpinHandoverMotion* Delivery = LoadObject<USpinHandoverMotion>(nullptr, TEXT("/Game/Delivery/DA_HandoverMotion_SpecialDelivery.DA_HandoverMotion_SpecialDelivery"));
			if (!TestNotNull(TEXT("pickup motion"), Pickup) || !TestNotNull(TEXT("delivery motion"), Delivery))
			{
				return;
			}
			TestEqual(TEXT("pickup cargo-left system"), GetNameSafe(Pickup->CargoLeftEffect), FString(TEXT("NS_HandoverPickupLaunch")));
			TestEqual(TEXT("pickup cargo-arrived system"), GetNameSafe(Pickup->CargoArrivedEffect), FString(TEXT("NS_HandoverPickupAttach")));
			TestEqual(TEXT("delivery cargo-left system"), GetNameSafe(Delivery->CargoLeftEffect), FString(TEXT("NS_HandoverDeliveryRelease")));
			TestEqual(TEXT("delivery cargo-arrived system"), GetNameSafe(Delivery->CargoArrivedEffect), FString(TEXT("NS_HandoverDeliveryContact")));
		});

		It("has both special handover motions playing their ring systems", [this]()
		{
			const USpinHandoverMotion* Pickup = LoadObject<USpinHandoverMotion>(nullptr, TEXT("/Game/Delivery/DA_HandoverMotion_SpecialPickup.DA_HandoverMotion_SpecialPickup"));
			const USpinHandoverMotion* Delivery = LoadObject<USpinHandoverMotion>(nullptr, TEXT("/Game/Delivery/DA_HandoverMotion_SpecialDelivery.DA_HandoverMotion_SpecialDelivery"));
			if (!TestNotNull(TEXT("pickup motion"), Pickup) || !TestNotNull(TEXT("delivery motion"), Delivery))
			{
				return;
			}
			TestEqual(TEXT("pickup ring system"), GetNameSafe(Pickup->SpinEffect), FString(TEXT("NS_HandoverPickupSpin")));
			TestEqual(TEXT("delivery ring system"), GetNameSafe(Delivery->SpinEffect), FString(TEXT("NS_HandoverDeliverySpin")));
			TestEqual(TEXT("pickup ring facing"), Pickup->RingMinFacing, 0.5f, 1e-4f);
			TestEqual(TEXT("delivery ring facing"), Delivery->RingMinFacing, 0.5f, 1e-4f);
		});

#if WITH_EDITOR
		It("gives every cargo type a motion and a slow motion for both the pickup and the delivery", [this]()
		{
			IAssetRegistry& Registry = IAssetRegistry::GetChecked();
			Registry.ScanPathsSynchronous({ TEXT("/Game/Delivery") });
			TArray<FAssetData> CargoTypes;
			Registry.GetAssetsByClass(UCargoTypeDefinition::StaticClass()->GetClassPathName(), CargoTypes);
			TestTrue(TEXT("found cargo types"), CargoTypes.Num() > 0);
			for (const FAssetData& Asset : CargoTypes)
			{
				const UCargoTypeDefinition* CargoType = Cast<UCargoTypeDefinition>(Asset.GetAsset());
				const FString Name = Asset.AssetName.ToString();
				if (!TestNotNull(*Name, CargoType))
				{
					continue;
				}
				TestNotNull(*(Name + TEXT(" PickupMotion")), CargoType->PickupMotion.Get());
				TestNotNull(*(Name + TEXT(" DeliveryMotion")), CargoType->DeliveryMotion.Get());
				TestNotNull(*(Name + TEXT(" PickupSlowMotion")), CargoType->PickupSlowMotion.Get());
				TestNotNull(*(Name + TEXT(" DeliverySlowMotion")), CargoType->DeliverySlowMotion.Get());
			}
		});
#endif
	});
}

#endif

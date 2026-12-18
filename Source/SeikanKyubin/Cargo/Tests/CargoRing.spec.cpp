#include "Misc/AutomationTest.h"

#include "Algo/Count.h"
#include "Audio/SKKBSfx.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoLaunchModule.h"
#include "Cargo/CargoReceiverComponent.h"
#include "Cargo/CargoRing.h"
#include "Cargo/ShipCargoTuning.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameRound/GameRoundClockComponent.h"
#include "HAL/IConsoleManager.h"
#include "Ship/SKKBShipPawn.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoRingSpec, "SKKB.Cargo.Ring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;

	static UShipCargoTuning* NewTuning(const int32 InitialCount, const int32 Capacity)
	{
		UShipCargoTuning* Tuning = NewObject<UShipCargoTuning>();
		Tuning->InitialCount = InitialCount;
		Tuning->Capacity = Capacity;
		// The "colour share" specs set the share; the rest fill the ring with one colour.
		Tuning->MaxColourShare = 1.f;
		return Tuning;
	}

	/** A bare test world does not begin play on its own, so the ring's BeginPlay is dispatched here. */
	ACargoRing* SpawnRing(const int32 InitialCount, const int32 Capacity = 5)
	{
		ACargoRing* Ring = World->SpawnActor<ACargoRing>(FVector(300.0, -200.0, 50.0), FRotator(0.0, 30.0, 0.0));
		Ring->Tuning = NewTuning(InitialCount, Capacity);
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

	/** What a source hands over for a free cargo at Location: twice the default size, tumbled off its held rotation. */
	FCargoPickup MakeFreePickup(const FVector& Location, const UCargoDefinition* Definition = nullptr) const
	{
		const UCargoDefinition& Kind = Definition ? *Definition : *GetDefault<UCargoDefinition>();
		const FQuat Tumble(FVector::ForwardVector, FMath::DegreesToRadians(70.0));
		return FCargoPickup{ Definition, FTransform(Tumble, Location, Kind.GetMeshScale(2.f)) };
	}

	double GetEdgeCm(const ACargoRing* Ring, const int32 Index) const
	{
		const UCargoDefinition* Definition = Ring->GetSlotDefinition(Index);
		const UStaticMesh* Mesh = (Definition ? Definition : GetDefault<UCargoDefinition>())->Mesh;
		return Mesh->GetBoundingBox().GetSize().GetMax() * Ring->GetSlotTransform(Index).GetScale3D().GetMax();
	}

	/** The slot's mesh as drawn, in the ring's OrbitRoot space. */
	FTransform GetSlotInOrbitSpace(const ACargoRing* Ring, const int32 Index) const
	{
		return Ring->GetSlotTransform(Index).GetRelativeTransform(Ring->GetOrbitRoot()->GetComponentTransform());
	}

	FVector GetPlaceOnRing(const ACargoRing* Ring, const int32 Index) const
	{
		return GetSlotInOrbitSpace(Ring, Index).GetLocation();
	}

	/** A ring with a radius range and a height range, so each cargo's place is its own. */
	ACargoRing* SpawnThickRing(const int32 InitialCount, const int32 Seed)
	{
		ACargoRing* Ring = World->SpawnActor<ACargoRing>();
		Ring->Tuning = NewTuning(InitialCount, 60);
		Ring->OrbitSpeedDegS = 0.f;
		Ring->InnerRadiusCm = 150.f;
		Ring->OuterRadiusCm = 300.f;
		Ring->HeightRangeCm = FFloatInterval(-40.f, 40.f);
		Ring->Seed = Seed;
		Ring->DispatchBeginPlay();
		return Ring;
	}

	int32 CountCargoActors() const
	{
		int32 Count = 0;
		for (TActorIterator<ACargoActor> It(World); It; ++It)
		{
			++Count;
		}
		return Count;
	}

	TArray<UInstancedStaticMeshComponent*> GetKindMeshes(const ACargoRing* Ring) const
	{
		TArray<UInstancedStaticMeshComponent*> Meshes;
		Ring->GetComponents(Meshes);
		return Meshes;
	}

	int32 GetInstanceTotal(const ACargoRing* Ring) const
	{
		int32 Total = 0;
		for (const UInstancedStaticMeshComponent* Mesh : GetKindMeshes(Ring))
		{
			Total += Mesh->GetInstanceCount();
		}
		return Total;
	}

	/** The kind mesh tinted with the definition's colour; each definition in these specs has its own colour. */
	const UInstancedStaticMeshComponent* FindKindMesh(const ACargoRing* Ring, const UCargoDefinition* Definition) const
	{
		const UCargoDefinition* Kind = Definition ? Definition : GetDefault<UCargoDefinition>();
		for (const UInstancedStaticMeshComponent* Mesh : GetKindMeshes(Ring))
		{
			const TArray<float>& Data = Mesh->GetCustomPrimitiveData().Data;
			if (Data.Num() >= 4 && FMath::IsNearlyEqual(Data[1], Kind->Colour.R, 1.e-4f)
				&& FMath::IsNearlyEqual(Data[2], Kind->Colour.G, 1.e-4f) && FMath::IsNearlyEqual(Data[3], Kind->Colour.B, 1.e-4f))
			{
				return Mesh;
			}
		}
		return nullptr;
	}

	/** The one cargo actor the ring launched; null, with a failure, unless there is exactly one. */
	ACargoActor* GetLaunchedCargo(const ACargoRing* Ring)
	{
		ACargoActor* Launched = nullptr;
		int32 Count = 0;
		for (TActorIterator<ACargoActor> It(World); It; ++It)
		{
			if (It->GetOwner() == Ring)
			{
				Launched = *It;
				++Count;
			}
		}
		TestEqual(TEXT("cargo actors the ring launched"), Count, 1);
		return Count == 1 ? Launched : nullptr;
	}

	UCargoDefinition* NewKind(const FLinearColor& Colour, const EPlanetColour PlanetColour = EPlanetColour::None)
	{
		UCargoDefinition* Kind = NewObject<UCargoDefinition>();
		Kind->Colour = Colour;
		Kind->PlanetColour = PlanetColour;
		return Kind;
	}

	/** A receiver of Colour on a bare actor at Location, with a 100 cm surface. */
	UCargoReceiverComponent* SpawnReceiver(const FVector& Location, const EPlanetColour Colour, const int32 SatisfactionTarget)
	{
		AActor* Carrier = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform(Location));
		USceneComponent* Root = NewObject<USceneComponent>(Carrier);
		Carrier->SetRootComponent(Root);
		Root->RegisterComponent();
		// The actor had no root when it spawned, so the spawn transform was dropped.
		Carrier->SetActorLocation(Location);
		UCargoReceiverComponent* Receiver = NewObject<UCargoReceiverComponent>(Carrier);
		Receiver->SetupAttachment(Root);
		Receiver->RegisterComponent();
		Receiver->Configure(Colour, SatisfactionTarget, 100.f);
		return Receiver;
	}

	/** An unspun ring on one cargo of each colour in Colours, in that order, settled on the ring. */
	ACargoRing* SpawnRingOf(const TArray<EPlanetColour>& Colours)
	{
		ACargoRing* Ring = SpawnRing(0, 10);
		for (const EPlanetColour Colour : Colours)
		{
			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), NewKind(FLinearColor::White, Colour)));
		}
		Ring->StepRing(Ring->PickupBlendS + Ring->RespaceS + 0.1f);
		return Ring;
	}

	/** A game state carrying a round clock, set as the world's. */
	UGameRoundClockComponent* AddRoundClock()
	{
		AGameStateBase* GameState = World->SpawnActor<AGameStateBase>();
		World->SetGameState(GameState);
		UGameRoundClockComponent* RoundClock = NewObject<UGameRoundClockComponent>(GameState);
		RoundClock->RegisterComponent();
		return RoundClock;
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

		It("a ring without a tuning uses the class defaults", [this]()
		{
			ACargoRing* Ring = World->SpawnActor<ACargoRing>();
			Ring->DispatchBeginPlay();
			TestNull(TEXT("no tuning"), Ring->Tuning.Get());
			TestEqual(TEXT("capacity"), Ring->GetCapacity(), 5);
		});

		It("reads the capacity from its tuning at the time of use", [this]()
		{
			ACargoRing* Ring = SpawnRing(0, 3);
			Ring->AddCargo(3);
			TestTrue(TEXT("full at 3"), Ring->IsFull());
			Ring->Tuning->Capacity = 4;
			TestFalse(TEXT("not full at 4"), Ring->IsFull());
			TestEqual(TEXT("added"), Ring->AddCargo(1), 1);
		});

		It("takes an upgraded capacity over the tuning's, and 0 goes back to it", [this]()
		{
			ACargoRing* Ring = SpawnRing(0, 3);
			Ring->SetUpgradedCapacity(6);
			TestEqual(TEXT("upgraded"), Ring->GetCapacity(), 6);
			TestEqual(TEXT("added"), Ring->AddCargo(10), 6);
			Ring->SetUpgradedCapacity(0);
			TestEqual(TEXT("back to the tuning"), Ring->GetCapacity(), 3);
			TestEqual(TEXT("the held cargo stay"), Ring->GetHeldCount(), 6);
			TestTrue(TEXT("full"), Ring->IsFull());
		});

		It("the saved ring Blueprint keeps the game's numbers", [this]()
		{
			const UClass* RingClass = LoadClass<ACargoRing>(nullptr, TEXT("/Game/Cargo/BP_SaturnRing.BP_SaturnRing_C"));
			if (!TestNotNull(TEXT("ring class"), RingClass))
			{
				return;
			}
			const ACargoRing* Defaults = RingClass->GetDefaultObject<ACargoRing>();
			if (!TestNotNull(TEXT("tuning"), Defaults->Tuning.Get()))
			{
				return;
			}
			TestEqual(TEXT("capacity"), Defaults->GetCapacity(), 60);
			TestEqual(TEXT("launch cooldown"), Defaults->GetTuning().LaunchCooldownS, 0.25f);
			TestEqual(TEXT("pickup radius"), Defaults->GetTuning().PickupRadiusCm, 1000.f);
			TestEqual(TEXT("shoot range"), Defaults->GetTuning().ShootRangeM, 300.f);
			TestEqual(TEXT("auto send range"), Defaults->GetTuning().AutoSendRangeM, 30.f);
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
			const FTransform InOrbit = GetSlotInOrbitSpace(Ring, 1);
			TestTrue(TEXT("at 90 degrees on the radius"), InOrbit.GetLocation().Equals(FVector(0.0, Ring->InnerRadiusCm, 0.0), 0.01));
			TestTrue(TEXT("unturned"), InOrbit.GetRotation().Equals(FQuat::Identity));
			TestEqual(TEXT("at its definition's edge"), GetEdgeCm(Ring, 1), 50.0, 0.01);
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
			TestNull(TEXT("definition 2"), Ring->GetSlotDefinition(2));
			TestTrue(TEXT("transform 2"), Ring->GetSlotTransform(2).Equals(FTransform::Identity));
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

			const FRotator SelfSpin = GetSlotInOrbitSpace(Ring, 0).Rotator();
			TestFalse(TEXT("mesh turned"), SelfSpin.IsNearlyZero());
			TestTrue(TEXT("yaw only"), FMath::IsNearlyZero(SelfSpin.Pitch, 0.01) && FMath::IsNearlyZero(SelfSpin.Roll, 0.01));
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
			Ring->InnerRadiusCm = 300.f;
			Ring->OuterRadiusCm = 300.f;
			Ring->StepRing(0.01f);
			const FVector Location = GetPlaceOnRing(Ring, 1);
			TestTrue(*FString::Printf(TEXT("cargo 1 at %s"), *Location.ToString()), Location.Equals(FVector(0.0, 300.0, 0.0), 0.01));
		});

		It("scales the cargo's edge by MaxCargoScale", [this]()
		{
			ACargoRing* Ring = World->SpawnActor<ACargoRing>();
			Ring->Tuning = NewTuning(1, 5);
			Ring->MaxCargoScale = 2.f;
			Ring->DispatchBeginPlay();
			TestEqual(TEXT("longest side"), GetEdgeCm(Ring, 0), 100.0, 0.01);
		});

		It("re-applies a changed MaxCargoScale to the held cargo on the next step", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->MaxCargoScale = 3.f;
			Ring->StepRing(0.01f);
			TestEqual(TEXT("longest side"), GetEdgeCm(Ring, 1), 150.0, 0.01);
		});
	});

	Describe("size", [this]()
	{
		It("starts empty by default", [this]()
		{
			ACargoRing* Ring = World->SpawnActor<ACargoRing>();
			Ring->DispatchBeginPlay();
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
		});

		It("holds up to 60 cargo", [this]()
		{
			TestEqual(TEXT("held"), SpawnRing(60, 60)->GetHeldCount(), 60);
		});

		It("keeps MaxCargoScale while the cargo fit their arcs", [this]()
		{
			ACargoRing* Ring = SpawnRing(5, 60);
			Ring->StepRing(0.f);
			TestEqual(TEXT("edge"), GetEdgeCm(Ring, 0), 50.0, 0.01);
		});

		It("shrinks every cargo to FillRatio of its arc on the inner radius once they no longer fit", [this]()
		{
			ACargoRing* Ring = SpawnRing(30, 60);
			Ring->StepRing(0.f);
			const double FittingEdgeCm = UE_TWO_PI * Ring->InnerRadiusCm / 30.0 * Ring->FillRatio;
			TestEqual(TEXT("first"), GetEdgeCm(Ring, 0), FittingEdgeCm, 0.01);
			TestEqual(TEXT("last"), GetEdgeCm(Ring, 29), FittingEdgeCm, 0.01);
		});

		It("blends the size over RespaceS when the count changes", [this]()
		{
			ACargoRing* Ring = SpawnRing(30, 60);
			Ring->StepRing(0.f);
			const double EdgeAt30Cm = GetEdgeCm(Ring, 0);
			Ring->AddCargo(30);
			Ring->StepRing(0.f);
			TestEqual(TEXT("no jump when the count changes"), GetEdgeCm(Ring, 0), EdgeAt30Cm, 0.01);

			Ring->StepRing(Ring->RespaceS * 0.5f);
			const double MidwayCm = GetEdgeCm(Ring, 0);
			TestTrue(FString::Printf(TEXT("midway %.2f cm is between"), MidwayCm), MidwayCm < EdgeAt30Cm - 1.0 && MidwayCm > EdgeAt30Cm * 0.5 + 1.0);

			FinishRespace(Ring);
			TestEqual(TEXT("half the arc, half the edge"), GetEdgeCm(Ring, 0), EdgeAt30Cm * 0.5, 0.01);
		});

		It("blends a picked-up cargo to the fitting size", [this]()
		{
			ACargoRing* Ring = SpawnRing(29, 60);
			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0)));
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				Ring->StepRing(0.02f);
			}
			TestEqual(TEXT("edge"), GetEdgeCm(Ring, 29), UE_TWO_PI * Ring->InnerRadiusCm / 30.0 * Ring->FillRatio, 0.01);
		});

		It("stops shrinking past ShrinkStopCount and grows the ring thicker instead", [this]()
		{
			ACargoRing* Ring = SpawnRing(0, 200);
			Ring->ShrinkStopCount = 30;
			Ring->ThicknessPerExtraRingCm = 40.f;
			Ring->AddCargo(90);
			FinishRespace(Ring);
			TestEqual(TEXT("the size at 30 cargo"), GetEdgeCm(Ring, 0), UE_TWO_PI * Ring->InnerRadiusCm / 30.0 * Ring->FillRatio, 0.01);

			// 90 / 30 - 1 = 2 extra rings of 40 cm: the height range (0 to 0) widens to -40 to 40.
			double LowestCm = TNumericLimits<double>::Max();
			double HighestCm = TNumericLimits<double>::Lowest();
			for (int32 Index = 0; Index < Ring->GetHeldCount(); ++Index)
			{
				const double HeightCm = GetPlaceOnRing(Ring, Index).Z;
				LowestCm = FMath::Min(LowestCm, HeightCm);
				HighestCm = FMath::Max(HighestCm, HeightCm);
			}
			TestTrue(FString::Printf(TEXT("inside -40 to 40: %.2f to %.2f"), LowestCm, HighestCm), LowestCm >= -40.01 && HighestCm <= 40.01);
			TestTrue(FString::Printf(TEXT("spread over the thickness: %.2f to %.2f"), LowestCm, HighestCm), HighestCm - LowestCm > 60.0);
		});

		It("keeps a ring at ShrinkStopCount flat", [this]()
		{
			ACargoRing* Ring = SpawnRing(0, 200);
			Ring->ShrinkStopCount = 30;
			Ring->ThicknessPerExtraRingCm = 40.f;
			Ring->AddCargo(30);
			FinishRespace(Ring);
			for (int32 Index = 0; Index < Ring->GetHeldCount(); ++Index)
			{
				TestEqual(TEXT("height"), GetPlaceOnRing(Ring, Index).Z, 0.0, 0.01);
			}
		});
	});

	Describe("placement", [this]()
	{
		It("keeps every cargo at its even angle, inside the radius range and the height range", [this]()
		{
			ACargoRing* Ring = SpawnThickRing(24, 7);
			double NearestCm = TNumericLimits<double>::Max();
			double FarthestCm = 0.0;
			double LowestCm = TNumericLimits<double>::Max();
			double HighestCm = TNumericLimits<double>::Lowest();
			for (int32 Index = 0; Index < 24; ++Index)
			{
				const FVector Place = GetPlaceOnRing(Ring, Index);
				TestAngle(*FString::Printf(TEXT("cargo %d"), Index), FMath::RadiansToDegrees(FMath::Atan2(Place.Y, Place.X)), 15.f * Index);
				NearestCm = FMath::Min(NearestCm, Place.Size2D());
				FarthestCm = FMath::Max(FarthestCm, Place.Size2D());
				LowestCm = FMath::Min(LowestCm, Place.Z);
				HighestCm = FMath::Max(HighestCm, Place.Z);
			}
			TestTrue(FString::Printf(TEXT("radii %.1f to %.1f in the range"), NearestCm, FarthestCm), NearestCm >= 149.99 && FarthestCm <= 300.01);
			TestTrue(FString::Printf(TEXT("heights %.1f to %.1f in the range"), LowestCm, HighestCm), LowestCm >= -40.01 && HighestCm <= 40.01);
			TestTrue(TEXT("the radii differ"), FarthestCm - NearestCm > 10.0);
			TestTrue(TEXT("the heights differ"), HighestCm - LowestCm > 5.0);
		});

		It("places the cargo the same for one Seed and differently for another", [this]()
		{
			const ACargoRing* First = SpawnThickRing(8, 7);
			const ACargoRing* Same = SpawnThickRing(8, 7);
			const ACargoRing* Other = SpawnThickRing(8, 8);
			bool bAnyDiffers = false;
			for (int32 Index = 0; Index < 8; ++Index)
			{
				TestTrue(*FString::Printf(TEXT("cargo %d repeats"), Index), GetPlaceOnRing(First, Index).Equals(GetPlaceOnRing(Same, Index), 0.01));
				bAnyDiffers |= !GetPlaceOnRing(First, Index).Equals(GetPlaceOnRing(Other, Index), 0.01);
			}
			TestTrue(TEXT("another seed differs"), bAnyDiffers);
		});

		It("keeps a cargo's place in the ranges when its slot moves", [this]()
		{
			ACargoRing* Ring = SpawnThickRing(4, 7);
			const FVector Before = GetPlaceOnRing(Ring, 3);
			Ring->RemoveCargoAt(0);
			FinishRespace(Ring);
			const FVector After = GetPlaceOnRing(Ring, 2);
			TestEqual(TEXT("radius kept"), After.Size2D(), Before.Size2D(), 0.01);
			TestEqual(TEXT("height kept"), After.Z, Before.Z, 0.01);
		});
	});

	Describe("definition arcs", [this]()
	{
		It("joins a picked-up cargo after the last cargo of its definition, and a new definition at the end", [this]()
		{
			const UCargoDefinition* Red = NewObject<UCargoDefinition>();
			const UCargoDefinition* Green = NewObject<UCargoDefinition>();
			const UCargoDefinition* Blue = NewObject<UCargoDefinition>();
			ACargoRing* Ring = SpawnRing(0, 10);
			const TArray<const UCargoDefinition*> PickupOrder = { Red, Green, Red, Green, Blue, Green, Red };
			TArray<double> RedStartsX;
			for (int32 Pickup = 0; Pickup < PickupOrder.Num(); ++Pickup)
			{
				const FVector Start(3000.0 + 100.0 * Pickup, 0.0, 0.0);
				if (PickupOrder[Pickup] == Red)
				{
					RedStartsX.Add(Start.X);
				}
				TestTrue(TEXT("picked up"), Ring->PickUp(MakeFreePickup(Start, PickupOrder[Pickup])));
			}
			const TArray<const UCargoDefinition*> Expected = { Red, Red, Red, Green, Green, Green, Blue };
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestTrue(*FString::Printf(TEXT("slot %d's definition"), Index), Ring->GetSlotDefinition(Index) == Expected[Index]);
			}
			for (int32 Index = 0; Index < RedStartsX.Num(); ++Index)
			{
				TestEqual(*FString::Printf(TEXT("red %d joined from its own pickup"), Index), Ring->GetSlotTransform(Index).GetLocation().X, RedStartsX[Index], 0.01);
			}
		});

		It("puts the joined cargo at its angle at once and slides the later arcs one slot on", [this]()
		{
			const UCargoDefinition* Red = NewObject<UCargoDefinition>();
			const UCargoDefinition* Green = NewObject<UCargoDefinition>();
			ACargoRing* Ring = SpawnRing(0, 10);
			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Red));
			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Green));
			FinishRespace(Ring);
			TestAngle(TEXT("green before"), AngleOf(Ring, 1), 180.f);

			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Red));
			TestTrue(TEXT("green is now slot 2"), Ring->GetSlotDefinition(2) == Green);
			TestAngle(TEXT("the new red at its angle"), AngleOf(Ring, 1), 120.f);
			TestAngle(TEXT("green starts where it was"), AngleOf(Ring, 2), 180.f);
			FinishRespace(Ring);
			TestAngle(TEXT("green one slot on"), AngleOf(Ring, 2), 240.f);
		});
	});

	Describe("absorb", [this]()
	{
		It("locks the ring: no pickup and no launch, and a second AbsorbAll does not start over", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red });
			Ring->AbsorbDurationS = 1.f;
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 5);
			TestFalse(TEXT("unlocked before"), Ring->IsLocked());
			Ring->AbsorbAll();
			TestTrue(TEXT("locked"), Ring->IsLocked());

			TestFalse(TEXT("pickup refused"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
			TestFalse(TEXT("launch refused"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("nothing reserved"), Receiver->InFlight, 0);

			Ring->StepRing(0.6f);
			TestEqual(TEXT("held until the absorb ends"), Ring->GetHeldCount(), 3);
			TestEqual(TEXT("no cargo flies"), CountCargoActors(), 0);

			Ring->AbsorbAll();
			Ring->StepRing(0.5f);
			TestEqual(TEXT("empty after AbsorbDurationS in all"), Ring->GetHeldCount(), 0);
		});

		It("spins faster and draws each cargo's radius, height and size towards zero, eased in", [this]()
		{
			ACargoRing* Ring = SpawnThickRing(4, 7);
			Ring->OrbitSpeedDegS = 60.f;
			Ring->AbsorbDurationS = 1.f;
			Ring->AbsorbSpinMultiplier = 6.f;
			Ring->StepRing(0.f);
			const FVector PlaceBefore = GetPlaceOnRing(Ring, 1);
			const double EdgeBeforeCm = GetEdgeCm(Ring, 1);

			Ring->AbsorbAll();
			Ring->StepRing(0.5f);
			const double YawDeg = Ring->GetOrbitRoot()->GetRelativeRotation().Yaw;
			TestTrue(FString::Printf(TEXT("turned %.1f degrees, more than the 30 of the plain spin"), YawDeg), YawDeg > 31.0);
			TestTrue(TEXT("a quarter of the way in at half the time"), GetPlaceOnRing(Ring, 1).Equals(PlaceBefore * 0.75, 0.01));
			TestEqual(TEXT("a quarter smaller"), GetEdgeCm(Ring, 1), EdgeBeforeCm * 0.75, 0.01);
		});

		It("destroys the cargo at the end and stays locked and empty", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			Ring->AbsorbAll();
			Ring->StepRing(Ring->AbsorbDurationS * 0.5f);
			TestEqual(TEXT("still held midway"), Ring->GetHeldCount(), 3);
			TestEqual(TEXT("still drawn midway"), GetInstanceTotal(Ring), 3);
			Ring->StepRing(Ring->AbsorbDurationS * 0.5f + 0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
			TestEqual(TEXT("nothing drawn"), GetInstanceTotal(Ring), 0);
			TestTrue(TEXT("still locked"), Ring->IsLocked());
			TestFalse(TEXT("pickup still refused"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
		});

		It("empties on the next step when AbsorbDurationS is 0", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			Ring->AbsorbDurationS = 0.f;
			Ring->AbsorbAll();
			Ring->StepRing(0.f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
		});

		It("takes a cargo still joining with the rest", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0)));
			Ring->AbsorbAll();
			Ring->StepRing(Ring->AbsorbDurationS + 0.01f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
			TestEqual(TEXT("nothing drawn"), GetInstanceTotal(Ring), 0);
		});

		It("removes all cargo at once, stops the absorb and unlocks", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			Ring->AbsorbAll();
			Ring->StepRing(0.1f);
			Ring->RemoveAllCargo();
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
			TestEqual(TEXT("nothing drawn"), GetInstanceTotal(Ring), 0);
			TestFalse(TEXT("unlocked"), Ring->IsLocked());

			TestTrue(TEXT("pickup works again"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				Ring->StepRing(0.02f);
			}
			TestEqual(TEXT("the picked-up cargo stays, at full size"), Ring->GetHeldCount(), 1);
			TestEqual(TEXT("edge"), GetEdgeCm(Ring, 0), 50.0, 0.01);
			TestTrue(TEXT("on the radius"), FMath::IsNearlyEqual(GetPlaceOnRing(Ring, 0).Size(), double(Ring->InnerRadiusCm), 0.01));
		});

		It("destroys its flying cargo on RemoveAllCargo and frees the receiver", [this]()
		{
			// Without initialised actors and a begun play, a destroyed actor never reaches EndPlay.
			World->InitializeActorsForPlay(FURL());
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 1);
			TestTrue(TEXT("launched"), Ring->TryLaunchAt(*Receiver));
			if (ACargoActor* Launched = GetLaunchedCargo(Ring))
			{
				Launched->DispatchBeginPlay();
			}
			Ring->RemoveAllCargo();
			TestEqual(TEXT("no cargo flies"), CountCargoActors(), 0);
			TestEqual(TEXT("in flight"), Receiver->InFlight, 0);
			TestEqual(TEXT("satisfaction"), Receiver->Satisfaction, 0);
		});

		It("destroys its flying cargo on AbsorbAll and frees the receiver", [this]()
		{
			World->InitializeActorsForPlay(FURL());
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 1);
			TestTrue(TEXT("launched"), Ring->TryLaunchAt(*Receiver));
			if (ACargoActor* Launched = GetLaunchedCargo(Ring))
			{
				Launched->DispatchBeginPlay();
			}
			Ring->AbsorbAll();
			TestEqual(TEXT("no cargo flies"), CountCargoActors(), 0);
			TestEqual(TEXT("in flight"), Receiver->InFlight, 0);
			TestEqual(TEXT("satisfaction"), Receiver->Satisfaction, 0);
		});
	});

	Describe("round", [this]()
	{
		It("refuses pickup and launch while the round opening plays, and takes them once it ends", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 5);
			UGameRoundClockComponent* RoundClock = AddRoundClock();
			RoundClock->BeginRoundForTest(true, 1.f);

			TestFalse(TEXT("pickup refused"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
			TestFalse(TEXT("launch refused"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("nothing reserved"), Receiver->InFlight, 0);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 1);

			RoundClock->AdvanceForTest(1.f);
			TestTrue(TEXT("launch after the opening"), Ring->TryLaunchAt(*Receiver));
			TestTrue(TEXT("pickup after the opening"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
		});

		It("refuses pickup and launch after the round ends", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 5);
			UGameRoundClockComponent* RoundClock = AddRoundClock();
			RoundClock->BeginRoundForTest(true, 0.f);
			RoundClock->AdvanceForTest(RoundClock->GetRoundDurationS());

			TestFalse(TEXT("pickup refused"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
			TestFalse(TEXT("launch refused"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("nothing reserved"), Receiver->InFlight, 0);
		});
	});

	Describe("launch", [this]()
	{
		It("launches one cargo of the receiver's colour, reserves its place and leaves the other colours", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Green });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 5);
			TestTrue(TEXT("holds red"), Ring->HasCargoOf(EPlanetColour::Red));
			TestFalse(TEXT("holds no blue"), Ring->HasCargoOf(EPlanetColour::Blue));
			TestFalse(TEXT("None never matches"), Ring->HasCargoOf(EPlanetColour::None));

			TestTrue(TEXT("launched"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);
			TestEqual(TEXT("in flight"), Receiver->InFlight, 1);
			const ACargoActor* Launched = GetLaunchedCargo(Ring);
			if (!Launched)
			{
				return;
			}
			TestTrue(TEXT("flying"), Launched->GetState() == ECargoState::Flying);
			TestTrue(TEXT("a red cargo"), Launched->GetDefinition() && Launched->GetDefinition()->PlanetColour == EPlanetColour::Red);
			TestNull(TEXT("off the ring"), Launched->GetRootComponent()->GetAttachParent());
			TestTrue(TEXT("a red and the green are left"), Ring->GetSlotDefinition(0)->PlanetColour == EPlanetColour::Red
				&& Ring->GetSlotDefinition(1)->PlanetColour == EPlanetColour::Green);
		});

		It("refuses a receiver whose colour the ring does not hold", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Green });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Blue, 5);
			TestTrue(TEXT("holds red"), Ring->HasCargoOf(EPlanetColour::Red));
			TestFalse(TEXT("refused"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);
			TestEqual(TEXT("in flight"), Receiver->InFlight, 0);
			TestEqual(TEXT("no cargo flies"), CountCargoActors(), 0);
		});

		It("refuses during the cooldown and launches after it", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red });
			Ring->Tuning->LaunchCooldownS = 0.25f;
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 5);
			TestTrue(TEXT("first launch"), Ring->TryLaunchAt(*Receiver));
			TestFalse(TEXT("not ready"), Ring->IsLaunchReady());
			TestFalse(TEXT("second launch refused"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);

			Ring->StepRing(0.1f);
			TestFalse(TEXT("still refused midway"), Ring->TryLaunchAt(*Receiver));
			Ring->StepRing(0.2f);
			TestTrue(TEXT("ready"), Ring->IsLaunchReady());
			TestTrue(TEXT("launches after the cooldown"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 1);
			TestEqual(TEXT("in flight"), Receiver->InFlight, 2);
		});

		It("refuses a full receiver without removing a slot", [this]()
		{
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red });
			Ring->Tuning->LaunchCooldownS = 0.f;
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 1);
			TestTrue(TEXT("first launch fills it"), Ring->TryLaunchAt(*Receiver));
			TestFalse(TEXT("second refused"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 1);
			TestEqual(TEXT("in flight"), Receiver->InFlight, 1);
			TestEqual(TEXT("one cargo flies"), CountCargoActors(), 1);
		});

		It("picks the same-colour cargo nearest the receiver's direction, from where it is drawn", [this]()
		{
			// The reds sit at 0 and 90 degrees, the greens at 180 and 270: for a red receiver at 180 the red at 90 is nearest.
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Green, EPlanetColour::Green });
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 180.f), EPlanetColour::Red, 5);
			const FVector NearestRedLocation = Ring->GetSlotTransform(1).GetLocation();
			TestTrue(TEXT("launched"), Ring->TryLaunchAt(*Receiver));
			const ACargoActor* Launched = GetLaunchedCargo(Ring);
			if (!Launched)
			{
				return;
			}
			TestTrue(TEXT("from the red at 90 degrees"), Launched->GetMesh()->GetComponentLocation().Equals(NearestRedLocation, 0.01));
			TestTrue(TEXT("flying"), Launched->GetState() == ECargoState::Flying);
		});

		It("measures the receiver's direction in the tilted orbit plane", [this]()
		{
			// Unturned by the actor alone, the 60 degree tilt would read the receiver at 40 degrees as 59, nearer slot 1.
			ACargoRing* Ring = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red });
			Ring->OrbitPlaneRotation = FRotator(60.0, 0.0, 0.0);
			Ring->StepRing(0.f);
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 40.f), EPlanetColour::Red, 5);
			TestTrue(TEXT("launched"), Ring->TryLaunchAt(*Receiver));
			const ACargoActor* Launched = GetLaunchedCargo(Ring);
			if (!Launched)
			{
				return;
			}
			TestTrue(TEXT("the cargo at 0 degrees left"),
				GetDirectionFromCentre(Ring, Launched).Equals(GetRingDirection(Ring, 0.f), 1.e-3));
		});

		It("breaks a tie towards the cargo the spin carries to the receiver's direction", [this]()
		{
			// A receiver at 45 degrees is as near the cargo at 0 as the one at 90.
			ACargoRing* Clockwise = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red });
			Clockwise->OrbitSpeedDegS = 90.f;
			UCargoReceiverComponent* ClockwiseReceiver = SpawnReceiver(GetAimAtRingDeg(Clockwise, 45.f), EPlanetColour::Red, 5);
			TestTrue(TEXT("clockwise launched"), Clockwise->TryLaunchAt(*ClockwiseReceiver));
			const ACargoActor* Left = GetLaunchedCargo(Clockwise);
			if (!Left)
			{
				return;
			}
			TestTrue(TEXT("clockwise launches slot 0"),
				GetDirectionFromCentre(Clockwise, Left).Equals(GetRingDirection(Clockwise, 0.f), 1.e-3));

			ACargoRing* Anticlockwise = SpawnRingOf({ EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Red });
			Anticlockwise->OrbitSpeedDegS = -90.f;
			UCargoReceiverComponent* AnticlockwiseReceiver = SpawnReceiver(GetAimAtRingDeg(Anticlockwise, 45.f), EPlanetColour::Red, 5);
			TestTrue(TEXT("anticlockwise launched"), Anticlockwise->TryLaunchAt(*AnticlockwiseReceiver));
			const ACargoActor* Right = GetLaunchedCargo(Anticlockwise);
			if (!Right)
			{
				return;
			}
			TestTrue(TEXT("anticlockwise launches slot 1"),
				GetDirectionFromCentre(Anticlockwise, Right).Equals(GetRingDirection(Anticlockwise, 90.f), 1.e-3));
		});
	});

	Describe("pickup", [this]()
	{
		It("blends a free cargo into the last slot, the held size and the held spin while the ring spins", [this]()
		{
			ACargoRing* Ring = SpawnRing(2);
			Ring->OrbitSpeedDegS = 90.f;
			const FVector HeldScale = Ring->GetSlotTransform(0).GetScale3D();
			const FVector Start(3000.0, 0.0, 0.0);
			const FCargoPickup Free = MakeFreePickup(Start);
			TestFalse(TEXT("starts larger than held"), Free.MeshTransform.GetScale3D().Equals(HeldScale));

			TestTrue(TEXT("picked up"), Ring->PickUp(Free));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 3);
			TestTrue(TEXT("no jump on pickup"), Ring->GetSlotTransform(2).GetLocation().Equals(Start, 0.01));

			constexpr int32 Frames = 60;
			const float StepS = (FMath::Max(Ring->PickupBlendS, Ring->RespaceS) + 0.1f) / Frames;
			Ring->StepRing(StepS);
			const double FirstStepCm = FVector::Dist(Ring->GetSlotTransform(2).GetLocation(), Start);
			TestTrue(FString::Printf(TEXT("first step %.2f cm is a small part of the way"), FirstStepCm), FirstStepCm < 100.0);
			for (int32 Frame = 1; Frame < Frames; ++Frame)
			{
				Ring->StepRing(StepS);
			}

			const FTransform InOrbit = GetSlotInOrbitSpace(Ring, 2);
			const double AngleRad = FMath::DegreesToRadians(240.0);
			const FVector Slot(Ring->InnerRadiusCm * FMath::Cos(AngleRad), Ring->InnerRadiusCm * FMath::Sin(AngleRad), 0.0);
			TestTrue(FString::Printf(TEXT("at slot 2: %s"), *InOrbit.GetLocation().ToString()), InOrbit.GetLocation().Equals(Slot, 0.01));
			TestTrue(TEXT("held size"), Ring->GetSlotTransform(2).GetScale3D().Equals(HeldScale, 1.e-4));
			const FRotator MeshRotation = InOrbit.Rotator();
			TestTrue(FString::Printf(TEXT("held spin only: %s"), *MeshRotation.ToString()),
				FMath::IsNearlyZero(MeshRotation.Pitch, 0.01) && FMath::IsNearlyZero(MeshRotation.Roll, 0.01));
			TestFalse(TEXT("the ring kept spinning"), Ring->GetOrbitRoot()->GetRelativeRotation().IsNearlyZero());
		});

		It("refuses a pickup when the ring is full", [this]()
		{
			ACargoRing* Ring = SpawnRing(5, 5);
			TestTrue(TEXT("full"), Ring->IsFull());
			TestFalse(TEXT("refused"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0))));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 5);
		});
	});

	Describe("colour share", [this]()
	{
		auto SpawnSharedRing = [this](const int32 Capacity)
		{
			ACargoRing* Ring = SpawnRing(0, Capacity);
			Ring->Tuning->MaxColourShare = 0.4f;
			return Ring;
		};
		auto PickUpColour = [this](ACargoRing* Ring, const EPlanetColour Colour)
		{
			return Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), NewKind(FLinearColor::White, Colour)));
		};

		It("requests one space pickup cue per accepted colour and none on refusal", [this, PickUpColour]()
		{
			TArray<FName> Requests;
			const FDelegateHandle Handle = SKKBSfx::OnRequested().AddLambda([&Requests](FName Id) { Requests.Add(Id); });
			ACargoRing* Ring = SpawnRing(0, 3);
			TestTrue(TEXT("red"), PickUpColour(Ring, EPlanetColour::Red));
			TestTrue(TEXT("green"), PickUpColour(Ring, EPlanetColour::Green));
			TestTrue(TEXT("blue"), PickUpColour(Ring, EPlanetColour::Blue));
			TestEqual(TEXT("three common cues"), static_cast<int32>(Algo::Count(Requests, FName(TEXT("Cargo.SpacePickup")))), 3);
			TestFalse(TEXT("full"), PickUpColour(Ring, EPlanetColour::Red));
			SKKBSfx::OnRequested().Remove(Handle);
			TestEqual(TEXT("no extra cues"), Requests.Num(), 3);
		});

		It("caps one colour at 2/5 of the capacity and still takes the other colours", [this, SpawnSharedRing, PickUpColour]()
		{
			ACargoRing* Ring = SpawnSharedRing(5);
			TestEqual(TEXT("colour capacity"), Ring->GetColourCapacity(), 2);
			TestTrue(TEXT("first red"), PickUpColour(Ring, EPlanetColour::Red));
			TestTrue(TEXT("second red"), PickUpColour(Ring, EPlanetColour::Red));
			TestFalse(TEXT("third red refused"), PickUpColour(Ring, EPlanetColour::Red));
			TestFalse(TEXT("red is full"), Ring->CanTake(EPlanetColour::Red));
			TestFalse(TEXT("the ring is not full"), Ring->IsFull());
			TestTrue(TEXT("green taken"), PickUpColour(Ring, EPlanetColour::Green));
			TestEqual(TEXT("held red"), Ring->GetHeldCountOf(EPlanetColour::Red), 2);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 3);
		});

		It("still stops a mixed ring at the capacity", [this, SpawnSharedRing, PickUpColour]()
		{
			ACargoRing* Ring = SpawnSharedRing(5);
			for (const EPlanetColour Colour : { EPlanetColour::Red, EPlanetColour::Red, EPlanetColour::Green, EPlanetColour::Green, EPlanetColour::Blue })
			{
				PickUpColour(Ring, Colour);
			}
			TestTrue(TEXT("full"), Ring->IsFull());
			TestFalse(TEXT("blue refused"), PickUpColour(Ring, EPlanetColour::Blue));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 5);
		});

		It("rounds the colour capacity down, never below 1, and follows the upgraded capacity", [this, SpawnSharedRing]()
		{
			TestEqual(TEXT("capacity 2"), SpawnSharedRing(2)->GetColourCapacity(), 1);
			ACargoRing* Ring = SpawnSharedRing(5);
			Ring->SetUpgradedCapacity(90);
			TestEqual(TEXT("upgraded to 90"), Ring->GetColourCapacity(), 36);
		});

		It("adds the default look only up to its colour's capacity", [this, SpawnSharedRing]()
		{
			ACargoRing* Ring = SpawnSharedRing(5);
			TestEqual(TEXT("added"), Ring->AddCargo(5), 2);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);
		});
	});

	Describe("instances", [this]()
	{
		It("holds no cargo actor, also after a pickup has settled", [this]()
		{
			ACargoRing* Ring = SpawnRing(3);
			TestEqual(TEXT("actors with cargo added"), CountCargoActors(), 0);
			Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0)));
			Ring->StepRing(Ring->PickupBlendS + 0.1f);
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 4);
			TestEqual(TEXT("actors after the pickup"), CountCargoActors(), 0);
		});

		It("takes a pickup from the free cargo's mesh and settles it on the ring", [this]()
		{
			const UCargoDefinition* Red = NewKind(FLinearColor::Red);
			ACargoRing* Ring = SpawnRing(0, 10);
			const FCargoPickup Free = MakeFreePickup(FVector(3000.0, 0.0, 0.0), Red);
			const FTransform FreeMesh = Free.MeshTransform;
			TestTrue(TEXT("picked up"), Ring->PickUp(Free));
			TestTrue(TEXT("slot definition"), Ring->GetSlotDefinition(0) == Red);
			TestTrue(TEXT("starts at the free mesh's location"), Ring->GetSlotTransform(0).GetLocation().Equals(FreeMesh.GetLocation(), 0.01));
			TestTrue(TEXT("starts at the free mesh's scale"), Ring->GetSlotTransform(0).GetScale3D().Equals(FreeMesh.GetScale3D(), 1.e-3));

			Ring->StepRing(Ring->PickupBlendS + 0.1f);
			TestTrue(FString::Printf(TEXT("settled on the radius: %s"), *GetPlaceOnRing(Ring, 0).ToString()),
				GetPlaceOnRing(Ring, 0).Equals(FVector(Ring->InnerRadiusCm, 0.0, 0.0), 0.01));
			TestTrue(TEXT("settled at the held scale"), Ring->GetSlotTransform(0).GetScale3D().Equals(Red->GetMeshScale(1.f), 1.e-3));
		});

		It("draws each kind with one instanced mesh, in its definition's mesh and colour", [this]()
		{
			UCargoDefinition* RedKind = NewKind(FLinearColor::Red);
			RedKind->Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			const UCargoDefinition* Red = RedKind;
			const UCargoDefinition* Green = NewKind(FLinearColor(0.f, 0.5f, 1.f));
			ACargoRing* Ring = SpawnRing(2, 10);
			for (const UCargoDefinition* Definition : { Red, Green, Red })
			{
				TestTrue(TEXT("picked up"), Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Definition)));
			}
			Ring->StepRing(Ring->PickupBlendS + 0.1f);

			TestEqual(TEXT("one mesh per kind held"), GetKindMeshes(Ring).Num(), 3);
			const TArray<TPair<const UCargoDefinition*, int32>> Kinds = { { nullptr, 2 }, { Red, 2 }, { Green, 1 } };
			for (const TPair<const UCargoDefinition*, int32>& Kind : Kinds)
			{
				const UInstancedStaticMeshComponent* Mesh = FindKindMesh(Ring, Kind.Key);
				TestNotNull(TEXT("kind mesh"), Mesh);
				if (Mesh)
				{
					const UCargoDefinition* Numbers = Kind.Key ? Kind.Key : GetDefault<UCargoDefinition>();
					TestEqual(TEXT("instances"), Mesh->GetInstanceCount(), Kind.Value);
					TestTrue(TEXT("the definition's mesh"), Mesh->GetStaticMesh() == Numbers->Mesh);
				}
			}
		});

		It("launches one cargo as an actor from where the slot was drawn, at the size it was drawn", [this]()
		{
			const UCargoDefinition* Red = NewKind(FLinearColor::Red, EPlanetColour::Red);
			ASKKBShipPawn* Owner = World->SpawnActor<ASKKBShipPawn>();
			ACargoRing* Ring = SpawnRing(0, 10);
			UCargoReceiverComponent* Receiver = SpawnReceiver(GetAimAtRingDeg(Ring, 0.f), EPlanetColour::Red, 5);
			Ring->SetOwner(Owner);
			for (int32 Count = 0; Count < 3; ++Count)
			{
				Ring->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Red));
			}
			Ring->StepRing(Ring->PickupBlendS + 0.1f);
			const FTransform Before = Ring->GetSlotTransform(0);
			const UInstancedStaticMeshComponent* RedMesh = FindKindMesh(Ring, Red);
			TestNotNull(TEXT("red mesh"), RedMesh);
			TestEqual(TEXT("no actors before the launch"), CountCargoActors(), 0);

			TestTrue(TEXT("launched"), Ring->TryLaunchAt(*Receiver));
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 2);
			TestEqual(TEXT("one actor, the launched cargo"), CountCargoActors(), 1);
			TestEqual(TEXT("red instances"), RedMesh ? RedMesh->GetInstanceCount() : -1, 2);
			for (TActorIterator<ACargoActor> It(World); It; ++It)
			{
				TestTrue(TEXT("flying"), It->GetState() == ECargoState::Flying);
				TestTrue(TEXT("launched by the owner"), It->GetInstigator() == Owner);
				TestTrue(TEXT("from the slot"), It->GetMesh()->GetComponentLocation().Equals(Before.GetLocation(), 0.01));
				TestTrue(TEXT("at the drawn size"), It->GetMesh()->GetComponentScale().Equals(Before.GetScale3D(), 1.e-3));
				TestTrue(TEXT("same definition"), It->GetDefinition() == Red);
			}
		});

		It("empties every instanced mesh on RemoveAllCargo and when the absorb ends", [this]()
		{
			const UCargoDefinition* Red = NewKind(FLinearColor::Red);
			ACargoRing* Removed = SpawnRing(3, 10);
			Removed->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Red));
			Removed->StepRing(0.f);
			TestTrue(TEXT("instances before"), GetInstanceTotal(Removed) > 0);
			Removed->RemoveAllCargo();
			TestEqual(TEXT("instances after RemoveAllCargo"), GetInstanceTotal(Removed), 0);

			ACargoRing* Absorbed = SpawnRing(3, 10);
			Absorbed->PickUp(MakeFreePickup(FVector(3000.0, 0.0, 0.0), Red));
			Absorbed->StepRing(0.f);
			TestTrue(TEXT("instances before the absorb"), GetInstanceTotal(Absorbed) > 0);
			Absorbed->AbsorbAll();
			Absorbed->StepRing(Absorbed->AbsorbDurationS + 0.01f);
			TestEqual(TEXT("held"), Absorbed->GetHeldCount(), 0);
			TestEqual(TEXT("instances after the absorb"), GetInstanceTotal(Absorbed), 0);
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

			Ring->AddCargo(1);
			const TArray<UInstancedStaticMeshComponent*> Meshes = GetKindMeshes(Ring);
			TestEqual(TEXT("cargo drawn"), GetInstanceTotal(Ring), 1);
			const TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh = Meshes.IsEmpty() ? nullptr : Meshes[0];
			Ship->Destroy();
			TestTrue(TEXT("ring gone"), !IsValid(Ring));
			TestTrue(TEXT("cargo gone"), !Mesh.IsValid());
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

		It("empties and unlocks its ring when the ship resets", [this]()
		{
			World->InitializeActorsForPlay(FURL());
			ASKKBShipPawn* ResetShip = World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), FTransform::Identity);
			ResetShip->CargoRingClass = ACargoRing::StaticClass();
			ResetShip->FinishSpawning(FTransform::Identity);
			ResetShip->DispatchBeginPlay();
			ACargoRing* Ring = ResetShip->GetCargoRing();
			Ring->AddCargo(3);
			Ring->AbsorbAll();

			ResetShip->ResetToSpawn();
			TestEqual(TEXT("held"), Ring->GetHeldCount(), 0);
			TestFalse(TEXT("unlocked"), Ring->IsLocked());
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

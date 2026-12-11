#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Ship/SKKBShipAttachPoints.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/Tests/SKKBShipTestTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBShipPartsSpec, "SKKB.Ship.Parts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the pawn spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** The temp tunings this test made; AfterEach discards them. */
	FSKKBShipTempTunings TempTunings;

	/** The engine cube, 100 cm across and centred on its origin; every mesh here is a copy of it. */
	UStaticMesh* Cube = nullptr;

	/** The copies this test made: the transient package owns them and the ship's properties keep them alive. */
	TArray<UStaticMesh*> Copies;

	/** A USKKBShipTuning asset in /Temp with the frame these tests compute in, never the designers' asset. */
	USKKBShipTuning* MakeTuning()
	{
		USKKBShipTuning* Tuning = TempTunings.Make(TEXT("PartsTuning"));
		if (Tuning)
		{
			Tuning->ModelYawDeg = -90.f;
			Tuning->ModelRadiusM = 2.f;
		}
		return Tuning;
	}

	/** A copy of the engine cube in the transient package; the engine asset itself never gets a socket. */
	UStaticMesh* CopyCube(const TCHAR* Name)
	{
		UStaticMesh* Copy = Cube ? DuplicateObject<UStaticMesh>(Cube, GetTransientPackage(), FName(Name)) : nullptr;
		if (Copy)
		{
			Copies.Add(Copy);
		}
		return Copy;
	}

	/** Adds a socket at Location (cm, Mesh's own frame), turned by Rotation, to a mesh copy. */
	static void AddSocket(UStaticMesh* Mesh, const FName Name, const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator)
	{
		if (!Mesh)
		{
			return;
		}
		UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(Mesh);
		Socket->SocketName = Name;
		Socket->RelativeLocation = Location;
		Socket->RelativeRotation = Rotation;
		Mesh->AddSocket(Socket);
	}

	/** A hull copy with the three sockets the parts hang on. */
	UStaticMesh* MakeHull(const TCHAR* Name)
	{
		UStaticMesh* Hull = CopyCube(Name);
		AddSocket(Hull, ASKKBShipPawn::WingLeft, FVector(50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::WingRight, FVector(-50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::DishBase, FVector(0.0, 0.0, 50.0));
		return Hull;
	}

	/** A dish base copy with the dish's socket. */
	UStaticMesh* MakeDishBase(const TCHAR* Name)
	{
		UStaticMesh* DishBase = CopyCube(Name);
		AddSocket(DishBase, ASKKBShipPawn::Dish, FVector(0.0, 0.0, 50.0));
		return DishBase;
	}

	/** Spawns the ship deferred, so the meshes and tuning are the authored properties construction reads. */
	ASKKBShipPawn* SpawnWithParts(UStaticMesh* Hull, UStaticMesh* WingLeft, UStaticMesh* WingRight,
		UStaticMesh* DishBase, UStaticMesh* Dish, USKKBShipTuning* Tuning, const FTransform& Where = FTransform::Identity)
	{
		ASKKBShipPawn* Ship = World
			? World->SpawnActorDeferred<ASKKBShipPawn>(ASKKBShipPawn::StaticClass(), Where)
			: nullptr;
		if (!Ship)
		{
			return nullptr;
		}
		Ship->ShipModelMesh = Hull;
		Ship->ShipWingLeftMesh = WingLeft;
		Ship->ShipWingRightMesh = WingRight;
		Ship->ShipDishBaseMesh = DishBase;
		Ship->ShipDishMesh = Dish;
		SetShipTuning(Ship, Tuning);
		Ship->FinishSpawning(Where);
		return Ship;
	}

	/** The component's transform relative to the visual root, the ship's own unscaled frame at rest. */
	static FTransform RelativeToVisual(const USceneComponent* Component, const USceneComponent* VisualRoot)
	{
		return Component && VisualRoot
			? Component->GetComponentTransform().GetRelativeTransform(VisualRoot->GetComponentTransform())
			: FTransform::Identity;
	}

	/** True while the transform's rotation is within ToleranceDegrees of identity on every axis. */
	static bool IsIdentityRotation(const FTransform& Transform, const double ToleranceDegrees)
	{
		const FRotator Rotation = Transform.GetRotation().Rotator();
		return FMath::Abs(Rotation.Pitch) <= ToleranceDegrees
			&& FMath::Abs(Rotation.Yaw) <= ToleranceDegrees
			&& FMath::Abs(Rotation.Roll) <= ToleranceDegrees;
	}

	/** The cube mesh's bounds moved to Location in the hull mesh's frame: one input of the model's bounds. */
	static FBoxSphereBounds BoundsAt(const UStaticMesh* Mesh, const FVector& Location)
	{
		return Mesh
			? Mesh->GetBounds().TransformBy(FTransform(FRotator::ZeroRotator, Location))
			: FBoxSphereBounds(ForceInit);
	}

END_DEFINE_SPEC(FSKKBShipPartsSpec)

void FSKKBShipPartsSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		TestNotNull(TEXT("test world"), World);
		TestNotNull(TEXT("the engine cube"), Cube);
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		Copies.Reset();
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("keeps a hull-only ship as before", [this]()
	{
		UStaticMesh* Hull = CopyCube(TEXT("HullOnlyHull"));
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the hull"), Hull) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		Tuning->ModelRadiusM = 1.5f;
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, nullptr, nullptr, nullptr, nullptr, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// The f74ecb2 formula, written out from the hull mesh's own bounds.
		const FBoxSphereBounds HullBounds = Hull->GetBounds();
		const double ModelScale = static_cast<double>(Tuning->ModelRadiusM) * 100.0 / HullBounds.SphereRadius;
		const FRotator ModelRotation(0.0, Tuning->ModelYawDeg, 0.0);
		const FTransform ExpectedModel(ModelRotation,
			-ModelRotation.RotateVector(HullBounds.Origin * ModelScale), FVector(ModelScale));
		const FTransform Model = Ship->ComputeModelTransform();
		TestTrue(*FString::Printf(TEXT("model transform %s, expected %s"), *Model.ToString(), *ExpectedModel.ToString()),
			Model.Equals(ExpectedModel, 1e-4));

		// Hull only: exactly the hull mesh's bounds, and the same box as before.
		const FBoxSphereBounds Local = Ship->ComputeModelLocalBounds();
		TestTrue(*FString::Printf(TEXT("local bounds %s"), *Local.ToString()),
			Local.Origin.Equals(HullBounds.Origin, 1e-6) && Local.BoxExtent.Equals(HullBounds.BoxExtent, 1e-6)
			&& Local.SphereRadius == HullBounds.SphereRadius);
		const FBox ExpectedBox = HullBounds.GetBox().TransformBy(ExpectedModel);
		const FBox Box = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("model box %s, expected %s"), *Box.ToString(), *ExpectedBox.ToString()),
			Box.IsValid && Box.Min.Equals(ExpectedBox.Min, 1e-3) && Box.Max.Equals(ExpectedBox.Max, 1e-3));

		// No part has a mesh, so no part is shown.
		for (const ESKKBShipPart Part : { ESKKBShipPart::WingLeft, ESKKBShipPart::WingRight,
			ESKKBShipPart::DishBase, ESKKBShipPart::Dish })
		{
			const UStaticMeshComponent* Component = Ship->GetPartComponent(Part);
			if (TestNotNull(TEXT("a part component"), Component))
			{
				TestFalse(*FString::Printf(TEXT("part %d hidden without a mesh"), static_cast<int32>(Part)),
					Component->IsVisible());
			}
		}

		// Every point hangs where f74ecb2 put it: Body rows on the body, everything else on the visual root, and each
		// sits at its computed place (anchor + row offset + nudge, not the bare anchor). The comparison is in the
		// visual root's frame: at rest the body and the visual root coincide in rotation and translation, and a
		// body-parented point divides the body's collision scale out of its relative location while the body's own
		// scale multiplies it back, so both frames put the point at the same world place.
		const FTransform VisualToWorld = Ship->GetVisualRoot()->GetComponentTransform();
		for (int32 Index = 0; Index < static_cast<int32>(ESKKBAttachPoint::Count); ++Index)
		{
			const ESKKBAttachPoint Point = static_cast<ESKKBAttachPoint>(Index);
			const USceneComponent* Component = Ship->GetAttachPoint(Point);
			const USceneComponent* ExpectedParent = SKKBAttachPoints::GetParent(Point) == ESKKBAttachParent::Body
				? Ship->GetBody()
				: Ship->GetVisualRoot();
			if (TestNotNull(*FString::Printf(TEXT("%s exists"), *SKKBAttachPoints::GetPointName(Point).ToString()), Component))
			{
				const FString Name = SKKBAttachPoints::GetPointName(Point).ToString();
				TestTrue(*FString::Printf(TEXT("%s on its old parent"), *Name),
					Component->GetAttachParent() == ExpectedParent);
				const FVector Expected = VisualToWorld.TransformPosition(Ship->ComputeAttachPointLocation(Point));
				TestTrue(*FString::Printf(TEXT("%s sits at %s, expected %s"), *Name,
					*Component->GetComponentLocation().ToString(), *Expected.ToString()),
					Component->GetComponentLocation().Equals(Expected, 1.0));
			}
		}
	});

	It("sizes a model whose hull mesh is empty but a part has one", [this]()
	{
		// An empty hull with a wing on it: nothing on the hull is measurable, but the wing is, so the model must still
		// be scaled to ModelRadiusM, centred and boxed, and the anchors must sit on the box's sides. Before, the model
		// transform was identity while the wing drew at import size and the anchors collapsed to the origin.
		UStaticMesh* WingRight = CopyCube(TEXT("BareHullWingRight"));
		USKKBShipTuning* Tuning = MakeTuning();
		if (!TestNotNull(TEXT("the right wing"), WingRight) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}
		ASKKBShipPawn* Ship = SpawnWithParts(nullptr, nullptr, WingRight, nullptr, nullptr, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// No hull mesh means no socket: the wing sits at the hull's origin, and its own bounds are the whole model's.
		const FBoxSphereBounds Local = Ship->ComputeModelLocalBounds();
		const FTransform Model = Ship->ComputeModelTransform();
		TestEqual(TEXT("the model's scaled radius"), Model.GetScale3D().X * Local.SphereRadius,
			static_cast<double>(Tuning->ModelRadiusM) * 100.0, 0.1);

		const FBox ModelBox = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("the model box %s is valid and centred"), *ModelBox.ToString()),
			ModelBox.IsValid && ModelBox.GetCenter().IsNearlyZero(0.1));

		// WingTipRight anchors on the model's right side and WingTipLeft on its left; both rows offset X and Z only,
		// so the side stays the box's Y edge. Collapsed to the origin both would read zero.
		const FVector RightTip = Ship->ComputeAttachPointLocation(ESKKBAttachPoint::WingTipRight);
		const FVector LeftTip = Ship->ComputeAttachPointLocation(ESKKBAttachPoint::WingTipLeft);
		TestTrue(*FString::Printf(TEXT("the right anchor is on the box's side: %s, box %s"),
			*RightTip.ToString(), *ModelBox.ToString()),
			FMath::IsNearlyEqual(RightTip.Y, ModelBox.Max.Y, 0.01) && ModelBox.Max.Y > 1.0);
		TestTrue(*FString::Printf(TEXT("the left anchor is on the box's side: %s, box %s"),
			*LeftTip.ToString(), *ModelBox.ToString()),
			FMath::IsNearlyEqual(LeftTip.Y, ModelBox.Min.Y, 0.01) && ModelBox.Min.Y < -1.0);
		TestTrue(TEXT("the wing mesh is shown"), Ship->GetPartComponent(ESKKBShipPart::WingRight)->IsVisible());
	});

	It("hangs the parts on the hull's sockets", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("SocketHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("SocketDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("SocketWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("SocketWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("SocketDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const FTransform HullToWorld = Ship->GetShipModel()->GetComponentTransform();
		const FVector ExpectedWingLeft = HullToWorld.TransformPosition(FVector(50.0, 0.0, 0.0));
		const FVector ExpectedWingRight = HullToWorld.TransformPosition(FVector(-50.0, 0.0, 0.0));
		const FVector ExpectedDishBase = HullToWorld.TransformPosition(FVector(0.0, 0.0, 50.0));
		TestTrue(*FString::Printf(TEXT("the left wing at %s"), *ExpectedWingLeft.ToString()),
			Ship->GetPartComponent(ESKKBShipPart::WingLeft)->GetComponentLocation().Equals(ExpectedWingLeft, 1e-3));
		TestTrue(*FString::Printf(TEXT("the right wing at %s"), *ExpectedWingRight.ToString()),
			Ship->GetPartComponent(ESKKBShipPart::WingRight)->GetComponentLocation().Equals(ExpectedWingRight, 1e-3));
		TestTrue(*FString::Printf(TEXT("the dish base at %s"), *ExpectedDishBase.ToString()),
			Ship->GetPartComponent(ESKKBShipPart::DishBase)->GetComponentLocation().Equals(ExpectedDishBase, 1e-3));

		// The dish hangs on the dish base's own socket.
		const FTransform DishBaseToWorld = Ship->GetPartComponent(ESKKBShipPart::DishBase)->GetComponentTransform();
		const FVector ExpectedDish = DishBaseToWorld.TransformPosition(FVector(0.0, 0.0, 50.0));
		TestTrue(*FString::Printf(TEXT("the dish at %s"), *ExpectedDish.ToString()),
			Ship->GetPartComponent(ESKKBShipPart::Dish)->GetComponentLocation().Equals(ExpectedDish, 1e-3));
	});

	It("composes the dish's sockets child first", [this]()
	{
		// A rotated DishBase socket and a nonzero dish offset do not commute, so only composing the dish's socket
		// first and the base's socket second matches the assembled components (and their rest bounds).
		UStaticMesh* Hull = CopyCube(TEXT("ChainHull"));
		AddSocket(Hull, ASKKBShipPawn::WingLeft, FVector(50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::WingRight, FVector(-50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::DishBase, FVector(0.0, 0.0, 50.0), FRotator(0.0, 90.0, 0.0));
		UStaticMesh* DishBase = CopyCube(TEXT("ChainDishBase"));
		AddSocket(DishBase, ASKKBShipPawn::Dish, FVector(10.0, 0.0, 0.0));
		UStaticMesh* WingLeft = CopyCube(TEXT("ChainWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("ChainWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("ChainDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const FTransform DishInBase(FRotator::ZeroRotator, FVector(10.0, 0.0, 0.0));
		const FTransform BaseInHull(FRotator(0.0, 90.0, 0.0), FVector(0.0, 0.0, 50.0));
		const FTransform InHull = Ship->ComputePartRestTransformInHull(ESKKBShipPart::Dish);
		TestTrue(*FString::Printf(TEXT("the dish's rest transform %s, expected %s"), *InHull.ToString(),
			*(DishInBase * BaseInHull).ToString()), InHull.Equals(DishInBase * BaseInHull, 1e-4));

		// The component chain is the ground truth: the same transform through the model.
		const FTransform Rest = Ship->ComputePartRestTransform(ESKKBShipPart::Dish);
		const FTransform Component = RelativeToVisual(Ship->GetPartComponent(ESKKBShipPart::Dish), Ship->GetVisualRoot());
		TestTrue(*FString::Printf(TEXT("the dish's rest transform %s, its component %s"),
			*Rest.ToString(), *Component.ToString()), Rest.Equals(Component, 1e-3));
	});

	It("keeps the parts out of collision", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("CollisionHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("CollisionDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("CollisionWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("CollisionWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("CollisionDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		// Visual only: the body carries the collision and the mass.
		for (const ESKKBShipPart Part : { ESKKBShipPart::WingLeft, ESKKBShipPart::WingRight,
			ESKKBShipPart::DishBase, ESKKBShipPart::Dish })
		{
			const UStaticMeshComponent* Component = Ship->GetPartComponent(Part);
			const int32 PartIndex = static_cast<int32>(Part);
			if (!TestNotNull(*FString::Printf(TEXT("part %d's component"), PartIndex), Component))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("part %d has no collision"), PartIndex),
				Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestFalse(*FString::Printf(TEXT("part %d generates no overlap events"), PartIndex),
				Component->GetGenerateOverlapEvents());
		}
	});

	It("gives each part a hidden shadow-only copy on lighting channel 2", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("ShadowHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("ShadowDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("ShadowWingLeft"));
		UStaticMesh* Dish = CopyCube(TEXT("ShadowDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		// The right wing stays empty: its copy has no mesh either.
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, nullptr, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}

		for (int32 Index = 0; Index < static_cast<int32>(ESKKBShipPart::Count); ++Index)
		{
			const ESKKBShipPart Part = static_cast<ESKKBShipPart>(Index);
			const UStaticMeshComponent* PartComponent = Ship->GetPartComponent(Part);
			const FString Label = FString::Printf(TEXT("part %d"), Index);
			if (!TestNotNull(*Label, PartComponent))
			{
				continue;
			}
			const FLightingChannels& PartChannels = PartComponent->LightingChannels;
			TestTrue(*(Label + TEXT(" is on channels 0 and 1, not 2")), PartChannels.bChannel0 && PartChannels.bChannel1 && !PartChannels.bChannel2);
			TestFalse(*(Label + TEXT(" casts no shadow itself")), static_cast<bool>(PartComponent->CastShadow));

			const UStaticMeshComponent* Copy = nullptr;
			for (const USceneComponent* Child : PartComponent->GetAttachChildren())
			{
				if (Child->GetName().EndsWith(TEXT("ShadowCopy")))
				{
					Copy = Cast<UStaticMeshComponent>(Child);
				}
			}
			if (!TestNotNull(*(Label + TEXT(" has a shadow copy on it")), Copy))
			{
				continue;
			}
			const FLightingChannels& CopyChannels = Copy->LightingChannels;
			TestTrue(*(Label + TEXT(" copy is on channels 1 and 2, not 0")), !CopyChannels.bChannel0 && CopyChannels.bChannel1 && CopyChannels.bChannel2);
			TestFalse(*(Label + TEXT(" copy is hidden")), Copy->IsVisible());
			TestTrue(*(Label + TEXT(" copy casts a hidden shadow")), static_cast<bool>(Copy->bCastHiddenShadow) && static_cast<bool>(Copy->CastShadow));
			TestTrue(*(Label + TEXT(" copy shows its part's mesh")), Copy->GetStaticMesh() == Ship->GetPartMesh(Part));
			TestTrue(*(Label + TEXT(" copy has no collision")), Copy->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestFalse(*(Label + TEXT(" copy generates no overlap events")), Copy->GetGenerateOverlapEvents());
			TestFalse(*(Label + TEXT(" copy takes no part in indirect lighting")), static_cast<bool>(Copy->bAffectDynamicIndirectLighting));
			TestFalse(*(Label + TEXT(" copy takes no part in distance field lighting")), static_cast<bool>(Copy->bAffectDistanceFieldLighting));
		}
		TestNull(TEXT("the empty right wing's copy has no mesh"), Ship->GetPartMesh(ESKKBShipPart::WingRight));
	});

	It("sizes the whole model", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("BoundsHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("BoundsDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("BoundsWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("BoundsWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("BoundsDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		// The five 100 cm cubes: the hull at the origin, the wings 50 cm either side, the dish base 50 cm up
		// and the dish another 50 cm above it.
		const FBoxSphereBounds Local = Ship->ComputeModelLocalBounds();
		const FBox LocalBox = Local.GetBox();
		TestTrue(*FString::Printf(TEXT("local box %s"), *LocalBox.ToString()),
			LocalBox.Min.Equals(FVector(-100.0, -50.0, -50.0), 1e-3)
			&& LocalBox.Max.Equals(FVector(100.0, 50.0, 150.0), 1e-3));

		// The union in the stated order, computed independently here.
		FBoxSphereBounds Expected = Hull->GetBounds();
		Expected = Expected + BoundsAt(WingLeft, FVector(50.0, 0.0, 0.0));
		Expected = Expected + BoundsAt(WingRight, FVector(-50.0, 0.0, 0.0));
		Expected = Expected + BoundsAt(DishBase, FVector(0.0, 0.0, 50.0));
		Expected = Expected + BoundsAt(Dish, FVector(0.0, 0.0, 100.0));
		TestTrue(*FString::Printf(TEXT("local bounds %s, expected %s"), *Local.ToString(), *Expected.ToString()),
			Local.Origin.Equals(Expected.Origin, 1e-3)
			&& Local.BoxExtent.Equals(Expected.BoxExtent, 1e-3)
			&& FMath::IsNearlyEqual(Local.SphereRadius, Expected.SphereRadius, 1e-3));

		// ModelRadiusM is the whole model's sphere, so the model's scale times that radius is it.
		const double ModelScale = Ship->ComputeModelTransform().GetScale3D().X;
		TestEqual(TEXT("the model's scaled radius"), ModelScale * Local.SphereRadius,
			static_cast<double>(Tuning->ModelRadiusM) * 100.0, 0.1);

		// The whole model's box is centred on the pivot.
		const FBox ModelBox = Ship->GetModelBox();
		TestTrue(*FString::Printf(TEXT("the model box %s is centred"), *ModelBox.ToString()),
			ModelBox.IsValid && ModelBox.GetCenter().IsNearlyZero(0.1));
	});

	It("warns once and uses the origin for a missing socket", [this]()
	{
		// One hull without sockets, its own ship: the warning must name the socket once per ship, so the second
		// ApplyShipTuning must not add another (the automation report fails on a count other than one). The expected
		// text includes the words around the socket name: the part mesh's own name (NoSocketWingLeft) also
		// contains "WingLeft", so a message naming only the mesh would satisfy the shorter substring.
		AddExpectedMessage(TEXT("has no WingLeft socket"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		UStaticMesh* Hull = CopyCube(TEXT("NoSocketHull"));
		UStaticMesh* WingLeft = CopyCube(TEXT("NoSocketWingLeft"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, nullptr, nullptr, nullptr, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		TestTrue(TEXT("the wing sits at the hull's origin"),
			Ship->GetPartComponent(ESKKBShipPart::WingLeft)->GetComponentLocation()
				.Equals(Ship->GetShipModel()->GetComponentLocation(), 1e-3));
		Ship->ApplyShipTuning();
		TestTrue(TEXT("still at the hull's origin"),
			Ship->GetPartComponent(ESKKBShipPart::WingLeft)->GetComponentLocation()
				.Equals(Ship->GetShipModel()->GetComponentLocation(), 1e-3));
	});

	It("hides an empty part and leaves it out of the bounds", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("EmptyPartHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("EmptyPartDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("EmptyPartWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("EmptyPartWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("EmptyPartDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, nullptr, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		TestFalse(TEXT("an empty dish is hidden"), Ship->GetPartComponent(ESKKBShipPart::Dish)->IsVisible());
		FBoxSphereBounds Expected = Hull->GetBounds();
		Expected = Expected + BoundsAt(WingLeft, FVector(50.0, 0.0, 0.0));
		Expected = Expected + BoundsAt(WingRight, FVector(-50.0, 0.0, 0.0));
		Expected = Expected + BoundsAt(DishBase, FVector(0.0, 0.0, 50.0));
		const FBoxSphereBounds Local = Ship->ComputeModelLocalBounds();
		TestTrue(*FString::Printf(TEXT("bounds without the dish: %s, expected %s"), *Local.ToString(), *Expected.ToString()),
			Local.Origin.Equals(Expected.Origin, 1e-3)
			&& Local.BoxExtent.Equals(Expected.BoxExtent, 1e-3)
			&& FMath::IsNearlyEqual(Local.SphereRadius, Expected.SphereRadius, 1e-3));

		// No dish base mesh, but a dish: it shows at the dish base's origin. No socket is missed on a mesh that is
		// not set, so this ship warns about nothing.
		ASKKBShipPawn* BareShip = SpawnWithParts(Hull, nullptr, nullptr, nullptr, Dish, Tuning);
		if (TestNotNull(TEXT("the second ship"), BareShip))
		{
			TestTrue(TEXT("the dish shows"), BareShip->GetPartComponent(ESKKBShipPart::Dish)->IsVisible());
			TestTrue(*FString::Printf(TEXT("the dish at the dish base's origin: %s vs %s"),
				*BareShip->GetPartComponent(ESKKBShipPart::Dish)->GetComponentLocation().ToString(),
				*BareShip->GetPartComponent(ESKKBShipPart::DishBase)->GetComponentLocation().ToString()),
				BareShip->GetPartComponent(ESKKBShipPart::Dish)->GetComponentLocation()
					.Equals(BareShip->GetPartComponent(ESKKBShipPart::DishBase)->GetComponentLocation(), 1e-3));
		}
	});

	It("hangs the wing tips on the wings at their old places", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("TipsHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("TipsDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("TipsWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("TipsWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("TipsDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const USceneComponent* VisualRoot = Ship->GetVisualRoot();
		for (const ESKKBAttachPoint Point : { ESKKBAttachPoint::WingTipRight, ESKKBAttachPoint::WingTipLeft })
		{
			const ESKKBShipPart Wing = Point == ESKKBAttachPoint::WingTipRight
				? ESKKBShipPart::WingRight
				: ESKKBShipPart::WingLeft;
			const USceneComponent* Component = Ship->GetAttachPoint(Point);
			const FString Name = SKKBAttachPoints::GetPointName(Point).ToString();
			if (!TestNotNull(*FString::Printf(TEXT("%s exists"), *Name), Component))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s on its wing"), *Name),
				Component->GetAttachParent() == Ship->GetPartComponent(Wing));
			const FTransform Relative = RelativeToVisual(Component, VisualRoot);
			TestTrue(*FString::Printf(TEXT("%s at %s, expected %s"), *Name, *Relative.GetLocation().ToString(),
				*Ship->ComputeAttachPointLocation(Point).ToString()),
				Relative.GetLocation().Equals(Ship->ComputeAttachPointLocation(Point), 1e-3));
			TestTrue(*FString::Printf(TEXT("%s's rotation is identity: %s"), *Name, *Relative.GetRotation().ToString()),
				IsIdentityRotation(Relative, 1e-4));
			TestTrue(*FString::Printf(TEXT("%s's world scale is 1: %s"), *Name,
				*Component->GetComponentScale().ToString()),
				Component->GetComponentScale().Equals(FVector::OneVector, 1e-4));
		}
	});

	It("falls back to the visual root without a wing mesh", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("FallbackHull"));
		UStaticMesh* WingRight = CopyCube(TEXT("FallbackWingRight"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, nullptr, nullptr, nullptr, nullptr, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const USceneComponent* VisualRoot = Ship->GetVisualRoot();
		const auto CheckState = [this, Ship, VisualRoot](const TCHAR* When, const bool bRightOnWing)
		{
			for (const ESKKBAttachPoint Point : { ESKKBAttachPoint::WingTipRight, ESKKBAttachPoint::WingTipLeft })
			{
				const bool bOnWing = bRightOnWing && Point == ESKKBAttachPoint::WingTipRight;
				const ESKKBShipPart Wing = Point == ESKKBAttachPoint::WingTipRight
					? ESKKBShipPart::WingRight
					: ESKKBShipPart::WingLeft;
				const USceneComponent* Component = Ship->GetAttachPoint(Point);
				const FString Name = SKKBAttachPoints::GetPointName(Point).ToString();
				if (!TestNotNull(*FString::Printf(TEXT("%s: %s exists"), When, *Name), Component))
				{
					continue;
				}
				const USceneComponent* ExpectedParent = bOnWing
					? Ship->GetPartComponent(Wing)
					: VisualRoot;
				TestTrue(*FString::Printf(TEXT("%s: %s's parent"), When, *Name),
					Component->GetAttachParent() == ExpectedParent);
				const FTransform Relative = RelativeToVisual(Component, VisualRoot);
				TestTrue(*FString::Printf(TEXT("%s: %s at %s, expected %s"), When, *Name,
					*Relative.GetLocation().ToString(), *Ship->ComputeAttachPointLocation(Point).ToString()),
					Relative.GetLocation().Equals(Ship->ComputeAttachPointLocation(Point), 1e-3));
				TestTrue(*FString::Printf(TEXT("%s: %s's rotation is identity"), When, *Name),
					IsIdentityRotation(Relative, 1e-4));
				TestTrue(*FString::Printf(TEXT("%s: %s's world scale is 1"), When, *Name),
					Component->GetComponentScale().Equals(FVector::OneVector, 1e-4));
			}
		};

		CheckState(TEXT("without wings"), false);

		Ship->ShipWingRightMesh = WingRight;
		Ship->ApplyShipTuning();
		CheckState(TEXT("with the right wing"), true);

		Ship->ShipWingRightMesh = nullptr;
		Ship->ApplyShipTuning();
		CheckState(TEXT("with the wing cleared again"), false);
	});

	It("carries the wing tips with the wing", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("SwingHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("SwingDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("SwingWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("SwingWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("SwingDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const USceneComponent* VisualRoot = Ship->GetVisualRoot();
		USceneComponent* RightWing = Ship->GetPartComponent(ESKKBShipPart::WingRight);
		USceneComponent* LeftWing = Ship->GetPartComponent(ESKKBShipPart::WingLeft);
		const USceneComponent* RightTip = Ship->GetAttachPoint(ESKKBAttachPoint::WingTipRight);
		const USceneComponent* LeftTip = Ship->GetAttachPoint(ESKKBAttachPoint::WingTipLeft);
		if (!TestNotNull(TEXT("the right wing"), RightWing) || !TestNotNull(TEXT("the left wing"), LeftWing)
			|| !TestNotNull(TEXT("the right tip"), RightTip) || !TestNotNull(TEXT("the left tip"), LeftTip))
		{
			return;
		}

		const double RightZBefore = RelativeToVisual(RightTip, VisualRoot).GetLocation().Z;
		const double LeftZBefore = RelativeToVisual(LeftTip, VisualRoot).GetLocation().Z;
		const double RightDistanceBefore = FVector::Dist(RightTip->GetComponentLocation(), RightWing->GetComponentLocation());
		const double LeftDistanceBefore = FVector::Dist(LeftTip->GetComponentLocation(), LeftWing->GetComponentLocation());

		// The right wing's outward tip is local -X, the left wing's local +X; a pitch of -5 and +5 lifts them.
		RightWing->SetRelativeRotation(FRotator(-5.0, 0.0, 0.0));
		LeftWing->SetRelativeRotation(FRotator(5.0, 0.0, 0.0));

		const double RightZAfter = RelativeToVisual(RightTip, VisualRoot).GetLocation().Z;
		const double LeftZAfter = RelativeToVisual(LeftTip, VisualRoot).GetLocation().Z;
		TestTrue(*FString::Printf(TEXT("the right tip rose: %.3f -> %.3f"), RightZBefore, RightZAfter), RightZAfter > RightZBefore);
		TestTrue(*FString::Printf(TEXT("the left tip rose: %.3f -> %.3f"), LeftZBefore, LeftZAfter), LeftZAfter > LeftZBefore);
		TestEqual(TEXT("the right tip keeps its distance to its hinge"),
			FVector::Dist(RightTip->GetComponentLocation(), RightWing->GetComponentLocation()), RightDistanceBefore, 1e-3);
		TestEqual(TEXT("the left tip keeps its distance to its hinge"),
			FVector::Dist(LeftTip->GetComponentLocation(), LeftWing->GetComponentLocation()), LeftDistanceBefore, 1e-3);
	});

	It("keeps a nudge while the wing is deflected", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("NudgeHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("NudgeDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("NudgeWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("NudgeWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("NudgeDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const USceneComponent* VisualRoot = Ship->GetVisualRoot();
		USceneComponent* RightWing = Ship->GetPartComponent(ESKKBShipPart::WingRight);
		const USceneComponent* RightTip = Ship->GetAttachPoint(ESKKBAttachPoint::WingTipRight);
		if (!TestNotNull(TEXT("the right wing"), RightWing) || !TestNotNull(TEXT("the right tip"), RightTip))
		{
			return;
		}

		RightWing->SetRelativeRotation(FRotator(-5.0, 0.0, 0.0));
		const FVector RestBefore = Ship->ComputeAttachPointLocation(ESKKBAttachPoint::WingTipRight);
		TestTrue(TEXT("nudge the right wing tip"), Ship->NudgeAttachPoint(ESKKBAttachPoint::WingTipRight, FVector(0.1, 0.0, 0.0)));
		const FVector RestAfter = Ship->ComputeAttachPointLocation(ESKKBAttachPoint::WingTipRight);
		TestTrue(*FString::Printf(TEXT("the nudge moves the rest point 10 cm along X: %s -> %s"),
			*RestBefore.ToString(), *RestAfter.ToString()),
			RestAfter.Equals(RestBefore + FVector(10.0, 0.0, 0.0), 1e-6));

		// While deflected, the point sits at the rest point turned about the hinge by the wing's swing.
		const FVector Deflected = RelativeToVisual(RightTip, VisualRoot).GetLocation();
		const FVector Hinge = RelativeToVisual(RightWing, VisualRoot).GetLocation();
		const FQuat RestRotation = Ship->ComputePartRestTransform(ESKKBShipPart::WingRight).GetRotation();
		const FQuat Swing = RestRotation * FRotator(-5.0, 0.0, 0.0).Quaternion() * RestRotation.Inverse();
		const FVector ExpectedDeflected = Hinge + Swing.RotateVector(RestAfter - Hinge);
		TestTrue(*FString::Printf(TEXT("the deflected point %s, expected %s"), *Deflected.ToString(), *ExpectedDeflected.ToString()),
			Deflected.Equals(ExpectedDeflected, 1e-3));

		// With the wing back at rest the point is the nudged rest point.
		RightWing->SetRelativeRotation(FRotator::ZeroRotator);
		const FVector Undeflected = RelativeToVisual(RightTip, VisualRoot).GetLocation();
		TestTrue(*FString::Printf(TEXT("the rest point %s, expected %s"), *Undeflected.ToString(), *RestAfter.ToString()),
			Undeflected.Equals(RestAfter, 1e-3));
	});

	It("parts and wing tips follow a ModelRadiusM edit", [this]()
	{
		UStaticMesh* Hull = MakeHull(TEXT("ResizeHull"));
		UStaticMesh* DishBase = MakeDishBase(TEXT("ResizeDishBase"));
		UStaticMesh* WingLeft = CopyCube(TEXT("ResizeWingLeft"));
		UStaticMesh* WingRight = CopyCube(TEXT("ResizeWingRight"));
		UStaticMesh* Dish = CopyCube(TEXT("ResizeDish"));
		USKKBShipTuning* Tuning = MakeTuning();
		ASKKBShipPawn* Ship = SpawnWithParts(Hull, WingLeft, WingRight, DishBase, Dish, Tuning);
		if (!TestNotNull(TEXT("ship spawned"), Ship) || !TestNotNull(TEXT("the temp tuning"), Tuning))
		{
			return;
		}

		const USceneComponent* VisualRoot = Ship->GetVisualRoot();
		const FVector WingLeftBefore = RelativeToVisual(Ship->GetPartComponent(ESKKBShipPart::WingLeft), VisualRoot).GetLocation();
		const FVector DishBefore = RelativeToVisual(Ship->GetPartComponent(ESKKBShipPart::Dish), VisualRoot).GetLocation();
		TestTrue(TEXT("the parts start off the model's origin"), !WingLeftBefore.IsNearlyZero(1.0) && !DishBefore.IsNearlyZero(1.0));

		Tuning->ModelRadiusM *= 2.f;
		Tuning->NotifyEdited();
		TestTrue(TEXT("the edit is applied"), Ship->RefreshTuningIfChanged());

		const FVector WingLeftAfter = RelativeToVisual(Ship->GetPartComponent(ESKKBShipPart::WingLeft), VisualRoot).GetLocation();
		const FVector DishAfter = RelativeToVisual(Ship->GetPartComponent(ESKKBShipPart::Dish), VisualRoot).GetLocation();
		TestTrue(*FString::Printf(TEXT("the left wing's place doubled: %s -> %s"), *WingLeftBefore.ToString(), *WingLeftAfter.ToString()),
			WingLeftAfter.Equals(WingLeftBefore * 2.0, 1e-3));
		TestTrue(*FString::Printf(TEXT("the dish's place doubled: %s -> %s"), *DishBefore.ToString(), *DishAfter.ToString()),
			DishAfter.Equals(DishBefore * 2.0, 1e-3));

		for (const ESKKBAttachPoint Point : { ESKKBAttachPoint::WingTipRight, ESKKBAttachPoint::WingTipLeft })
		{
			const USceneComponent* Component = Ship->GetAttachPoint(Point);
			if (TestNotNull(TEXT("a wing tip"), Component))
			{
				TestTrue(*FString::Printf(TEXT("%s still at its computed place"), *SKKBAttachPoints::GetPointName(Point).ToString()),
					RelativeToVisual(Component, VisualRoot).GetLocation()
						.Equals(Ship->ComputeAttachPointLocation(Point), 1e-3));
			}
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

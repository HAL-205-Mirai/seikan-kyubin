#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Ship/SKKBShipGlowComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "Ship/SKKBShipTuning.h"
#include "Ship/Tests/SKKBShipTestTuning.h"
#include "UObject/Package.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBShipGlowSpec
{
	/** The glow slots' names in the scout meshes (#51). */
	const FName ThrusterSlot(TEXT("M_Thruster"));
	const FName NoseLensSlot(TEXT("M_NoseLens"));
	const FName CanopySlot(TEXT("M_CanopyGlass"));
	const FName FeedBallSlot(TEXT("M_FeedBall"));

	/** The temporary tuning's four intensities, all different so a value names the slot it reached. */
	constexpr float ThrusterIntensity = 2.5f;
	constexpr float NoseLensIntensity = 3.5f;
	constexpr float CanopyIntensity = 1.25f;
	constexpr float FeedBallIntensity = 4.5f;
}

BEGIN_DEFINE_SPEC(FSKKBShipGlowComponentSpec, "SKKB.Ship.GlowComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** A bare game world, like the parts spec's: no game mode and no player controller. */
	UWorld* World = nullptr;

	/** The temp tuning this test made; AfterEach discards it. */
	FSKKBShipTempTunings TempTunings;

	/** The engine cube, 100 cm across and centred on its origin; every mesh here is a copy of it. */
	UStaticMesh* Cube = nullptr;

	/** The copies this test made: the transient package owns them and the ship's properties keep them alive. */
	TArray<UStaticMesh*> Copies;

	/** One distinct source material per glow slot, made in BeforeEach; a MID's parent names the slot it came from. */
	TArray<UMaterialInstanceConstant*> Sources;

	/** The material on slot 0 of the fixture meshes. */
	UMaterialInterface* BaseMaterial = nullptr;

	/** A material the component did not make, for the override it must keep. */
	UMaterialInterface* ForeignMaterial = nullptr;

	/** Makes every source's name unique in this process. */
	int32 SourceCount = 0;

	ASKKBShipPawn* Ship = nullptr;
	USKKBShipGlowComponent* Glow = nullptr;
	USKKBShipTuning* Numbers = nullptr;

	/**
	 * A transient material instance in the transient package, distinct from every other source, parented to the
	 * engine's default material. A material instance can parent a dynamic one only when it is a constant instance:
	 * a dynamic instance is rejected (SetParentInternal), so the component's MID would have no parent to show.
	 */
	UMaterialInstanceConstant* MakeSource(const TCHAR* Name)
	{
		const FString UniqueName = FString::Printf(TEXT("GlowSpecSource%d_%s"), ++SourceCount, Name);
		UMaterialInstanceConstant* Source = NewObject<UMaterialInstanceConstant>(GetTransientPackage(), FName(*UniqueName));
		if (Source)
		{
			Source->Parent = BaseMaterial;
		}
		return Source;
	}

	/** A copy of the engine cube in the transient package; the engine asset itself never gets a socket or a slot. */
	UStaticMesh* CopyCube(const TCHAR* Name)
	{
		UStaticMesh* Copy = Cube ? DuplicateObject<UStaticMesh>(Cube, GetTransientPackage(), FName(Name)) : nullptr;
		if (Copy)
		{
			Copies.Add(Copy);
		}
		return Copy;
	}

	/** Adds a socket at Location (cm, Mesh's own frame) to a mesh copy. */
	static void AddSocket(UStaticMesh* Mesh, const FName Name, const FVector& Location)
	{
		if (!Mesh)
		{
			return;
		}
		UStaticMeshSocket* Socket = NewObject<UStaticMeshSocket>(Mesh);
		Socket->SocketName = Name;
		Socket->RelativeLocation = Location;
		Mesh->AddSocket(Socket);
	}

	/** Gives a mesh copy exactly these material slots, in this order. */
	static void SetSlots(UStaticMesh* Mesh, const TArray<TPair<FName, UMaterialInterface*>>& Slots)
	{
		if (!Mesh)
		{
			return;
		}
		Mesh->GetStaticMaterials().Reset();
		for (const TPair<FName, UMaterialInterface*>& Slot : Slots)
		{
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Slot.Value, Slot.Key));
		}
	}

	/** Adds the three sockets the parts hang on. */
	static void AddPartSockets(UStaticMesh* Hull)
	{
		AddSocket(Hull, ASKKBShipPawn::WingLeft, FVector(50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::WingRight, FVector(-50.0, 0.0, 0.0));
		AddSocket(Hull, ASKKBShipPawn::DishBase, FVector(0.0, 0.0, 50.0));
	}

	/** The hull: slot 0 plus the thruster, nose lens and canopy slots, and the parts' sockets. */
	UStaticMesh* MakeHull(const TCHAR* Name)
	{
		UStaticMesh* Hull = CopyCube(Name);
		AddPartSockets(Hull);
		TArray<TPair<FName, UMaterialInterface*>> Slots;
		Slots.Emplace(NAME_None, BaseMaterial);
		Slots.Emplace(SKKBShipGlowSpec::ThrusterSlot, Sources[0]);
		Slots.Emplace(SKKBShipGlowSpec::NoseLensSlot, Sources[1]);
		Slots.Emplace(SKKBShipGlowSpec::CanopySlot, Sources[2]);
		SetSlots(Hull, Slots);
		return Hull;
	}

	/** The hull with the thruster and the nose lens swapped, each with its own source material. */
	UStaticMesh* MakeSwappedHull(const TCHAR* Name)
	{
		UStaticMesh* Hull = CopyCube(Name);
		AddPartSockets(Hull);
		TArray<TPair<FName, UMaterialInterface*>> Slots;
		Slots.Emplace(NAME_None, BaseMaterial);
		Slots.Emplace(SKKBShipGlowSpec::NoseLensSlot, Sources[1]);
		Slots.Emplace(SKKBShipGlowSpec::ThrusterSlot, Sources[0]);
		Slots.Emplace(SKKBShipGlowSpec::CanopySlot, Sources[2]);
		SetSlots(Hull, Slots);
		return Hull;
	}

	/** A smaller hull: slot 0 and the thruster only. */
	UStaticMesh* MakeThrusterOnlyHull(const TCHAR* Name)
	{
		UStaticMesh* Hull = CopyCube(Name);
		AddPartSockets(Hull);
		TArray<TPair<FName, UMaterialInterface*>> Slots;
		Slots.Emplace(NAME_None, BaseMaterial);
		Slots.Emplace(SKKBShipGlowSpec::ThrusterSlot, Sources[0]);
		SetSlots(Hull, Slots);
		return Hull;
	}

	/** A five-slot hull: the fixture's four slots plus a plain fifth one. */
	UStaticMesh* MakeFiveSlotHull(const TCHAR* Name)
	{
		UStaticMesh* Hull = CopyCube(Name);
		AddPartSockets(Hull);
		TArray<TPair<FName, UMaterialInterface*>> Slots;
		Slots.Emplace(NAME_None, BaseMaterial);
		Slots.Emplace(SKKBShipGlowSpec::ThrusterSlot, Sources[0]);
		Slots.Emplace(SKKBShipGlowSpec::NoseLensSlot, Sources[1]);
		Slots.Emplace(SKKBShipGlowSpec::CanopySlot, Sources[2]);
		Slots.Emplace(FName(TEXT("PlainSlot")), BaseMaterial);
		SetSlots(Hull, Slots);
		return Hull;
	}

	/** The dish base: slot 0 and the dish's socket. */
	UStaticMesh* MakeDishBase(const TCHAR* Name)
	{
		UStaticMesh* DishBase = CopyCube(Name);
		AddSocket(DishBase, ASKKBShipPawn::Dish, FVector(0.0, 0.0, 50.0));
		TArray<TPair<FName, UMaterialInterface*>> Slots;
		Slots.Emplace(NAME_None, BaseMaterial);
		SetSlots(DishBase, Slots);
		return DishBase;
	}

	/** The dish: slot 0 and the radar's feed ball glow slot. */
	UStaticMesh* MakeDish(const TCHAR* Name)
	{
		UStaticMesh* Dish = CopyCube(Name);
		TArray<TPair<FName, UMaterialInterface*>> Slots;
		Slots.Emplace(NAME_None, BaseMaterial);
		Slots.Emplace(SKKBShipGlowSpec::FeedBallSlot, Sources[3]);
		SetSlots(Dish, Slots);
		return Dish;
	}

	/** The slot table's row for a name; null when it is not a glow slot. */
	static const SKKBShipGlow::FSlot* FindSlot(const FName SlotName)
	{
		for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
		{
			if (Slot.SlotName == SlotName)
			{
				return &Slot;
			}
		}
		return nullptr;
	}

	/** The part component the slot belongs to, or null. */
	UStaticMeshComponent* PartOf(const FName SlotName) const
	{
		const SKKBShipGlow::FSlot* Slot = FindSlot(SlotName);
		return Ship && Slot ? Ship->GetPartComponent(Slot->Part) : nullptr;
	}

	/** The intensity the slot's MID carries, or -1 when there is none. */
	float IntensityOf(const FName SlotName) const
	{
		UMaterialInstanceDynamic* Material = Glow ? Glow->GetGlowMaterial(SlotName) : nullptr;
		return Material ? Material->K2_GetScalarParameterValue(SKKBShipGlow::IntensityParam) : -1.f;
	}

END_DEFINE_SPEC(FSKKBShipGlowComponentSpec)

void FSKKBShipGlowComponentSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		BaseMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
		if (!TestNotNull(TEXT("test world"), World) || !TestNotNull(TEXT("the engine cube"), Cube)
			|| !TestNotNull(TEXT("the engine's default material"), BaseMaterial))
		{
			return;
		}

		// Four different sources, so a MID's parent shows which glow slot it was made for.
		Sources.Reset();
		Sources.Add(MakeSource(TEXT("Thruster")));
		Sources.Add(MakeSource(TEXT("NoseLens")));
		Sources.Add(MakeSource(TEXT("Canopy")));
		Sources.Add(MakeSource(TEXT("FeedBall")));
		ForeignMaterial = MakeSource(TEXT("Foreign"));
		for (const UMaterialInstanceConstant* Source : Sources)
		{
			TestNotNull(TEXT("a glow source material"), Source);
		}
		if (!TestNotNull(TEXT("the foreign material"), ForeignMaterial))
		{
			return;
		}

		Numbers = TempTunings.Make(TEXT("GlowComponent"));
		if (!TestNotNull(TEXT("the temp tuning"), Numbers))
		{
			return;
		}
		Numbers->GlowThrusterIntensity = SKKBShipGlowSpec::ThrusterIntensity;
		Numbers->GlowNoseLensIntensity = SKKBShipGlowSpec::NoseLensIntensity;
		Numbers->GlowCanopyIntensity = SKKBShipGlowSpec::CanopyIntensity;
		Numbers->GlowFeedBallIntensity = SKKBShipGlowSpec::FeedBallIntensity;

		Ship = World->SpawnActor<ASKKBShipPawn>();
		if (!TestNotNull(TEXT("ship spawned"), Ship))
		{
			return;
		}
		SetShipTuning(Ship, Numbers);
		Ship->ShipModelMesh = MakeHull(TEXT("GlowSpecHull"));
		Ship->ShipDishBaseMesh = MakeDishBase(TEXT("GlowSpecDishBase"));
		Ship->ShipDishMesh = MakeDish(TEXT("GlowSpecDish"));
		Ship->ApplyShipTuning();

		Glow = NewObject<USKKBShipGlowComponent>(Ship);
		if (TestNotNull(TEXT("the glow component"), Glow))
		{
			Glow->RegisterComponent();
		}
	});

	AfterEach([this]()
	{
		TempTunings.DiscardAll();
		Copies.Reset();
		Sources.Reset();
		Numbers = nullptr;
		Ship = nullptr;
		Glow = nullptr;
		ForeignMaterial = nullptr;
		BaseMaterial = nullptr;
		Cube = nullptr;
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("lights all four glow slots", [this]()
	{
		if (!Ship || !Glow)
		{
			return;
		}
		Glow->ApplyGlow();

		/** A glow slot, its intensity and the source material its MID must have been made from. */
		struct FExpectedGlow
		{
			FName SlotName;
			float Intensity;
			UMaterialInterface* Source;
		};
		const FExpectedGlow Expected[] =
		{
			{ SKKBShipGlowSpec::ThrusterSlot, SKKBShipGlowSpec::ThrusterIntensity, Sources[0] },
			{ SKKBShipGlowSpec::NoseLensSlot, SKKBShipGlowSpec::NoseLensIntensity, Sources[1] },
			{ SKKBShipGlowSpec::CanopySlot, SKKBShipGlowSpec::CanopyIntensity, Sources[2] },
			{ SKKBShipGlowSpec::FeedBallSlot, SKKBShipGlowSpec::FeedBallIntensity, Sources[3] },
		};
		for (const FExpectedGlow& Row : Expected)
		{
			const FString Name = Row.SlotName.ToString();
			UStaticMeshComponent* Part = PartOf(Row.SlotName);
			if (!TestNotNull(*FString::Printf(TEXT("%s's part"), *Name), Part))
			{
				continue;
			}
			const int32 Index = Part->GetMaterialIndex(Row.SlotName);
			if (!TestTrue(*FString::Printf(TEXT("%s is a slot of its part's mesh"), *Name), Index != INDEX_NONE))
			{
				continue;
			}
			UMaterialInstanceDynamic* Mid = Glow->GetGlowMaterial(Row.SlotName);
			if (!TestNotNull(*FString::Printf(TEXT("%s has a dynamic material"), *Name), Mid))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s's MID is the material on its slot"), *Name), Part->GetMaterial(Index) == Mid);
			TestTrue(*FString::Printf(TEXT("%s's MID was made from its slot's source"), *Name), Mid->Parent.Get() == Row.Source);
			TestEqual(*FString::Printf(TEXT("%s's intensity"), *Name),
				Mid->K2_GetScalarParameterValue(SKKBShipGlow::IntensityParam), Row.Intensity, 1e-4f);
		}
	});

	It("writes an edited intensity on the next apply", [this]()
	{
		if (!Ship || !Glow || !Numbers)
		{
			return;
		}
		Glow->ApplyGlow();
		UMaterialInstanceDynamic* Before = Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot);
		if (!TestNotNull(TEXT("the thruster's first MID"), Before))
		{
			return;
		}

		Numbers->GlowThrusterIntensity = 5.f;
		Glow->ApplyGlow();

		UMaterialInstanceDynamic* After = Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot);
		if (!TestNotNull(TEXT("the thruster's MID after the edit"), After))
		{
			return;
		}
		TestTrue(TEXT("the MID is the same object"), After == Before);
		TestEqual(TEXT("the edited intensity"), IntensityOf(SKKBShipGlowSpec::ThrusterSlot), 5.f, 1e-4f);
		TestEqual(TEXT("the nose lens keeps its intensity"), IntensityOf(SKKBShipGlowSpec::NoseLensSlot),
			SKKBShipGlowSpec::NoseLensIntensity, 1e-4f);
	});

	It("rebuilds from the right slot when slots move", [this]()
	{
		if (!Ship || !Glow)
		{
			return;
		}
		Glow->ApplyGlow();
		UStaticMeshComponent* Hull = Ship->GetPartComponent(ESKKBShipPart::Hull);
		if (!TestNotNull(TEXT("the hull's component"), Hull))
		{
			return;
		}
		const int32 ThrusterBefore = Hull->GetMaterialIndex(SKKBShipGlowSpec::ThrusterSlot);
		const int32 NoseLensBefore = Hull->GetMaterialIndex(SKKBShipGlowSpec::NoseLensSlot);
		TestTrue(TEXT("the fixture puts the two slots at different indices"), ThrusterBefore != NoseLensBefore);

		Ship->ShipModelMesh = MakeSwappedHull(TEXT("GlowSpecSwappedHull"));
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();

		const int32 ThrusterIndex = Hull->GetMaterialIndex(SKKBShipGlowSpec::ThrusterSlot);
		const int32 NoseLensIndex = Hull->GetMaterialIndex(SKKBShipGlowSpec::NoseLensSlot);
		TestEqual(TEXT("the thruster now sits where the nose lens was"), ThrusterIndex, NoseLensBefore);
		TestEqual(TEXT("the nose lens now sits where the thruster was"), NoseLensIndex, ThrusterBefore);

		UMaterialInstanceDynamic* ThrusterMid = Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot);
		UMaterialInstanceDynamic* NoseLensMid = Glow->GetGlowMaterial(SKKBShipGlowSpec::NoseLensSlot);
		if (!TestNotNull(TEXT("the thruster's MID"), ThrusterMid)
			|| !TestNotNull(TEXT("the nose lens's MID"), NoseLensMid))
		{
			return;
		}
		TestTrue(TEXT("the thruster's MID is installed at its new index"), Hull->GetMaterial(ThrusterIndex) == ThrusterMid);
		TestTrue(TEXT("the nose lens's MID is installed at its new index"), Hull->GetMaterial(NoseLensIndex) == NoseLensMid);
		TestTrue(TEXT("the thruster's MID was made from the thruster's source"), ThrusterMid->Parent.Get() == Sources[0]);
		TestTrue(TEXT("the nose lens's MID was made from the nose lens's source"), NoseLensMid->Parent.Get() == Sources[1]);
		TestEqual(TEXT("the thruster's intensity"), IntensityOf(SKKBShipGlowSpec::ThrusterSlot),
			SKKBShipGlowSpec::ThrusterIntensity, 1e-4f);
		TestEqual(TEXT("the nose lens's intensity"), IntensityOf(SKKBShipGlowSpec::NoseLensSlot),
			SKKBShipGlowSpec::NoseLensIntensity, 1e-4f);
	});

	It("keeps no stale overrides", [this]()
	{
		if (!Ship || !Glow)
		{
			return;
		}
		Glow->ApplyGlow();
		UStaticMeshComponent* Hull = Ship->GetPartComponent(ESKKBShipPart::Hull);
		if (!TestNotNull(TEXT("the hull's component"), Hull))
		{
			return;
		}
		UMaterialInstanceDynamic* OldThruster = Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot);
		UMaterialInstanceDynamic* OldNoseLens = Glow->GetGlowMaterial(SKKBShipGlowSpec::NoseLensSlot);
		UMaterialInstanceDynamic* OldCanopy = Glow->GetGlowMaterial(SKKBShipGlowSpec::CanopySlot);
		UMaterialInstanceDynamic* FeedBall = Glow->GetGlowMaterial(SKKBShipGlowSpec::FeedBallSlot);
		if (!TestNotNull(TEXT("the first light made all four"), OldThruster)
			|| !TestNotNull(TEXT("the first light made all four"), OldNoseLens)
			|| !TestNotNull(TEXT("the first light made all four"), OldCanopy)
			|| !TestNotNull(TEXT("the first light made all four"), FeedBall))
		{
			return;
		}

		// A smaller hull with the thruster only: the other two slots have no mesh slot any more.
		UStaticMesh* Smaller = MakeThrusterOnlyHull(TEXT("GlowSpecSmallerHull"));
		Ship->ShipModelMesh = Smaller;
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();

		TestNull(TEXT("the nose lens's MID is gone"), Glow->GetGlowMaterial(SKKBShipGlowSpec::NoseLensSlot));
		TestNull(TEXT("the canopy's MID is gone"), Glow->GetGlowMaterial(SKKBShipGlowSpec::CanopySlot));
		TestNotNull(TEXT("the thruster's MID is there"), Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot));
		TestNotNull(TEXT("the dish's MID is untouched"), Glow->GetGlowMaterial(SKKBShipGlowSpec::FeedBallSlot));
		TestTrue(*FString::Printf(TEXT("the hull keeps %d overrides for a %d-slot mesh"),
			Hull->GetNumOverrideMaterials(), Smaller->GetStaticMaterials().Num()),
			Hull->GetNumOverrideMaterials() <= Smaller->GetStaticMaterials().Num());

		// No index carries an instance the component made for a slot that has gone.
		UMaterialInstanceDynamic* NewThruster = Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot);
		for (int32 Index = 0; Index < Hull->GetNumOverrideMaterials(); ++Index)
		{
			const UMaterialInterface* Material = Hull->GetMaterial(Index);
			const FString Where = FString::Printf(TEXT("slot %d"), Index);
			TestTrue(*FString::Printf(TEXT("%s keeps no nose lens MID"), *Where), Material != OldNoseLens);
			TestTrue(*FString::Printf(TEXT("%s keeps no canopy MID"), *Where), Material != OldCanopy);
			TestTrue(*FString::Printf(TEXT("%s keeps no thruster MID other than the current one"), *Where),
				Material != OldThruster || Material == NewThruster);
		}

		// A plain cube copy has no glow slots and nothing to keep: the hull's override array empties.
		Ship->ShipDishBaseMesh = nullptr;
		Ship->ShipDishMesh = nullptr;
		Ship->ShipModelMesh = CopyCube(TEXT("GlowSpecPlainHull"));
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();

		TestEqual(TEXT("a plain hull keeps no overrides"), Hull->GetNumOverrideMaterials(), 0);
		TestNull(TEXT("no thruster MID without the slot"), Glow->GetGlowMaterial(SKKBShipGlowSpec::ThrusterSlot));
	});

	It("keeps an override it does not own", [this]()
	{
		if (!Ship || !Glow)
		{
			return;
		}
		UStaticMeshComponent* Hull = Ship->GetPartComponent(ESKKBShipPart::Hull);
		if (!TestNotNull(TEXT("the hull's component"), Hull))
		{
			return;
		}

		Hull->SetMaterial(0, ForeignMaterial);
		Glow->ApplyGlow();
		TestTrue(TEXT("the foreign override survives the first light"), Hull->GetMaterial(0) == ForeignMaterial);

		// Another hull with slot 0: the override belongs to slot 0, not to the mesh object.
		Ship->ShipModelMesh = MakeHull(TEXT("GlowSpecOtherHull"));
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();
		TestTrue(TEXT("the foreign override survives the mesh change"), Hull->GetMaterial(0) == ForeignMaterial);

		// A five-slot hull: a plain fifth slot carries a foreign override.
		Ship->ShipModelMesh = MakeFiveSlotHull(TEXT("GlowSpecFiveSlotHull"));
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();
		Hull->SetMaterial(4, ForeignMaterial);
		TestTrue(TEXT("the foreign override is on the fifth slot"), Hull->GetMaterial(4) == ForeignMaterial);

		// The four-slot hull has no index 4: the kept override's index no longer exists, so it is dropped, and the
		// override array never grows past the new mesh's slots.
		UStaticMesh* Short = MakeHull(TEXT("GlowSpecShortHull"));
		Ship->ShipModelMesh = Short;
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();
		TestTrue(TEXT("the override on the missing index is gone"), Hull->GetMaterial(4) != ForeignMaterial);
		TestTrue(*FString::Printf(TEXT("the hull keeps %d overrides for a %d-slot mesh"),
			Hull->GetNumOverrideMaterials(), Short->GetStaticMaterials().Num()),
			Hull->GetNumOverrideMaterials() <= Short->GetStaticMaterials().Num());
		TestTrue(TEXT("the override on the surviving slot 0 is kept"), Hull->GetMaterial(0) == ForeignMaterial);
	});

	It("does nothing on a mesh without glow slots", [this]()
	{
		if (!Ship || !Glow)
		{
			return;
		}
		Ship->ShipDishBaseMesh = nullptr;
		Ship->ShipModelMesh = CopyCube(TEXT("GlowSpecNoGlowHull"));
		Ship->ShipDishMesh = CopyCube(TEXT("GlowSpecNoGlowDish"));
		Ship->ApplyShipTuning();
		Glow->ApplyGlow();

		UStaticMeshComponent* Hull = Ship->GetPartComponent(ESKKBShipPart::Hull);
		UStaticMeshComponent* Dish = Ship->GetPartComponent(ESKKBShipPart::Dish);
		if (TestNotNull(TEXT("the hull's component"), Hull) && TestNotNull(TEXT("the dish's component"), Dish))
		{
			TestEqual(TEXT("the hull keeps no overrides"), Hull->GetNumOverrideMaterials(), 0);
			TestEqual(TEXT("the dish keeps no overrides"), Dish->GetNumOverrideMaterials(), 0);
		}
		for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
		{
			TestNull(*FString::Printf(TEXT("no %s MID"), *Slot.SlotName.ToString()), Glow->GetGlowMaterial(Slot.SlotName));
		}
	});

	It("does nothing in an editor world", [this]()
	{
		if (!Ship || !Numbers)
		{
			return;
		}
		UWorld* EditorWorld = UWorld::CreateWorld(EWorldType::Editor, false);
		if (!TestNotNull(TEXT("the editor world"), EditorWorld))
		{
			return;
		}

		ASKKBShipPawn* EditorShip = EditorWorld->SpawnActor<ASKKBShipPawn>();
		if (TestNotNull(TEXT("a ship in the editor world"), EditorShip))
		{
			SetShipTuning(EditorShip, Numbers);
			EditorShip->ShipModelMesh = MakeHull(TEXT("GlowSpecEditorHull"));
			EditorShip->ShipDishBaseMesh = MakeDishBase(TEXT("GlowSpecEditorDishBase"));
			EditorShip->ShipDishMesh = MakeDish(TEXT("GlowSpecEditorDish"));
			EditorShip->ApplyShipTuning();

			USKKBShipGlowComponent* EditorGlow = NewObject<USKKBShipGlowComponent>(EditorShip);
			if (TestNotNull(TEXT("the glow component in the editor world"), EditorGlow))
			{
				EditorGlow->RegisterComponent();
				EditorGlow->ApplyGlow();

				for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
				{
					TestNull(*FString::Printf(TEXT("no %s MID in an editor world"), *Slot.SlotName.ToString()),
						EditorGlow->GetGlowMaterial(Slot.SlotName));
				}
				UStaticMeshComponent* EditorHull = EditorShip->GetPartComponent(ESKKBShipPart::Hull);
				UStaticMeshComponent* EditorDish = EditorShip->GetPartComponent(ESKKBShipPart::Dish);
				if (TestNotNull(TEXT("the editor world's hull"), EditorHull)
					&& TestNotNull(TEXT("the editor world's dish"), EditorDish))
				{
					TestEqual(TEXT("the editor world's hull keeps no overrides"), EditorHull->GetNumOverrideMaterials(), 0);
					TestEqual(TEXT("the editor world's dish keeps no overrides"), EditorDish->GetNumOverrideMaterials(), 0);
				}
			}
		}

		EditorWorld->DestroyWorld(false);
	});

	It("does nothing on a class default", [this]()
	{
		USKKBShipGlowComponent* Default = GetMutableDefault<USKKBShipGlowComponent>();
		if (!TestNotNull(TEXT("the class default"), Default))
		{
			return;
		}
		UPackage* Package = Default->GetPackage();
		const bool bDirtyBefore = Package && Package->IsDirty();
		Default->ApplyGlow();
		if (Package)
		{
			TestTrue(TEXT("the class default's package is no dirtier"), Package->IsDirty() == bDirtyBefore);
		}
		for (const SKKBShipGlow::FSlot& Slot : SKKBShipGlow::GetSlots())
		{
			TestNull(*FString::Printf(TEXT("no %s MID on the class default"), *Slot.SlotName.ToString()),
				Default->GetGlowMaterial(Slot.SlotName));
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

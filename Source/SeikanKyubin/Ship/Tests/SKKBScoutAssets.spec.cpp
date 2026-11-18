#include "Misc/AutomationTest.h"

#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceConstant.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** A scout mesh asset (issue #51): its name in /Game/Ship/Scout, and its bounds in its own frame. */
	struct FSKKBScoutAssetsSpecMesh
	{
		const TCHAR* Name;
		FVector Min;
		FVector Max;
	};

	/** The scout meshes, with the bounds decoded from the glbs (usage note §6, within 1 cm). */
	const FSKKBScoutAssetsSpecMesh GSKKBScoutAssetsSpecMeshes[] =
	{
		{ TEXT("SM_SKKBScoutHull"), FVector(-159.6, -496.0, 0.0), FVector(159.6, 543.0, 435.6) },
		{ TEXT("SM_SKKBScoutWingLeft"), FVector(0.0, -175.0, -52.3), FVector(598.5, 105.0, 10.9) },
		{ TEXT("SM_SKKBScoutWingRight"), FVector(-598.5, -175.0, -52.3), FVector(0.0, 105.0, 10.9) },
		{ TEXT("SM_SKKBScoutDishBase"), FVector(-46.0, -46.0, 0.0), FVector(46.0, 46.0, 65.0) },
		{ TEXT("SM_SKKBScoutDish"), FVector(-103.0, -66.1, -32.4), FVector(103.0, 100.2, 114.1) },
	};

	UStaticMesh* SKKBScoutAssetsSpecLoadMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Ship/Scout/%s.%s"), Name, Name));
	}

	UMaterialInterface* SKKBScoutAssetsSpecLoadMaterial(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Ship/Scout/%s.%s"), Name, Name));
	}

	FString SKKBScoutAssetsSpecPath(const UObject* Object)
	{
		return Object ? Object->GetPathName() : FString(TEXT("null"));
	}

	/** The base material behind a slot's material (an instance walks up to its parent), or null. */
	UMaterial* SKKBScoutAssetsSpecBaseMaterial(UMaterialInterface* Material)
	{
		UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
		// UMaterial::GetMaterial() returns itself, so this is the base material at the end of the chain.
		return Base ? Base->GetMaterial() : nullptr;
	}

	/** True when the material can render on Nanite meshes (issue #51 follow-up: the scout meshes are Nanite). */
	bool SKKBScoutAssetsSpecUsesNanite(UMaterialInterface* Material)
	{
		const UMaterial* Base = SKKBScoutAssetsSpecBaseMaterial(Material);
		return Base != nullptr && Base->GetUsageByFlag(MATUSAGE_Nanite);
	}
}

BEGIN_DEFINE_SPEC(FSKKBScoutAssetsSpec, "SKKB.Ship.ScoutAssets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBScoutAssetsSpec)

void FSKKBScoutAssetsSpec::Define()
{
	It("imports the five scout meshes with their own origins", [this]()
	{
		for (const FSKKBScoutAssetsSpecMesh& Expected : GSKKBScoutAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the Task 1 import script)"), Expected.Name), Mesh))
			{
				continue;
			}
			const FBox Box = Mesh->GetBounds().GetBox();
			TestTrue(*FString::Printf(TEXT("%s bounds %s..%s, expected %s..%s"), Expected.Name,
				*Box.Min.ToString(), *Box.Max.ToString(), *Expected.Min.ToString(), *Expected.Max.ToString()),
				Box.Min.Equals(Expected.Min, 1.0) && Box.Max.Equals(Expected.Max, 1.0));
		}
	});

	It("puts the hinges in sockets", [this]()
	{
		/** A hinge socket: the mesh that carries it, its name, and its location in that mesh's frame. */
		struct FSKKBScoutAssetsSpecSocket
		{
			const TCHAR* Mesh;
			const TCHAR* Socket;
			FVector Location;
		};
		const FSKKBScoutAssetsSpecSocket Expected[] =
		{
			{ TEXT("SM_SKKBScoutHull"), TEXT("WingLeft"), FVector(158.0, 0.0, 162.62) },
			{ TEXT("SM_SKKBScoutHull"), TEXT("WingRight"), FVector(-158.0, 0.0, 162.62) },
			{ TEXT("SM_SKKBScoutHull"), TEXT("DishBase"), FVector(0.0, 110.0, 284.04) },
			{ TEXT("SM_SKKBScoutDishBase"), TEXT("Dish"), FVector(0.0, -3.0, 60.0) },
		};
		for (const FSKKBScoutAssetsSpecSocket& Row : Expected)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Row.Mesh);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the Task 1 import script)"), Row.Mesh), Mesh))
			{
				continue;
			}
			const UStaticMeshSocket* Socket = Mesh->FindSocket(Row.Socket);
			if (!TestNotNull(*FString::Printf(TEXT("%s's %s socket"), Row.Mesh, Row.Socket), Socket))
			{
				continue;
			}
			TestTrue(*FString::Printf(TEXT("%s's %s socket at %s, expected %s"), Row.Mesh, Row.Socket,
				*Socket->RelativeLocation.ToString(), *Row.Location.ToString()),
				Socket->RelativeLocation.Equals(Row.Location, 0.01));
			TestTrue(*FString::Printf(TEXT("%s's %s socket has no rotation: %s"), Row.Mesh, Row.Socket,
				*Socket->RelativeRotation.ToString()), Socket->RelativeRotation.IsNearlyZero(0.01));
			TestTrue(*FString::Printf(TEXT("%s's %s socket has unit scale: %s"), Row.Mesh, Row.Socket,
				*Socket->RelativeScale.ToString()), Socket->RelativeScale.Equals(FVector::OneVector, 0.01));
		}
	});

	It("uses the vertex colour material and the glow instances", [this]()
	{
		const TCHAR* VertexColorName = TEXT("M_SKKBPolyforkVertexColor");
		const TCHAR* GlowName = TEXT("M_SKKBShipGlow");
		UMaterialInterface* VertexColor = SKKBScoutAssetsSpecLoadMaterial(VertexColorName);
		UMaterialInterface* Glow = SKKBScoutAssetsSpecLoadMaterial(GlowName);
		if (!TestNotNull(TEXT("M_SKKBPolyforkVertexColor (run the Task 1 import script)"), VertexColor)
			|| !TestNotNull(TEXT("M_SKKBShipGlow (run the Task 1 import script)"), Glow))
		{
			return;
		}

		// The five scout meshes are imported as Nanite: without bUsedWithNanite on the parent materials, PIE logs
		// "missing bUsedWithNanite=True" and the game draws the default material instead of the vertex colours
		// and the glow. The instances inherit the flag from M_SKKBShipGlow.
		TestTrue(TEXT("M_SKKBPolyforkVertexColor is used with Nanite"), SKKBScoutAssetsSpecUsesNanite(VertexColor));
		TestTrue(TEXT("M_SKKBShipGlow is used with Nanite"), SKKBScoutAssetsSpecUsesNanite(Glow));

		/** A mesh's slot count. */
		struct FSKKBScoutAssetsSpecSlotCount
		{
			const TCHAR* Mesh;
			int32 Count;
		};
		const FSKKBScoutAssetsSpecSlotCount SlotCounts[] =
		{
			{ TEXT("SM_SKKBScoutHull"), 4 },
			{ TEXT("SM_SKKBScoutWingLeft"), 1 },
			{ TEXT("SM_SKKBScoutWingRight"), 1 },
			{ TEXT("SM_SKKBScoutDishBase"), 1 },
			{ TEXT("SM_SKKBScoutDish"), 2 },
		};
		for (const FSKKBScoutAssetsSpecSlotCount& Row : SlotCounts)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Row.Mesh);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the Task 1 import script)"), Row.Mesh), Mesh))
			{
				continue;
			}
			const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
			TestEqual(*FString::Printf(TEXT("%s's material slots"), Row.Mesh), Slots.Num(), Row.Count);
			if (Slots.Num() > 0)
			{
				TestEqual(*FString::Printf(TEXT("%s's slot 0 is M_SKKBPolyforkVertexColor"), Row.Mesh),
					SKKBScoutAssetsSpecPath(Slots[0].MaterialInterface.Get()), SKKBScoutAssetsSpecPath(VertexColor));
			}
			for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
			{
				UMaterialInterface* SlotMaterial = Slots[SlotIndex].MaterialInterface.Get();
				TestTrue(*FString::Printf(TEXT("%s's slot %d (%s) is used with Nanite"),
					Row.Mesh, SlotIndex, *SKKBScoutAssetsSpecPath(SlotMaterial)),
					SKKBScoutAssetsSpecUsesNanite(SlotMaterial));
			}
		}

		/** A glow slot: the mesh and slot name the import must keep, the instance that must fill it, and its colour. */
		struct FSKKBScoutAssetsSpecGlowSlot
		{
			const TCHAR* Mesh;
			const TCHAR* Slot;
			const TCHAR* Instance;
			uint8 Red;
			uint8 Green;
			uint8 Blue;
		};
		const FSKKBScoutAssetsSpecGlowSlot GlowSlots[] =
		{
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_Thruster"), TEXT("MI_SKKBScoutThruster"), 0xff, 0xb8, 0x4a },
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_NoseLens"), TEXT("MI_SKKBScoutNoseLens"), 0xbf, 0xf4, 0xff },
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_CanopyGlass"), TEXT("MI_SKKBScoutCanopy"), 0x7f, 0xf0, 0xff },
			{ TEXT("SM_SKKBScoutDish"), TEXT("M_FeedBall"), TEXT("MI_SKKBScoutFeedBall"), 0xff, 0x4d, 0x4d },
		};
		for (const FSKKBScoutAssetsSpecGlowSlot& Row : GlowSlots)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Row.Mesh);
			UMaterialInstanceConstant* Instance = Cast<UMaterialInstanceConstant>(
				SKKBScoutAssetsSpecLoadMaterial(Row.Instance));
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the Task 1 import script)"), Row.Instance), Instance))
			{
				continue;
			}
			if (TestNotNull(*FString::Printf(TEXT("%s (run the Task 1 import script)"), Row.Mesh), Mesh))
			{
				const FStaticMaterial* Found = nullptr;
				for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
				{
					if (Slot.MaterialSlotName == FName(Row.Slot))
					{
						Found = &Slot;
						break;
					}
				}
				if (TestNotNull(*FString::Printf(TEXT("%s's %s slot"), Row.Mesh, Row.Slot), Found))
				{
					TestEqual(*FString::Printf(TEXT("%s's %s slot uses %s"), Row.Mesh, Row.Slot, Row.Instance),
						SKKBScoutAssetsSpecPath(Found->MaterialInterface.Get()), SKKBScoutAssetsSpecPath(Instance));
				}
			}
			TestEqual(*FString::Printf(TEXT("%s's parent"), Row.Instance),
				SKKBScoutAssetsSpecPath(Instance->Parent.Get()), SKKBScoutAssetsSpecPath(Glow));
			const FLinearColor ExpectedColor = FLinearColor::FromSRGBColor(FColor(Row.Red, Row.Green, Row.Blue, 255));
			FLinearColor ActualColor = FLinearColor(ForceInit);
			bool bFoundColor = false;
			for (const FVectorParameterValue& Parameter : Instance->VectorParameterValues)
			{
				if (Parameter.ParameterInfo.Name == FName(TEXT("Color")))
				{
					ActualColor = Parameter.ParameterValue;
					bFoundColor = true;
					break;
				}
			}
			TestTrue(*FString::Printf(TEXT("%s overrides Color with %s, expected %s"), Row.Instance,
				*ActualColor.ToString(), *ExpectedColor.ToString()),
				bFoundColor && ActualColor.Equals(ExpectedColor, 0.01f));
		}
	});

	It("keeps the parts out of collision", [this]()
	{
		for (const FSKKBScoutAssetsSpecMesh& Expected : GSKKBScoutAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the Task 1 import script)"), Expected.Name), Mesh))
			{
				continue;
			}
			const UBodySetup* BodySetup = Mesh->GetBodySetup();
			const int32 Elements = BodySetup ? BodySetup->AggGeom.GetElementCount() : 0;
			TestEqual(*FString::Printf(TEXT("%s's simple collision elements"), Expected.Name), Elements, 0);
		}
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS

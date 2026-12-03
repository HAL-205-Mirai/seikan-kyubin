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

	/** The scout meshes, with the bounds Tools/Ship/SplitScoutGlb.py prints for the part glbs (within 1 cm). */
	const FSKKBScoutAssetsSpecMesh GSKKBScoutAssetsSpecMeshes[] =
	{
		{ TEXT("SM_SKKBScoutHull"), FVector(-157.7, -496.0, 0.0), FVector(154.1, 543.0, 435.6) },
		{ TEXT("SM_SKKBScoutWingLeft"), FVector(-59.9, -177.7, -52.3), FVector(598.5, 112.8, 11.2) },
		{ TEXT("SM_SKKBScoutWingRight"), FVector(-598.5, -177.7, -52.3), FVector(59.9, 112.8, 11.2) },
		{ TEXT("SM_SKKBScoutDishBase"), FVector(-46.0, -46.0, 0.0), FVector(46.0, 46.0, 65.0) },
		{ TEXT("SM_SKKBScoutDish"), FVector(-103.0, -70.3, -36.0), FVector(103.0, 104.4, 114.1) },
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
		return Material ? Material->GetMaterial() : nullptr;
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
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Expected.Name), Mesh))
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
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Row.Mesh), Mesh))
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

	It("uses the surface instances and the glow instances", [this]()
	{
		UMaterialInterface* Surface = SKKBScoutAssetsSpecLoadMaterial(TEXT("M_SKKBScoutSurface"));
		UMaterialInterface* Glow = SKKBScoutAssetsSpecLoadMaterial(TEXT("M_SKKBShipGlow"));
		if (!TestNotNull(TEXT("M_SKKBScoutSurface"), Surface)
			|| !TestNotNull(TEXT("M_SKKBShipGlow (run the scout import, #51)"), Glow))
		{
			return;
		}

		// The five scout meshes are imported as Nanite: without bUsedWithNanite on the parent materials, PIE logs
		// "missing bUsedWithNanite=True" and the game draws the default material. The instances inherit the flag.
		TestTrue(TEXT("M_SKKBScoutSurface is used with Nanite"), SKKBScoutAssetsSpecUsesNanite(Surface));
		TestTrue(TEXT("M_SKKBShipGlow is used with Nanite"), SKKBScoutAssetsSpecUsesNanite(Glow));

		// The interface the runtime writes: both parents expose Color (the instances' colours) and the scalar
		// Intensity (the tuning's brightness written over the preview). A rebuild that dropped either parameter
		// would leave every other test green while the glow died.
		for (UMaterialInterface* GlowWritten : { Surface, Glow })
		{
			if (UMaterial* Parent = Cast<UMaterial>(GlowWritten))
			{
				TArray<FMaterialParameterInfo> ScalarInfo;
				TArray<FGuid> ScalarIds;
				Parent->GetAllScalarParameterInfo(ScalarInfo, ScalarIds);
				TestTrue(*FString::Printf(TEXT("%s exposes the scalar Intensity"), *Parent->GetName()),
					ScalarInfo.ContainsByPredicate(
						[](const FMaterialParameterInfo& Info) { return Info.Name == FName(TEXT("Intensity")); }));

				TArray<FMaterialParameterInfo> VectorInfo;
				TArray<FGuid> VectorIds;
				Parent->GetAllVectorParameterInfo(VectorInfo, VectorIds);
				TestTrue(*FString::Printf(TEXT("%s exposes the vector Color"), *Parent->GetName()),
					VectorInfo.ContainsByPredicate(
						[](const FMaterialParameterInfo& Info) { return Info.Name == FName(TEXT("Color")); }));
			}
		}

		/** A mesh's slot count. */
		struct FSKKBScoutAssetsSpecSlotCount
		{
			const TCHAR* Mesh;
			int32 Count;
		};
		const FSKKBScoutAssetsSpecSlotCount SlotCounts[] =
		{
			{ TEXT("SM_SKKBScoutHull"), 9 },
			{ TEXT("SM_SKKBScoutWingLeft"), 3 },
			{ TEXT("SM_SKKBScoutWingRight"), 3 },
			{ TEXT("SM_SKKBScoutDishBase"), 1 },
			{ TEXT("SM_SKKBScoutDish"), 4 },
		};
		/** A non-glow slot name, the surface instance every mesh uses for it, and that instance's parent. The model
		 *  carries no colour: each slot's colour is its own instance's Tint, and a child keeps its parent's surface values. */
		struct FSKKBScoutAssetsSpecSurfaceSlot
		{
			const TCHAR* Slot;
			const TCHAR* Instance;
			const TCHAR* Parent;
		};
		const FSKKBScoutAssetsSpecSurfaceSlot SurfaceSlots[] =
		{
			{ TEXT("M_Hull"), TEXT("MI_SKKBScoutHull"), TEXT("M_SKKBScoutSurface") },
			{ TEXT("M_HullShade"), TEXT("MI_SKKBScoutHullShade"), TEXT("MI_SKKBScoutHull") },
			{ TEXT("M_Engine"), TEXT("MI_SKKBScoutMetal"), TEXT("M_SKKBScoutSurface") },
			{ TEXT("M_Vent"), TEXT("MI_SKKBScoutVent"), TEXT("MI_SKKBScoutMetal") },
			{ TEXT("M_Panel"), TEXT("MI_SKKBScoutPlastic"), TEXT("M_SKKBScoutSurface") },
			{ TEXT("M_Dish"), TEXT("MI_SKKBScoutDish"), TEXT("MI_SKKBScoutPlastic") },
			{ TEXT("M_Accent"), TEXT("MI_SKKBScoutAccent"), TEXT("MI_SKKBScoutPlastic") },
		};
		for (const FSKKBScoutAssetsSpecSlotCount& Row : SlotCounts)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Row.Mesh);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Row.Mesh), Mesh))
			{
				continue;
			}
			const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
			TestEqual(*FString::Printf(TEXT("%s's material slots"), Row.Mesh), Slots.Num(), Row.Count);
			for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
			{
				UMaterialInterface* SlotMaterial = Slots[SlotIndex].MaterialInterface.Get();
				TestTrue(*FString::Printf(TEXT("%s's slot %d (%s) is used with Nanite"),
					Row.Mesh, SlotIndex, *SKKBScoutAssetsSpecPath(SlotMaterial)),
					SKKBScoutAssetsSpecUsesNanite(SlotMaterial));
				for (const FSKKBScoutAssetsSpecSurfaceSlot& SurfaceSlot : SurfaceSlots)
				{
					if (Slots[SlotIndex].MaterialSlotName != FName(SurfaceSlot.Slot))
					{
						continue;
					}
					UMaterialInstanceConstant* Instance = Cast<UMaterialInstanceConstant>(
						SKKBScoutAssetsSpecLoadMaterial(SurfaceSlot.Instance));
					if (TestNotNull(SurfaceSlot.Instance, Instance))
					{
						TestEqual(*FString::Printf(TEXT("%s's %s slot"), Row.Mesh, SurfaceSlot.Slot),
							SKKBScoutAssetsSpecPath(SlotMaterial), SKKBScoutAssetsSpecPath(Instance));
						TestEqual(*FString::Printf(TEXT("%s's parent"), SurfaceSlot.Instance),
							SKKBScoutAssetsSpecPath(Instance->Parent.Get()),
							SKKBScoutAssetsSpecPath(SKKBScoutAssetsSpecLoadMaterial(SurfaceSlot.Parent)));
						TestTrue(*FString::Printf(TEXT("%s sets its own Tint"), SurfaceSlot.Instance),
							Instance->VectorParameterValues.ContainsByPredicate([](const FVectorParameterValue& Value)
								{ return Value.ParameterInfo.Name == FName(TEXT("Tint")); }));
					}
				}
			}
		}

		/** A glow slot: the mesh and slot name the import must keep, the instance that must fill it and its parent,
		 *  its colour and the instance's own preview Intensity (the tuning's start values replace it in play). */
		struct FSKKBScoutAssetsSpecGlowSlot
		{
			const TCHAR* Mesh;
			const TCHAR* Slot;
			const TCHAR* Instance;
			UMaterialInterface* Parent;
			uint8 Red;
			uint8 Green;
			uint8 Blue;
			float PreviewIntensity;
		};
		const FSKKBScoutAssetsSpecGlowSlot GlowSlots[] =
		{
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_Thruster"), TEXT("MI_SKKBScoutThruster"), Glow, 0xff, 0xb8, 0x4a, 2.f },
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_NoseLens"), TEXT("MI_SKKBScoutNoseLens"), Glow, 0xbf, 0xf4, 0xff, 2.f },
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_CanopyGlass"), TEXT("MI_SKKBScoutCanopy"), Surface, 0x7f, 0x8d, 0xe5, 1.f },
			{ TEXT("SM_SKKBScoutDish"), TEXT("M_FeedBall"), TEXT("MI_SKKBScoutFeedBall"), Glow, 0xff, 0x4d, 0x4d, 2.f },
		};
		for (const FSKKBScoutAssetsSpecGlowSlot& Row : GlowSlots)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Row.Mesh);
			UMaterialInstanceConstant* Instance = Cast<UMaterialInstanceConstant>(
				SKKBScoutAssetsSpecLoadMaterial(Row.Instance));
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Row.Instance), Instance))
			{
				continue;
			}
			if (TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Row.Mesh), Mesh))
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
				SKKBScoutAssetsSpecPath(Instance->Parent.Get()), SKKBScoutAssetsSpecPath(Row.Parent));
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

			// The instance's own preview Intensity (K2_GetScalarParameterValue is not exported to game modules).
			float ActualIntensity = 0.f;
			bool bFoundIntensity = false;
			for (const FScalarParameterValue& Parameter : Instance->ScalarParameterValues)
			{
				if (Parameter.ParameterInfo.Name == FName(TEXT("Intensity")))
				{
					ActualIntensity = Parameter.ParameterValue;
					bFoundIntensity = true;
					break;
				}
			}
			TestTrue(*FString::Printf(TEXT("%s overrides Intensity with %g, expected %g"), Row.Instance,
				ActualIntensity, Row.PreviewIntensity),
				bFoundIntensity && FMath::IsNearlyEqual(ActualIntensity, Row.PreviewIntensity, 1e-4f));
		}
	});

	It("keeps the parts out of collision", [this]()
	{
		for (const FSKKBScoutAssetsSpecMesh& Expected : GSKKBScoutAssetsSpecMeshes)
		{
			UStaticMesh* Mesh = SKKBScoutAssetsSpecLoadMesh(Expected.Name);
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Expected.Name), Mesh))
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

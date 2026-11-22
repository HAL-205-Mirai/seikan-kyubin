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

	/** The scout meshes, with the bounds decoded from the source glbs (within 1 cm). */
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

	It("uses the vertex colour material and the glow instances", [this]()
	{
		const TCHAR* VertexColorName = TEXT("M_SKKBPolyforkVertexColor");
		const TCHAR* GlowName = TEXT("M_SKKBShipGlow");
		UMaterialInterface* VertexColor = SKKBScoutAssetsSpecLoadMaterial(VertexColorName);
		UMaterialInterface* Glow = SKKBScoutAssetsSpecLoadMaterial(GlowName);
		if (!TestNotNull(TEXT("M_SKKBPolyforkVertexColor (run the scout import, #51)"), VertexColor)
			|| !TestNotNull(TEXT("M_SKKBShipGlow (run the scout import, #51)"), Glow))
		{
			return;
		}

		// The five scout meshes are imported as Nanite: without bUsedWithNanite on the parent materials, PIE logs
		// "missing bUsedWithNanite=True" and the game draws the default material instead of the vertex colours
		// and the glow. The instances inherit the flag from M_SKKBShipGlow.
		TestTrue(TEXT("M_SKKBPolyforkVertexColor is used with Nanite"), SKKBScoutAssetsSpecUsesNanite(VertexColor));
		TestTrue(TEXT("M_SKKBShipGlow is used with Nanite"), SKKBScoutAssetsSpecUsesNanite(Glow));

		// The interface the runtime writes: the parent exposes Color (the instances' colours) and the scalar
		// Intensity (the tuning's brightness written over the preview), and its emissive is Color x Intensity.
		// A rebuild that dropped either parameter would leave every other test green while the glow died.
		if (UMaterial* GlowParent = Cast<UMaterial>(Glow))
		{
			TArray<FMaterialParameterInfo> ScalarInfo;
			TArray<FGuid> ScalarIds;
			GlowParent->GetAllScalarParameterInfo(ScalarInfo, ScalarIds);
			TestTrue(TEXT("M_SKKBShipGlow exposes the scalar Intensity"), ScalarInfo.ContainsByPredicate(
				[](const FMaterialParameterInfo& Info) { return Info.Name == FName(TEXT("Intensity")); }));

			TArray<FMaterialParameterInfo> VectorInfo;
			TArray<FGuid> VectorIds;
			GlowParent->GetAllVectorParameterInfo(VectorInfo, VectorIds);
			TestTrue(TEXT("M_SKKBShipGlow exposes the vector Color"), VectorInfo.ContainsByPredicate(
				[](const FMaterialParameterInfo& Info) { return Info.Name == FName(TEXT("Color")); }));

			// The exhaust's burner colour (#74): only the thruster's instance sets it, and the graph never
			// reads it, so a white default leaves the other slots as they were.
			TestTrue(TEXT("M_SKKBShipGlow exposes the vector BurnerColor"), VectorInfo.ContainsByPredicate(
				[](const FMaterialParameterInfo& Info) { return Info.Name == FName(TEXT("BurnerColor")); }));
			FLinearColor BurnerDefault(ForceInit);
			TestTrue(TEXT("M_SKKBShipGlow has a BurnerColor default"), GlowParent->GetVectorParameterDefaultValue(
				FHashedMaterialParameterInfo(FName(TEXT("BurnerColor"))), BurnerDefault));
			TestTrue(*FString::Printf(TEXT("M_SKKBShipGlow's BurnerColor defaults to white: %s"),
				*BurnerDefault.ToString()), BurnerDefault.Equals(FLinearColor::White, 1e-4f));
		}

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
			if (!TestNotNull(*FString::Printf(TEXT("%s (run the scout import, #51)"), Row.Mesh), Mesh))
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

		/** A glow slot: the mesh and slot name the import must keep, the instance that must fill it, its linear
		 *  colour, the instance's own preview Intensity (the tuning's start values replace it in play), and its
		 *  BurnerColor override, if it has one (only the thruster's; the others never set it). */
		struct FSKKBScoutAssetsSpecGlowSlot
		{
			const TCHAR* Mesh;
			const TCHAR* Slot;
			const TCHAR* Instance;
			FLinearColor Color;
			float PreviewIntensity;
			bool bHasBurnerColor;
			FLinearColor BurnerColor;
		};
		// The exhaust's cyan and violet (linear, #74).
		// The other three are the design's sRGB colours (#51).
		const FLinearColor ThrusterCyan(0.25f, 0.75f, 1.f, 1.f);
		const FLinearColor ThrusterViolet(0.45f, 0.15f, 1.f, 1.f);
		const FSKKBScoutAssetsSpecGlowSlot GlowSlots[] =
		{
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_Thruster"), TEXT("MI_SKKBScoutThruster"), ThrusterCyan, 2.f,
				true, ThrusterViolet },
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_NoseLens"), TEXT("MI_SKKBScoutNoseLens"),
				FLinearColor::FromSRGBColor(FColor(0xbf, 0xf4, 0xff, 255)), 2.f, false, FLinearColor::White },
			{ TEXT("SM_SKKBScoutHull"), TEXT("M_CanopyGlass"), TEXT("MI_SKKBScoutCanopy"),
				FLinearColor::FromSRGBColor(FColor(0x7f, 0xf0, 0xff, 255)), 1.f, false, FLinearColor::White },
			{ TEXT("SM_SKKBScoutDish"), TEXT("M_FeedBall"), TEXT("MI_SKKBScoutFeedBall"),
				FLinearColor::FromSRGBColor(FColor(0xff, 0x4d, 0x4d, 255)), 2.f, false, FLinearColor::White },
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
				SKKBScoutAssetsSpecPath(Instance->Parent.Get()), SKKBScoutAssetsSpecPath(Glow));
			const FLinearColor ExpectedColor = Row.Color;
			FLinearColor ActualColor = FLinearColor(ForceInit);
			bool bFoundColor = false;
			FLinearColor ActualBurnerColor = FLinearColor(ForceInit);
			bool bFoundBurnerColor = false;
			for (const FVectorParameterValue& Parameter : Instance->VectorParameterValues)
			{
				if (Parameter.ParameterInfo.Name == FName(TEXT("Color")))
				{
					ActualColor = Parameter.ParameterValue;
					bFoundColor = true;
				}
				else if (Parameter.ParameterInfo.Name == FName(TEXT("BurnerColor")))
				{
					ActualBurnerColor = Parameter.ParameterValue;
					bFoundBurnerColor = true;
				}
			}
			TestTrue(*FString::Printf(TEXT("%s overrides Color with %s, expected %s"), Row.Instance,
				*ActualColor.ToString(), *ExpectedColor.ToString()),
				bFoundColor && ActualColor.Equals(ExpectedColor, 0.01f));
			if (Row.bHasBurnerColor)
			{
				TestTrue(*FString::Printf(TEXT("%s overrides BurnerColor with %s, expected %s"), Row.Instance,
					*ActualBurnerColor.ToString(), *Row.BurnerColor.ToString()),
					bFoundBurnerColor && ActualBurnerColor.Equals(Row.BurnerColor, 0.001f));
			}
			else
			{
				TestFalse(*FString::Printf(TEXT("%s leaves BurnerColor to the parent"), Row.Instance),
					bFoundBurnerColor);
			}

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

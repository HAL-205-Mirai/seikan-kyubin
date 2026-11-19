#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Containers/ArrayView.h"
#include "Ship/SKKBShipTuning.h"
#include "SKKBShipGlowComponent.generated.h"

class ASKKBShipPawn;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
enum class ESKKBShipPart : uint8;

/**
 * FSlot holds a USKKBShipTuning member pointer, and MSVC sizes a pointer-to-member by whether the class is complete
 * where the type is formed. Keeping the tuning header included here gives the slot table one layout in every
 * translation unit; this guard fails to compile if the include is ever dropped (sizeof needs the complete class).
 */
static_assert(sizeof(USKKBShipTuning) > 0, "SKKBShipGlowComponent.h must include Ship/SKKBShipTuning.h");

/** The scout model's glow slots and the material parameter that lights them. */
namespace SKKBShipGlow
{
	/** The scalar each glow material instance reads: its brightness, multiplied with the colour's authored value. */
	inline const FName IntensityParam(TEXT("Intensity"));

	/** One glow slot: the part whose mesh carries it, the slot's name and the tuning field that sets its intensity. */
	struct FSlot
	{
		ESKKBShipPart Part;
		FName SlotName;
		float USKKBShipTuning::* Intensity;
	};

	/**
	 * The scout's four glow slots: the hull's thruster, nose lens and canopy glass, and the radar dish's feed ball.
	 * The order is the hull's three, then the dish's; a mesh that lacks a slot is skipped.
	 */
	SEIKANKYUBIN_API TConstArrayView<FSlot> GetSlots();
}

/** One dynamic material instance the glow component made: where it is installed and what it was made from. */
USTRUCT()
struct FSKKBShipGlowRecord
{
	GENERATED_BODY()

	/** The part component the instance is installed on. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Component;

	/** The mesh it was made for. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> Mesh;

	/** The instance itself. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;

	/** The mesh material it was made from; a different material on the slot makes the instance stale. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> SourceMaterial;

	/** The glow slot's name, which finds the instance again. */
	FName SlotName;

	/** The material slot's index on Mesh. */
	int32 SlotIndex = INDEX_NONE;
};

/**
 * Keeps a dynamic material instance on each of the scout model's glow slots (the hull's thruster, nose lens and
 * canopy, the radar dish's feed ball) and writes the tuning's Intensity into them, so the colours come from the
 * material instances and the intensities from the ship's tuning asset.
 *
 * The ship calls ApplyGlow after the tuning is written onto the parts (ApplyShipTuning), so construction, BeginPlay
 * and every tuning edit reach it in a game world. A mesh change - another model, a part added or removed - makes the
 * component rebuild that part's instances from the new mesh's own slot materials and keeps any material override it
 * did not make. It has no tick of its own.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBShipGlowComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Instance only: returns at once on a template (the CDO, an archetype, a CDO's subobject) and at once outside a
	 * game world, both before any material call. The instances live in the serialized OverrideMaterials and
	 * construction also runs in the editor, so an actor placed in an editor map must not save them; the editor
	 * viewport shows the material instances' own preview Intensity instead.
	 *
	 * Each instance this component owns is recorded with its component, mesh, slot index and source material
	 * (the mesh's material on that slot). A record stays while all four still match and the component still uses
	 * that instance on that index; then only its Intensity is written. Otherwise that part is rebuilt: the overrides
	 * it does not own are read (never written directly - MeshComponent.h warns of GC and render-thread races),
	 * kept, and set back where the new mesh still has their index after EmptyOverrideMaterials, which is runtime-safe
	 * and shrinks the array (SetMaterial(i, nullptr) does not, and a longer array than the mesh trips the renderer's
	 * extra-materials check). Every glow slot the new mesh has then gets an instance made from the slot's own mesh
	 * material - CreateDynamicMaterialInstance(Index, SourceMaterial), never the one-argument form, which returns the
	 * instance already installed there. Ship parts use no per-slot overlay materials, which EmptyOverrideMaterials
	 * also clears; that is accepted. Do not use CleanUpOverrideMaterials, which is editor-only. A slot a mesh lacks
	 * is skipped silently.
	 */
	void ApplyGlow();

	/** The MID this component installed on that glow slot, or null. */
	UMaterialInstanceDynamic* GetGlowMaterial(FName SlotName) const;

private:
	/**
	 * Applies one part's glow slots: rebuilds its instances when one is stale or missing, then writes every
	 * instance's Intensity from Numbers.
	 */
	void ApplyToPart(const ASKKBShipPawn& Ship, const USKKBShipTuning& Numbers, UStaticMeshComponent& Component);

	/** Replaces this component's instances on Component, keeping the overrides it did not make. */
	void RebuildPart(const ASKKBShipPawn& Ship, UStaticMeshComponent& Component);

	/** The record for this component's instance on the slot, or null. */
	const FSKKBShipGlowRecord* FindRecord(const UStaticMeshComponent& Component, FName SlotName) const;

	/** True when this component made Material for Component. */
	bool IsOwnedMaterial(const UStaticMeshComponent& Component, const UMaterialInterface* Material) const;

	/** Forgets the instances this component had on Component. */
	void DropRecords(const UStaticMeshComponent& Component);

	/** The instances this component made, one per lit glow slot. */
	UPROPERTY(Transient)
	TArray<FSKKBShipGlowRecord> Records;
};

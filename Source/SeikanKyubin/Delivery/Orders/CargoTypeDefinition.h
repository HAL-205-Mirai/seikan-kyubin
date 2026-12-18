#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "CargoTypeDefinition.generated.h"

class AActor;
class UCargoRule;
class UCargoShotMotion;
class UCarriedCargoEffect;
class UCarriedCargoMotion;
class UDeliverySiteLook;
class UMaterialInterface;
class USlowMotionPreset;
class USpinHandoverMotion;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;

USTRUCT(BlueprintType)
struct FCarriedCargoLook
{
	GENERATED_BODY()

	/** Mesh attached above the ship while the cargo is carried; empty attaches nothing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UStaticMesh> Mesh;
	/** Replaces every material slot of Mesh; empty keeps the mesh's own materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") TSoftObjectPtr<UMaterialInterface> Material;
	/** Location relative to the ship's visual root, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector RelativeOffset = FVector(0.0, 0.0, 200.0);
	/** Scale of Mesh relative to the ship's visual root. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look") FVector Scale = FVector::OneVector;

	/** What the carried cargo shows beyond its mesh; each carried item runs its own copy. Empty shows none. */
	UPROPERTY(EditAnywhere, Instanced, Category="Look") TObjectPtr<UCarriedCargoEffect> Effect;

	/** A component of Owner with Mesh and Material and no collision, not registered; null without a mesh. */
	UStaticMeshComponent* NewMeshComponent(AActor& Owner) const;

	/** Destroys every component attached below Mesh, then Mesh; does nothing for an invalid Mesh. */
	static void DestroyMeshComponent(UStaticMeshComponent* Mesh);
};

/** One kind of cargo an order can carry: its identity and how it looks on the ship. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UCargoTypeDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The name the player reads, e.g. 冷凍便 or 普通便; empty shows the delivery without a cargo name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FText DisplayName;
	/** Identifies the cargo type in facts and rules, e.g. Cargo.Type.Normal. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo", meta=(Categories="Cargo.Type")) FGameplayTag TypeId;
	/** The cargo hold slot this cargo takes, e.g. Cargo.Slot.Special; a ship without that slot cannot pick it up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo", meta=(Categories="Cargo.Slot")) FGameplayTag SlotTag;
	/** Off: no order carries this cargo until a planet's reward unlocks it in the round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") bool bUnlockedAtStart = false;
	/** Off: no order of this cargo asks for a shooting gate delivery. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Delivery") bool bAllowsShootingGate = true;
	/** The cargo's icon on the ORDER ticket; empty shows no icon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud") TObjectPtr<UTexture2D> HudIcon;
	/** The cargo's colour on the MISSION bar's fill; the default is the ice blue #35C3EA. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Hud", meta=(sRGB="true")) FLinearColor HudColour = FLinearColor::FromSRGBColor(FColor(0x35, 0xC3, 0xEA));
	/** The look of the cargo while it is carried. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cargo") FCarriedCargoLook Look;
	/** How the carried cargo floats above the ship and follows it late; empty fixes it to the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UCarriedCargoMotion> CarryMotion;
	/** Slow motion when the player's ship picks this cargo up; empty plays none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<USlowMotionPreset> PickupSlowMotion;
	/** Slow motion when the player's ship delivers this cargo; empty plays none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<USlowMotionPreset> DeliverySlowMotion;
	/** Ship spin and cargo travel when the player's ship picks this cargo up; empty plays none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<USpinHandoverMotion> PickupMotion;
	/** Ship spin and cargo travel when the player's ship delivers this cargo; empty plays none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<USpinHandoverMotion> DeliveryMotion;
	/** How the cargo flies to its planet when a shooting gate launches it; empty lands it at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UCargoShotMotion> ShotMotion;
	/** Slow motion when a shooting gate launches this cargo from the player's ship; empty plays none. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<USlowMotionPreset> LaunchSlowMotion;
	/** The shell around this cargo's pickup and drop-off sites; empty draws the debug sphere instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Presentation") TObjectPtr<UDeliverySiteLook> SiteLook;
	/** The requirement every order of this cargo puts on its carrier, copied per order; empty is cargo without one (普通便). */
	UPROPERTY(EditAnywhere, Instanced, Category="Rule") TObjectPtr<UCargoRule> RuleTemplate;
	/** Multiplies the delivery's base points: the reward for carrying this cargo's rule. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Score", meta=(ClampMin=0)) float DeliveryScoreScale = 1.f;
};

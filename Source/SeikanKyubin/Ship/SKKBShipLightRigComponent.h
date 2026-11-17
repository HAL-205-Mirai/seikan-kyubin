#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/SKKBShipLightRig.h"
#include "SKKBShipLightRigComponent.generated.h"

class AStar;
class UCameraComponent;
class UDirectionalLightComponent;
class UPrimitiveComponent;
class USKKBShipLightRigSettings;

/**
 * The ship's key, fill and rim: three directional lights on lighting channel 1, which only the ship's model is on. The
 * rules are in FSKKBShipLightRig and the numbers in Settings, read every frame so an edit shows at once in play. It
 * builds its lights at BeginPlay, so a Blueprint of the ship needs no resave; they exist in play only.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBShipLightRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBShipLightRigComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Null builds no lights. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ship|Lighting")
	TObjectPtr<USKKBShipLightRigSettings> Settings;

	/** Null before BeginPlay, or without Settings. */
	UDirectionalLightComponent* GetKeyLight() const { return KeyLight; }
	UDirectionalLightComponent* GetFillLight() const { return FillLight; }
	UDirectionalLightComponent* GetRimLight() const { return RimLight; }

	/** Hands one step to the lights. */
	void ApplyFrame(const FSKKBShipLightRigFrame& Frame);

private:
	UDirectionalLightComponent* MakeLight(FName Name, bool bCastShadows);
	FSKKBShipLightRigInput GatherInput(float DeltaTime) const;

#if !UE_BUILD_SHIPPING
	/** skkb.Light.Solo: hides the other rig lights, and takes the model off the stars' channel 0 for a rig light alone. */
	void ApplySolo();

	/** skkb.Light.Debug: two lines on screen. */
	void DrawDebugText(const FSKKBShipLightRigFrame& Frame) const;
#endif

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> KeyLight;

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> FillLight;

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> RimLight;

	/** The fill and the rim turn with it. */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	/** The ship's hull and its parts, which skkb.Light.Solo takes off channel 0. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> ModelParts;

	/** Every star in the world at BeginPlay, with the index of its system in Systems. */
	TArray<TPair<TWeakObjectPtr<AStar>, int32>> Stars;

	/** The stars' owners: stars of one owner are one system. */
	TArray<TWeakObjectPtr<const AActor>> Systems;

	FSKKBShipLightRig Rig;
};

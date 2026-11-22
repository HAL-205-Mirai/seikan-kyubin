#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/SKKBExhaustFx.h"
#include "SKKBExhaustFxComponent.generated.h"

class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraComponent;
class UNiagaraSystem;
class USceneComponent;
class USKKBShipTuning;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * The engine exhaust (#74): steps FSKKBExhaustFx every tick and hands the frame it makes to five places - the
 * nozzle's glow material instance, the nozzle's halo (a camera-facing glow sprite), the heat haze system (soft
 * distortion sprites), the mote system and the plume (a long beam mesh and a wider, dimmer outer glow on the same
 * mesh). The halo, the haze, the motes and the plume are built at BeginPlay on the ship's ExhaustNozzle attach point;
 * the haze, the motes and the plume are turned 180 degrees so their +X points out of the nozzle. Nothing needs to be
 * placed in a Blueprint.
 *
 * Only the plume's three assets (its mesh and its two material instances) are loaded at BeginPlay from their paths.
 * An asset a class constructor loads is rooted for the editor's lifetime, and rebuilding it from an editor script then
 * fails (UE 5.7 asserts !IsRooted() in DeleteAllMaterialExpressions), so the plume's asset tools stay rerunnable. The
 * haze system, the motes system and the halo material are still loaded in the constructor: their asset tools must edit
 * them in place, or run in an editor that has not loaded this class.
 *
 * The nozzle MID is found through the ship's glow component every frame, never cached: ApplyGlow rewrites it and a
 * model change rebuilds it. Its colour runs from its parent's Color to the parent's BurnerColor with the nozzle's
 * burner level, and the halo takes the same colour. A missing glow slot is skipped silently (the exhaust can light
 * nothing there); a missing exhaust asset or attach point is skipped with one warning for the component's lifetime.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBExhaustFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBExhaustFxComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** One step of the rule, then the frame it made onto the layers. */
	void StepExhaust(const FSKKBExhaustInput& In, const FVector& ShipVelocityCmS);

	/**
	 * Writes one frame: the haze's and the motes' user parameters, the nozzle's and the halo's brightness and colour,
	 * and the plume's size, brightness and burner (hidden at a length of 0).
	 */
	void ApplyFrame(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Numbers, const FVector& ShipVelocityCmS);

	/**
	 * Every level to 0: the haze and the motes dark with their live particles gone, the plume hidden, the nozzle at its
	 * idle glow.
	 */
	void ResetExhaust();

	/**
	 * Puts the last frame's levels back on the layers with the numbers they fly now. The glow component rewrites the
	 * nozzle instance whenever ApplyShipTuning runs, so the pawn calls this right after: the nozzle keeps the exhaust's
	 * brightness and colour, even in a paused world where no tick follows. A part BeginPlay has not built is skipped.
	 */
	void ReapplyFrame();

	/** The thrust level of the motes and the haze the last step left, 0..1. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	float GetThrustLevel() const;

	/** The burner level of the motes and the haze the last step left, 0..1. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	float GetBurnerLevel() const;

	/** The plume's own thrust level the last step left, 0..1: it falls over ExhaustPlumeFallS. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	float GetPlumeThrustLevel() const;

	/** The plume's own burner level the last step left, 0..1; also the plume's Burner. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	float GetPlumeBurnerLevel() const;

	/** The nozzle's halo, a camera-facing glow sprite; null before BeginPlay, or without its material. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	UMaterialBillboardComponent* GetHalo() const;

	/** The heat haze's system; null before BeginPlay, or without its system. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	UNiagaraComponent* GetHaze() const;

	/** The mote system; null before BeginPlay, or without its system. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	UNiagaraComponent* GetMotes() const;

	/** The plume's beam; null before BeginPlay, or without its mesh or material instance. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	UStaticMeshComponent* GetPlume() const;

	/** The plume's outer glow; null before BeginPlay, or without its mesh or material instance. */
	UFUNCTION(BlueprintPure, Category = "Ship|Exhaust")
	UStaticMeshComponent* GetPlumeGlow() const;

	/**
	 * The motes alive in the system instance right now, for probes and debugging; 0 without an instance (a
	 * -nullrhi test) and in shipping. Declared unconditionally because UHT rejects a UFUNCTION inside an
	 * engine-version #if; the body is empty in shipping.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ship|Exhaust", meta = (DevelopmentOnly))
	int32 GetMoteCount() const;

	/** The haze sprites alive in the system instance right now, for probes and debugging; 0 when GetMoteCount is. */
	UFUNCTION(BlueprintCallable, Category = "Ship|Exhaust", meta = (DevelopmentOnly))
	int32 GetHazeCount() const;

#if WITH_DEV_AUTOMATION_TESTS
	/** Replaces the default systems, halo material and plume assets (null = missing); call before BeginPlay. */
	void SetAssetsForTest(UNiagaraSystem* Haze, UNiagaraSystem* Motes, UMaterialInterface* HaloMaterial,
		UStaticMesh* PlumeMeshAsset, UMaterialInterface* PlumeMaterialSource, UMaterialInterface* PlumeGlowMaterialSource);
#endif

private:
	/** This component's name plus Suffix: one part's name on its owner. */
	FName MakePartName(const TCHAR* Suffix) const;

	/** Builds one Niagara part on the nozzle, turned 180 degrees out of it; it starts inactive. */
	UNiagaraComponent* MakeEffect(USceneComponent* Nozzle, const TCHAR* Suffix, UNiagaraSystem* System);

	/** Builds the halo sprite on the nozzle with a dynamic instance of Material, DiameterM across. */
	UMaterialBillboardComponent* MakeHalo(USceneComponent* Nozzle, UMaterialInterface* Material, float DiameterM);

	/**
	 * Builds one plume mesh part on the nozzle, turned 180 degrees out of it, visual only and hidden, drawing Mesh with
	 * a dynamic instance of Material in OutMid.
	 */
	UStaticMeshComponent* MakePlumePart(USceneComponent* Nozzle, const TCHAR* Suffix, UStaticMesh* Mesh,
		UMaterialInterface* Material, TObjectPtr<UMaterialInstanceDynamic>& OutMid);

	/** The nozzle's MID through the ship's glow component; null when the slot has none. */
	UMaterialInstanceDynamic* NozzleMaterial() const;

	/** Says the one warning a component gets about the parts it could not build. */
	void WarnMissingOnce(const TArray<FString>& Missing);

	/** The heat haze's Niagara system. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Exhaust")
	TObjectPtr<UNiagaraSystem> HazeSource;

	/** The motes' Niagara system. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Exhaust")
	TObjectPtr<UNiagaraSystem> MotesSource;

	/** The halo's material: additive and unlit, with the vector Color and the scalars Intensity and CoreSize. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Exhaust")
	TObjectPtr<UMaterialInterface> HaloSource;

	/** The plume's mesh: 1 m long along +X from the nozzle end, 1 m across there. Loaded at BeginPlay. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Exhaust")
	TSoftObjectPtr<UStaticMesh> PlumeMeshSource;

	/** The plume beam's material instance (MI_SKKBExhaustPlume), with the scalars Intensity and Burner. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Exhaust")
	TSoftObjectPtr<UMaterialInterface> PlumeSource;

	/** The plume's outer glow's material instance (MI_SKKBExhaustPlumeGlow), with the same scalars. */
	UPROPERTY(EditDefaultsOnly, Category = "Ship|Exhaust")
	TSoftObjectPtr<UMaterialInterface> PlumeGlowSource;

	/** The halo sprite, on the nozzle; null when its material is missing. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> Halo;

	/** The halo's dynamic material instance, made at BeginPlay. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HaloMaterial;

	/** The haze system's component, on the nozzle; null when the system is missing. */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Haze;

	/** The mote system's component, on the nozzle; null when the system is missing. */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Motes;

	/** The plume's beam, on the nozzle; null when its mesh or material instance is missing. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Plume;

	/** The beam's dynamic material instance, made at BeginPlay. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlumeMaterial;

	/** The plume's outer glow, on the nozzle; null when its mesh or material instance is missing. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> PlumeGlow;

	/** The outer glow's dynamic material instance, made at BeginPlay. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlumeGlowMaterial;

	/** The rule: the ramped levels and the frame they make. */
	FSKKBExhaustFx Fx;

	/** Said once per component: a missing exhaust asset or attach point warns once, never once a frame. */
	bool bWarnedMissingParts = false;
};

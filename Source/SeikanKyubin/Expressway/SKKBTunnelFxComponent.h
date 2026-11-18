#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SKKBTunnelFxComponent.generated.h"

class ASKKBExpressway;
class UCameraComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USKKBExpresswayRiderComponent;

/** The user parameters NS_SKKBTunnelStreaks exposes. A name the asset lacks does nothing, so a spec checks them. */
namespace SKKBTunnelFxParams
{
	/** Both emitters: new particles a second (float) and the two colours the streaks are drawn from (linear colours). */
	inline const FName SpawnRate(TEXT("User.SpawnRate"));
	inline const FName ColorA(TEXT("User.ColorA"));
	inline const FName ColorB(TEXT("User.ColorB"));

	/** The way the ship travels along the expressway's axis (vector) and the box the particles start in, cm (vectors). */
	inline const FName FlowDirection(TEXT("User.FlowDirection"));
	inline const FName BoxCenter(TEXT("User.BoxCenter"));
	inline const FName BoxSize(TEXT("User.BoxSize"));
}

/**
 * The camera layer inside the expressway's tunnel: the streaks and sparkles that stream past the ship's camera when
 * it is in the corridor, and the vignette and scene-colour fringe that grow with how strongly it reads as inside.
 * It builds its Niagara component on the camera at BeginPlay, reads the expressway the ship's rider holds each frame
 * (the camera's own place decides how far inside it is, not the ship's), and takes the camera's post-process over and
 * gives it back exactly. It runs only for the ship a local player flies, as the speed effects do: a ship no player
 * controls writes Amount 0 and leaves its camera's post-process alone. The look numbers live on ASKKBExpressway's
 * Expressway|Look, so each expressway can have its own colours.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBTunnelFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBTunnelFxComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	/** The streaks and sparkles, hung on the camera at BeginPlay; null before play, or without a camera or its asset. */
	UNiagaraComponent* GetStreaks() const { return Streaks; }

	/** How strongly the camera read as inside the tunnel the last frame, 0 to 1. */
	float GetAmount() const { return Amount; }

	/**
	 * Hands one frame to the streaks and the camera's post-process. Amount is how strongly the camera reads as inside
	 * the tunnel; the expressway supplies the numbers and colours. Amount 0 gives the camera its own post-process back
	 * exactly. The specs call it directly.
	 */
	void ApplyFrame(float NewAmount, const ASKKBExpressway* Expressway, const FVector& ShipVelocityCmS);

private:
	/** The camera's post-process before the layer first took it over: written back exactly when the layer ends. */
	struct FSavedPostProcess
	{
		bool bSaved = false;
		bool bVignetteOverride = false;
		float VignetteIntensity = 0.f;
		bool bFringeOverride = false;
		float FringeIntensity = 0.f;
	};

	/** Writes the four saved values back and drops the take-over; does nothing when the layer never took it. */
	void GiveBackPostProcess();

	UPROPERTY(EditDefaultsOnly, Category = "Ship|Tunnel Effects")
	TObjectPtr<UNiagaraSystem> StreaksSystem;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Streaks;

	/** The ship's camera: the streaks hang on it, its place is the amount's input, and its post-process is taken over. */
	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<USKKBExpresswayRiderComponent> Rider;

	FSavedPostProcess SavedPostProcess;

	/** The last ApplyFrame's Amount. */
	float Amount = 0.f;
};

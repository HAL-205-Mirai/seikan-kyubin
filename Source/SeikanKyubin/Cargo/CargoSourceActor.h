#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoSourceList.h"
#include "GameFramework/Actor.h"
#include "CargoSourceActor.generated.h"

struct FCargoPickup;
class UCargoDefinition;
class UCargoSource;
class UInstancedStaticMeshComponent;
class ULineBatchComponent;

/** What the spawner hands to a source actor between its deferred spawn and FinishSpawning. */
struct FCargoSourceActorSetup
{
	const UCargoSource* Item = nullptr;
	FCargoSourceContext Context;
	float MaxDrawDistanceCm = 0.f;
	bool bDrawPreview = true;
	bool bDrawRange = true;
	bool bDrawOrbits = false;
};

/** One cargo that floats on a source now: data only, drawn as an instance of the source's cargo mesh. */
struct FFloatingCargo
{
	/** Without meaning for cargo that has no orbit, such as a thrust particle. */
	FCargoOrbit Orbit;
	FCargoSpin Spin;
	FVector Location = FVector::ZeroVector;
	/** The mesh scale at full size; ScaleAlpha, 0 to 1, is the share shown. */
	FVector FullMeshScale = FVector::OneVector;
	float ScaleAlpha = 1.f;
	/** Set when a pickup took it; the source drops it at once or on its next step. */
	bool bTaken = false;

	FTransform GetMeshTransform() const { return FTransform(Spin.GetRotation(), Location, FullMeshScale * ScaleAlpha); }
};

/**
 * Runs one item of a cargo source list: floats its cargo in play and previews its start points, range and orbits in the
 * editor. The cargo is data, not actors: one instanced mesh draws every cargo. The spawner
 * makes it, transient, and attaches it to the item's centre actor.
 */
UCLASS(Abstract, NotPlaceable, HideCategories = (Rendering, Replication, Collision, HLOD, Input, Networking, LOD,
	Cooking, WorldPartition, DataLayers, LevelInstance, Physics))
class SEIKANKYUBIN_API ACargoSourceActor : public AActor
{
	GENERATED_BODY()

public:
	/** The time a refilled cargo takes to grow from nothing to its full size. */
	static constexpr float RespawnGrowS = 0.5f;

	/** A cargo's centre may be this far past the pickup sphere and still be taken: the radius the floating cargo's collision had. */
	static constexpr double PickupReachCm = 25.0;

	ACargoSourceActor();

	/** Call before FinishSpawning. */
	void Configure(const FCargoSourceActorSetup& Setup);

	const UCargoSource* GetItem() const { return Item; }

	/** The cargo that floats on the source now: occupied places in order, or the live particles. */
	int32 GetCargoCount() const { return LiveCount; }

	/** The cargo mesh's world transform: location, tumble and scale. */
	FTransform GetCargoTransform(int32 Index) const;

	/** The cargo's orbit; a default orbit for a thrust particle, which has none. */
	const FCargoOrbit& GetCargoOrbit(int32 Index) const;

	const FCargoSpin& GetCargoSpin(int32 Index) const;

	/**
	 * Offers every cargo whose centre is within RadiusCm plus PickupReachCm of Centre to Take. A cargo that Take accepts
	 * leaves the source; the first refusal stops the walk.
	 */
	void TakeCargoInSphere(const FVector& Centre, double RadiusCm, TFunctionRef<bool(const FCargoPickup&)> Take);

	/** In the editor before play the start points; in play the cargo. */
	UInstancedStaticMeshComponent* GetCargoMesh() const { return CargoMesh; }

	ULineBatchComponent* GetEditorLines() const { return EditorLines; }

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** How long a place stays empty before it is refilled; unset never refills it. */
	virtual TOptional<float> GetRespawnDelayS() const { return {}; }

	/** Moves the cargo by DeltaSeconds and fills the empty places. */
	virtual void StepCargo(float DeltaSeconds);

	/** Adds every cargo that floats now, in the order of GetCargoTransform. */
	virtual void GatherCargo(TArray<const FFloatingCargo*>& OutCargo) const;

	const FCargoSourceContext& GetContext() const { return Context; }

	const UCargoDefinition& GetLook() const;

	/** The cargo the generator describes, at its start point and its full size. */
	FFloatingCargo MakeCargo(const FFieldCargo& Generated) const;

private:
	/** One place of the item: the cargo generated for it, the live cargo on it, and how long it has been empty. */
	struct FCargoSlot
	{
		FFieldCargo Generated;
		FFloatingCargo Cargo;
		float GrowElapsedS = RespawnGrowS;
		float EmptyS = 0.f;
	};

	void AdvanceSlot(FCargoSlot& Slot, float DeltaSeconds) const;
	void RefillSlots(float DeltaSeconds);
	void RefillSlot(FCargoSlot& Slot);
	/** Writes the cargo instances, in world space. */
	void DrawCargo();
	void ApplyLook();
	void RefreshPreview();
	void DrawPreviewCargo(const TArray<FFieldCargo>& Generated);
	void DrawEditorLines(const TArray<FFieldCargo>& Generated);
	void DrawLiveOrbits() const;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Cargo|Source")
	TObjectPtr<const UCargoSource> Item;

	FCargoSourceContext Context;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Cargo|Source")
	float MaxDrawDistanceCm = 0.f;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Cargo|Source")
	bool bDrawPreview = true;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Cargo|Source")
	bool bDrawRange = true;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Cargo|Source")
	bool bDrawOrbits = false;

	/** Before play in the editor the item's start points; in play every cargo. Kept out of the Details panel. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CargoMesh;

	/** Editor only: the range and the orbits. Kept out of the Details panel. */
	UPROPERTY()
	TObjectPtr<ULineBatchComponent> EditorLines;

	TArray<FCargoSlot> Slots;

	int32 LiveCount = 0;

	/** The age of the first cargo: a refilled cargo starts where an original would be by now. */
	double ElapsedS = 0.0;
};

/** Cargo scattered in a shell round a system's centre. */
UCLASS()
class SEIKANKYUBIN_API ACargoScatterActor : public ACargoSourceActor
{
	GENERATED_BODY()

protected:
	virtual TOptional<float> GetRespawnDelayS() const override;
};

/** Cargo in a ring round a star or planet. */
UCLASS()
class SEIKANKYUBIN_API ACargoRingActor : public ACargoSourceActor
{
	GENERATED_BODY()

protected:
	virtual TOptional<float> GetRespawnDelayS() const override;
};

/** Emits the item's cargo as particles from a star or planet, a jet and explosions at once; the cargo is the particles alive now. */
UCLASS()
class SEIKANKYUBIN_API ACargoThrustActor : public ACargoSourceActor
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void StepCargo(float DeltaSeconds) override;
	virtual void GatherCargo(TArray<const FFloatingCargo*>& OutCargo) const override;

private:
	/** One live cargo: its fixed direction and speed, and how far it has come. */
	struct FParticle
	{
		FFloatingCargo Cargo;
		FVector Direction = FVector::UpVector;
		double BaseSpeedCmS = 0.0;
		double LifetimeS = 1.0;
		double AgeS = 0.0;
		double DistanceCm = 0.0;
	};

	/** The live cargo of one emitter and the time of its next emission. */
	struct FEmitterRun
	{
		TArray<FParticle> Particles;
		double NextEmitS = 0.0;
	};

	/** Moves and sizes the cargo by DeltaS; false once its life is over, it left the thrust or a pickup took it. */
	bool AdvanceParticle(FParticle& Particle, const FCargoThrustEmitter& Emitter, double DeltaS) const;
	void Emit(FEmitterRun& Run, const FCargoThrustEmitter& Emitter, const FVector& ConeAxis, double AgeS);
	void RunEmitter(FEmitterRun& Run, const FCargoThrustEmitter& Emitter, const FVector& ConeAxis, float DeltaSeconds);

	FEmitterRun JetRun;
	FEmitterRun ExplosionRun;
	FRandomStream Random;
	double ClockS = 0.0;
};

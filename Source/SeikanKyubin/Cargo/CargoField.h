#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "GameFramework/Actor.h"
#include "Math/Interval.h"
#include "CargoField.generated.h"

class UCargoDefinition;
class UInstancedStaticMeshComponent;
class ULineBatchComponent;
struct FRandomStream;

/** One generated cargo: where it floats, how it tumbles, and its size as a multiple of the field's CargoScale. */
struct FFieldCargo
{
	FCargoOrbit Orbit;
	FCargoSpin Spin;
	float Scale = 1.f;
};

/**
 * Free cargo scattered in a shell around OrbitCentre. Each cargo floats on its own great circle through its start
 * point, centred on OrbitCentre wherever it moves. The editor previews the start points; play spawns the cargo there.
 */
UCLASS(Blueprintable, HideCategories = (Rendering, Replication, Collision, HLOD, Input, Networking, LOD, Cooking,
	WorldPartition, DataLayers, LevelInstance, Physics))
class SEIKANKYUBIN_API ACargoField : public AActor
{
	GENERATED_BODY()

public:
	ACargoField();

	/** The actor the cargo circle, such as the star or a planet; unset uses this field's location. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TObjectPtr<AActor> OrbitCentre;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float MinRadiusCm = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float MaxRadiusCm = 23200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0"))
	int32 Count = 60;

	/** Each cargo draws from its own seed made from this and its index, so a larger Count keeps the cargo before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	int32 Seed = 12345;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm/s"))
	float MinSpeedCmS = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm/s"))
	float MaxSpeedCmS = 1000.f;

	/** The least gap between a start point and a planet's bounds or a player start, and between an orbit and a moving planet's path. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float ClearanceCm = 1000.f;

	/** Start points tried per cargo; a cargo with no free point is left out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "1"))
	int32 MaxPlacementTries = 200;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TSubclassOf<ACargoActor> CargoClass;

	/** Unset keeps ACargoActor's default look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TObjectPtr<UCargoDefinition> Definition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0.01"))
	float CargoScale = 1.f;

	/** Each cargo's size is CargoScale times a value in this range. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Look")
	FFloatInterval ScaleRange = FFloatInterval(0.7f, 1.5f);

	/** The main spin's speed about a random axis; the direction is random too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Look")
	FFloatInterval SpinDegSRange = FFloatInterval(20.f, 120.f);

	/** How fast the spin axis itself turns about a second random axis; 0 to 0 spins about one axis only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Look")
	FFloatInterval WobbleDegSRange = FFloatInterval(0.f, 30.f);

	/** Cargo farther than this from the camera are not drawn, in the editor preview and in play; 0 draws them all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float MaxDrawDistanceCm = 0.f;

	/** Draws the start points in the editor; play never shows them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Debug")
	bool bDrawPreview = true;

	/** Draws the shell's inner and outer spheres in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Debug")
	bool bDrawRange = true;

	/** Draws each cargo's orbit in the editor. In play, skkb.CargoField.ShowOrbits 1 draws them instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Debug")
	bool bDrawOrbits = false;

	/** Rebuilds the preview and the lines, for a change the editor does not report, such as a planet moving. */
	UFUNCTION(CallInEditor, Category = "Cargo|Field|Debug")
	void RefreshPreview();

	/**
	 * The cargo for this field's settings, each starting outside every obstacle grown by ClearanceCm and orbiting at
	 * a radius outside every interval of SweptRadii. The look draws from its own stream, so a change to the look
	 * ranges never moves an orbit.
	 */
	TArray<FFieldCargo> GenerateCargo(const TArray<FSphere>& Obstacles,
		const TArray<TInterval<double>>& SweptRadii = TArray<TInterval<double>>()) const;

	const TArray<TObjectPtr<ACargoActor>>& GetCargo() const { return Cargo; }

	/** The field whose shell is closest to Point; a point inside a shell is at distance 0. Null without a field. */
	static ACargoField* FindNearest(const UWorld* World, const FVector& Point);

	/**
	 * Makes a stopped cargo free cargo of this field: an orbit through where it is now, along the part of Velocity
	 * round the centre, ramping to a speed in this field's range, and a tumble that starts from its present rotation.
	 */
	void AdoptCargo(ACargoActor& NewCargo, const FVector& Velocity);

	UInstancedStaticMeshComponent* GetPreview() const { return Preview; }

	ULineBatchComponent* GetEditorLines() const { return EditorLines; }

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual void BeginPlay() override;

private:
	FVector GetCentre() const;
	TArray<FSphere> GatherObstacles() const;
	/**
	 * The distances from the centre that each moving planet or star passes through, grown by its radius and
	 * ClearanceCm. While the centre itself moves, still bodies sweep distances too.
	 */
	TArray<TInterval<double>> GatherSweptRadii() const;
	bool IsClear(const FVector& Point, const TArray<FSphere>& Obstacles) const;
	FCargoSpin RollSpin(FRandomStream& Stream) const;
	void DrawPreviewCargo(const TArray<FFieldCargo>& Generated);
	void DrawEditorLines(const TArray<FFieldCargo>& Generated);
	void DrawLiveOrbits() const;

	/** Editor only: the start points, drawn with the cargo's look. Kept out of the Details panel. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Preview;

	/** Editor only: the range spheres and the orbits. Kept out of the Details panel. */
	UPROPERTY()
	TObjectPtr<ULineBatchComponent> EditorLines;

	UPROPERTY(VisibleInstanceOnly, Category = "Cargo|Field")
	TArray<TObjectPtr<ACargoActor>> Cargo;
};

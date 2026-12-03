#pragma once

#include "CoreMinimal.h"
#include "Cargo/CargoActor.h"
#include "Cargo/CargoSourceList.h"
#include "GameFramework/Actor.h"
#include "Math/Interval.h"
#include "CargoField.generated.h"

class UCargoDefinition;
class AStellarSystemActor;
class UCargoSource;
class UInstancedStaticMeshComponent;
class ULineBatchComponent;

/**
 * Free cargo made by the items of a cargo source list, each round the system actor its item names. The editor previews
 * the start points; play spawns the cargo there.
 */
UCLASS(Blueprintable, HideCategories = (Rendering, Replication, Collision, HLOD, Input, Networking, LOD, Cooking,
	WorldPartition, DataLayers, LevelInstance, Physics))
class SEIKANKYUBIN_API ACargoField : public AActor
{
	GENERATED_BODY()

public:
	ACargoField();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TObjectPtr<UCargoSourceList> Sources;

	/** Each item draws from this plus its index in the list, so a longer list keeps the cargo before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	int32 Seed = 12345;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	TSubclassOf<ACargoActor> CargoClass;

	/** The speed a settled cargo ramps to; the items' own speeds only cover the cargo they generate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field")
	FFloatInterval AdoptSpeedRangeCmS = FFloatInterval(300.f, 1000.f);

	/** Cargo farther than this from the camera are not drawn, in the editor preview and in play; 0 draws them all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field", meta = (ClampMin = "0", Units = "cm"))
	float MaxDrawDistanceCm = 0.f;

	/** Draws the start points in the editor; play never shows them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Debug")
	bool bDrawPreview = true;

	/** Draws each item's range in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Debug")
	bool bDrawRange = true;

	/** Draws each cargo's orbit in the editor. In play, skkb.CargoField.ShowOrbits 1 draws them instead. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo|Field|Debug")
	bool bDrawOrbits = false;

	/** Rebuilds the preview and the lines, for a change the editor does not report, such as a planet moving. */
	UFUNCTION(CallInEditor, Category = "Cargo|Field|Debug")
	void RefreshPreview();

	const TArray<TObjectPtr<ACargoActor>>& GetCargo() const { return Cargo; }

	/** The field with a source centre closest to Point. Null without a field. */
	static ACargoField* FindNearest(const UWorld* World, const FVector& Point);

	/**
	 * Makes a stopped cargo free cargo of this field: an orbit through where it is now, along the part of Velocity
	 * round the nearest source centre, ramping to a speed in AdoptSpeedRangeCmS, and a tumble that starts from its present rotation.
	 */
	void AdoptCargo(ACargoActor& NewCargo, const FVector& Velocity);

	UInstancedStaticMeshComponent* GetPreview() const { return Preview; }

	ULineBatchComponent* GetEditorLines() const { return EditorLines; }

	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FResolvedSource
	{
		const UCargoSource* Source = nullptr;
		FCargoSourceContext Context;
	};

	/** The items whose system has an actor in the world, with obstacles and swept radii gathered; the others are logged in play and left out. */
	TArray<FResolvedSource> ResolveSources() const;
	/** The item whose system actor is nearest to Point, with only the centre filled in; no source if none resolves, and then the centre is this field's location. */
	FResolvedSource FindNearestSource(const FVector& Point) const;
	AStellarSystemActor* FindSystemActor(const UCargoSource& Source) const;
	TArray<FSphere> GatherObstacles() const;
	/** The distances from the centre that each moving planet or star passes through, grown by its radius. While the centre itself moves, still bodies sweep distances too. */
	TArray<TInterval<double>> GatherSweptRadii(const AActor& CentreActor) const;
	void DrawPreviewCargo(const UCargoSource* LookSource, const TArray<FFieldCargo>& Generated);
	void DrawEditorLines(const TArray<FResolvedSource>& Resolved, const TArray<FFieldCargo>& Generated);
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

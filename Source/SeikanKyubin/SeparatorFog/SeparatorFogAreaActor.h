#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SeparatorFog/FogAreaMath.h"
#include "SeparatorFogAreaActor.generated.h"

class UFogAreaLook;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * An area filled with drifting clouds: drop one in a level, pick a shape and size it. The clouds are 3D masses at
 * different depths and heights inside the shape, drawn by a ray march; they show in the editor viewport too.
 * Move, rotate and scale the actor like any other; the scale multiplies the sizes below.
 * The clouds are visual only: they do not affect flight, collision, aiming or score.
 */
UCLASS(HideCategories=(Rendering, Actor, Replication, Networking, Input, Physics, Collision, Game, HLOD, LOD, Cooking, DataLayers,
	WorldPartition, LevelInstance, Tick, Materials))
class SEIKANKYUBIN_API ASeparatorFogArea : public AActor
{
	GENERATED_BODY()

public:
	ASeparatorFogArea();

	/** The region the clouds fill. Box: its clouds taper toward the edges and corners. Sphere: an ellipsoid. Donut: a ring in the area's XY plane. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Shape") EFogAreaShape Shape = EFogAreaShape::Box;
	/** Box: half-size along each of the area's axes. Sphere: radius along each axis. The actor's scale multiplies it; each axis stays at least 100 cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Shape", meta=(ClampMin="100", EditCondition="Shape != EFogAreaShape::Donut"))
	FVector ExtentCm = FVector(60000.0, 20000.0, 15000.0);
	/** Donut: from the centre to the middle of the tube. The larger of the actor's X and Y scale multiplies it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Shape", meta=(ClampMin="100", EditCondition="Shape == EFogAreaShape::Donut"))
	float RingRadiusCm = 40000.f;
	/** Donut: the tube's radius. The actor's Z scale multiplies it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Shape", meta=(ClampMin="100", EditCondition="Shape == EFogAreaShape::Donut"))
	float TubeRadiusCm = 12000.f;
	/**
	 * The clouds thin out over this distance before the shape's surface, so the surface never cuts them flat.
	 * A value near the shape's smallest half-size leaves only thin cloud at the centre.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Shape", meta=(ClampMin="1")) float EdgeFadeCm = 8000.f;

	/**
	 * Another value gives another arrangement of clouds. The cloud pattern is fixed in world space: two areas with the same
	 * Seed show the same clouds where they overlap, and there the clouds add up.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Look") int32 Seed = 0;
	/**
	 * A material instance made from M_FogArea: its parameters set the clouds' shape, colour, light and quality.
	 * Empty, or a material not made from M_FogArea, hides the area and logs a warning. BP_FogArea sets MI_FogArea_Default.
	 */
	UPROPERTY(EditAnywhere, Category="Fog Area|Look") TSoftObjectPtr<UMaterialInterface> AreaMaterial;
	/**
	 * How the area reacts to the ship, cargo and expressways; empty uses the class defaults. The fields below edit the
	 * asset itself, shared by every area that uses it. In the editor a change shows at once; in play, the push, swirl and
	 * expressway settings take effect the next time play starts.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Look", meta=(ShowInnerProperties)) TObjectPtr<UFogAreaLook> Look;

	/** The ship and flying cargo open the clouds of this area as they pass. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Behaviour") bool bShipsClearFog = true;
	/** Expressways that pass through this area keep a corridor of it clear of clouds; at most two per area. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Behaviour") bool bExpresswaysClearFog = true;

	/**
	 * Where areas overlap, the one with the higher value draws over the other. Every fog area still draws behind glows,
	 * trails and atmospheres.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fog Area|Overlap", meta=(ClampMin="-50", ClampMax="50", UIMin="-50", UIMax="50"))
	int32 DrawOrder = 0;
#if WITH_EDITORONLY_DATA
	/**
	 * Other fog areas whose bounds overlap this one, updated in the editor; a selected area with any draws its outline red.
	 * Where areas overlap, their clouds add up. This only warns: move or resize the areas, or give them different Seeds.
	 */
	UPROPERTY(VisibleInstanceOnly, Transient, Category="Fog Area|Overlap") TArray<TObjectPtr<ASeparatorFogArea>> OverlappingAreas;
#endif

	/** The shape with the actor's scale applied. */
	FogAreaMath::FShape GetScaledShape() const;
	const UFogAreaLook& GetLook() const;
	/** Inside the shape, where clouds can be. */
	bool Contains(const FVector& World) const;
	/** What follows the ship: the flow grid's place, the ship's light and the march steps. The flow subsystem calls this after it moves the grid. */
	void PushShipParameters();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return true; }

private:
	void RebuildBounds();
	/** The area's place, shape, stars and flow settings: at construction and BeginPlay, and every frame only in the editor. */
	void PushPlacementParameters();
	/** Expressways do not move in play: this runs at construction and BeginPlay, and every frame only in the editor. */
	void PushExpresswayParameters();
	/**
	 * The material instance's colours tinted by the two skies nearest the area, so the shader does not tint per pixel:
	 * at construction and BeginPlay, and every frame only in the editor.
	 */
	void PushSkyTintedColours();
#if WITH_EDITOR
	void UpdateOverlappingAreas();
	void DrawShapeOutline(const FColor& Colour) const;
#endif

	int32 LastWarnedCorridorCount = 0;
	bool bWarnedAboutMaterial = false;

	/** Draws the clouds; built from the shape, so it is not for editing. */
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> BoundsMesh;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Material;
};

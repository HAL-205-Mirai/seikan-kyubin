#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FogAreaLook.generated.h"

/** How the ship and flying cargo open the clouds they pass through. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FFogAreaFlow
{
	GENERATED_BODY()

	/** The cloud is gone within about this distance of the ship's path. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="500")) float ShipHoleRadiusCm = 3000.f;
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="500")) float CargoHoleRadiusCm = 1200.f;
	/** The cloud is back this long after the body has left. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0.5")) float RegrowSeconds = 7.f;
	/** The cloud takes this long to clear once a body reaches it, so a hole fades in. 0 clears it at once. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0", ClampMax="5")) float OpenSeconds = 0.6f;
	/** The hole runs this far ahead of a moving body, in seconds of travel, so the cloud opens before it arrives. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0", ClampMax="5")) float LeadSeconds = 1.5f;
	/** In hole radii: the cloud is pushed out to this distance from the path. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="1.5", ClampMax="8")) float PushReachRadii = 4.f;
	/** How far the cloud beside the path is pushed away. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0")) float PushDistanceCm = 4000.f;
	/** How much thicker the pushed cloud is around the hole; 0 leaves it as it was. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0", ClampMax="2")) float RimPile = 0.4f;
	/** Share of the push that follows the body's heading, so the cloud looks carried along. 0 pushes outward only. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0", ClampMax="1")) float Drag = 0.5f;
	/** Farthest the pushed cloud churns from its place. 0 switches the churning off. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0")) float SwirlDistanceCm = 5000.f;
	/** Size of one eddy. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="100")) float SwirlSizeCm = 4000.f;
	/** Eddies that pass a point each second. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0")) float SwirlSpeedPerS = 0.4f;
	/** Past an expressway's drawn tunnel wall, the cloud comes back to full over this distance; 0 lets it touch the wall. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0")) float ExpresswayClearMarginCm = 2000.f;
	/** Width of the thicker rim that starts where the cloud is full again. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="1")) float ExpresswayEdgeSoftnessCm = 3000.f;
	/** How much thicker the cloud is in the rim; 0 cuts it plainly. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0", ClampMax="2")) float ExpresswayRimPile = 0.f;
	/** How far the cloud's own noise moves the margin's end in and out, as a share of the margin; 0 keeps a smooth tube. */
	UPROPERTY(EditAnywhere, Category="Flow", meta=(ClampMin="0", ClampMax="1")) float ExpresswayEdgeRagged = 0.6f;
};

/** The ship lights the cloud around it, so the hole it opens shows. Scene lights do not reach the clouds. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FFogAreaShipLight
{
	GENERATED_BODY()

	/** 0 switches the light off. */
	UPROPERTY(EditAnywhere, Category="Ship Light", meta=(ClampMin="0")) float Intensity = 1.5f;
	UPROPERTY(EditAnywhere, Category="Ship Light") FLinearColor Color = FLinearColor(0.75f, 0.9f, 1.f);
	/** The light ends at this distance from the ship. */
	UPROPERTY(EditAnywhere, Category="Ship Light", meta=(ClampMin="100")) float RangeCm = 15000.f;
	/** 0 lights every direction alike, 1 only what lies ahead of the ship. */
	UPROPERTY(EditAnywhere, Category="Ship Light", meta=(ClampMin="0", ClampMax="1")) float ForwardFocus = 0.6f;
};

/** Fewer ray-march steps for an area the ship is far from, which is small on screen. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FFogAreaQuality
{
	GENERATED_BODY()

	/** Steps for an area the ship is at least FarStepsFromCm away from; never more than the material's MaxSteps. */
	UPROPERTY(EditAnywhere, Category="Quality", meta=(ClampMin="1", ClampMax="64")) float FarMaxSteps = 12.f;
	/** From the area's surface; the steps fall evenly over this distance. 0 keeps the material's MaxSteps everywhere. */
	UPROPERTY(EditAnywhere, Category="Quality", meta=(ClampMin="0")) float FarStepsFromCm = 100000.f;
};

/**
 * How fog areas react to the ship, cargo and expressways. An ASeparatorFogArea without one uses these defaults.
 * The clouds' shape, colour, light and quality are parameters of the area's material instance (M_FogArea); Quality
 * lowers its MaxSteps while the ship is far.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API UFogAreaLook : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category="Fog Area") FFogAreaFlow Flow;
	UPROPERTY(EditAnywhere, Category="Fog Area") FFogAreaShipLight ShipLight;
	UPROPERTY(EditAnywhere, Category="Fog Area") FFogAreaQuality Quality;
};

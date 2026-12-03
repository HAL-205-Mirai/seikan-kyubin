#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SKKBShipLightRigSettings.generated.h"

class UMaterialParameterCollection;

// Every Lux here is luminance: a coloured light gets the intensity that gives this luminance.

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBShipKeyLightSettings
{
	GENERATED_BODY()

	/** Luminance on a surface facing the key, the dominant system's star light included; the key adds what the stars fall short of. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="0", Units="lx")) float TargetLux = 4.f;
	/** The least the key adds, so the ship stays lit while a planet hides the star. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="0", Units="lx")) float MinLux = 1.f;
	/** Lifts the key from the stars' direction towards world Z: light from above shows the ship's shape. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="0", ClampMax="90", Units="deg")) float ElevationDeg = 20.f;
	/** The key's angular size: larger softens the ship's shadow edges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="0", Units="deg")) float SourceAngleDeg = 3.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="0")) float SpecularScale = 1.5f;
	/** Time the key takes to turn to a new system's stars, over world Z; 0 turns at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="0", Units="s")) float TransitionSeconds = 1.f;
	/** Another system takes the key once its stars give this many times the light of the current system's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ClampMin="1")) float HysteresisRatio = 1.1f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBShipFillLightSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(ClampMin="0", Units="lx")) float Lux = 2.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill") FLinearColor Color = FLinearColor(0.55f, 0.65f, 1.f);
	/** Turns the fill from the camera's view direction; it always lights the side the camera sees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(Units="deg")) float YawDeg = 30.f;
	/** Negative comes from above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(Units="deg")) float PitchDeg = -15.f;
	/** 0 keeps the fill from drawing a second highlight beside the key's. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(ClampMin="0")) float SpecularScale = 0.f;
};

USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBShipRimLightSettings
{
	GENERATED_BODY()

	/** Rim faces meet the light at a grazing angle, so most of the rim comes from its highlight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rim", meta=(ClampMin="0", Units="lx")) float Lux = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rim") FLinearColor Color = FLinearColor(0.55f, 0.95f, 1.f);
	/** The rim shines from behind the ship towards the camera; negative comes from above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rim", meta=(Units="deg")) float PitchDeg = -25.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rim", meta=(ClampMin="0")) float SpecularScale = 2.f;
	/** The rim's share while the key shines from behind the ship, where the key already outlines it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rim", meta=(ClampMin="0", ClampMax="1")) float BacklitFade = 0.5f;
};

/** The ship's own key, fill and rim lights: they light the ship only, on lighting channel 1. */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBShipLightRigSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Key", meta=(ShowOnlyInnerProperties)) FSKKBShipKeyLightSettings Key;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Fill", meta=(ShowOnlyInnerProperties)) FSKKBShipFillLightSettings Fill;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rim", meta=(ShowOnlyInnerProperties)) FSKKBShipRimLightSettings Rim;

	/** The collection the ViewFlow director writes the menu light weight to. As the weight rises to 1 the rig fades out and the menu level's ship lights fade in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Fade") TSoftObjectPtr<UMaterialParameterCollection> MenuCollection = TSoftObjectPtr<UMaterialParameterCollection>(FSoftObjectPath(TEXT("/Game/Flow/MPC_Menu.MPC_Menu")));
	/** The scalar in MenuCollection that holds the weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Menu Fade") FName MenuLightWeightParam = TEXT("MenuLightWeight");
};

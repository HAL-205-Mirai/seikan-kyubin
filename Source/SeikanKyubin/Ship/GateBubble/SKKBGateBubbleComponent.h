#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Ship/GateBubble/SKKBGateBubble.h"
#include "Ship/GateBubble/SKKBGateBubbleLook.h"
#include "SKKBGateBubbleComponent.generated.h"

class ASKKBShipPawn;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class USceneComponent;
class USphereComponent;

/** The scalar parameters the bubble's materials expose. A name an asset lacks does nothing, so a spec checks them. */
namespace SKKBGateBubbleParams
{
	/** Film: the form progress, 0 to 1. */
	inline const FName Form(TEXT("Form"));
	/** Film and lens: the film erosion mask, 1 at the form start to 0 at the formed frame. */
	inline const FName Erosion(TEXT("Erosion"));
	/** Film: the fragment gain, level times the pop flare. */
	inline const FName BuildGain(TEXT("BuildGain"));
	/** Film: the film gain, shell times the pop flare. */
	inline const FName FilmGain(TEXT("FilmGain"));
	/** Film and lens: the film level without the flare, 0 to 1. */
	inline const FName Shell(TEXT("Shell"));
	/** Film: the pop ring's radius, in radii. */
	inline const FName RingRadius(TEXT("RingRadius"));
	/** Film: the pop ring's level (or the lead-in level before the pop). */
	inline const FName RingLevel(TEXT("RingLevel"));
	/** Film: radians the ribbons, hot spots and ring lobes have turned since the form start. */
	inline const FName Drift(TEXT("Drift"));
	/** Film: the iridescence progress, 0 to 1. */
	inline const FName Hue(TEXT("Hue"));
	/** Film: multiplies the light (the look's BubbleIntensity); the dark edge alpha does not use it. */
	inline const FName Intensity(TEXT("Intensity"));
	/** Lens: the refraction wobble phase, radians. */
	inline const FName Phase(TEXT("Phase"));
	/** Lens: the bend at the limb as a share of the view height (the look's LensStrength). */
	inline const FName Strength(TEXT("Strength"));
}

/**
 * The gate shot's ship bubble: a camera-facing refractive film quad and a lens quad around the ship, from the launch
 * hand-over to the end of the pop. The state comes from SKKBGateBubble; this component keeps the age in real seconds,
 * sizes and places the two quads and writes their material parameters. Both quads are made the first time the bubble is
 * drawn and hidden outside the bubble's life. Ticks in the post update work group, after the ship has moved; a pause
 * holds the age and the picture.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBGateBubbleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBGateBubbleComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	/** (Re)starts the bubble at age 0; a second call replaces the first. PopStartS is the end of the launch slow motion. */
	void Play(const FSKKBGateBubbleLook& InLook, double InPopStartS);

	/** Drops the bubble and a hold at once: a relocation leaves nothing behind. */
	void Clear();

	/** Freezes the bubble at HeldAgeS for captures; the quads still follow the ship. */
	void SetHold(double HeldAgeS);

	/** Ends the hold and drops the bubble. */
	void ClearHold();

	bool IsHeld() const { return bHeld; }

	/** True between Play and Clear; a hold set without Play counts as playing. */
	bool IsPlaying() const { return bPlaying; }

	/** The bubble's state at the last update. */
	const SKKBGateBubble::FState& GetState() const { return State; }

	/** The age the last update drew, in real seconds since the crossing. */
	double GetAgeS() const { return DrawnAgeS; }

	/** The drawn radius at the last update, cm: full radius times the state's RadiusShare. */
	double GetRadiusCm() const { return RadiusCm; }

	/** The film quad; null until the look has a film material and the bubble is first drawn. */
	UMaterialBillboardComponent* GetFilm() const { return Film; }

	/** The lens quad; null until the look has a lens material and the bubble is first drawn. */
	UMaterialBillboardComponent* GetLens() const { return Lens; }

private:
	/** Makes the bounds sphere under VisualRoot the first time it is needed; the two quads hang from it. */
	bool EnsureBounds(USceneComponent& VisualRoot);

	/** Makes the film quad under the bounds the first time it is needed; false without a film material. */
	bool EnsureFilm();

	/** Makes the lens quad under the bounds the first time it is needed; false without a lens material. */
	bool EnsureLens();

	/** Writes the state at DrawnAgeS to the two quads, or hides them when the bubble is not drawn. */
	void UpdateDrawing();

	void Hide();

	UPROPERTY(Transient)
	FSKKBGateBubbleLook Look;

	double PopStartS = 0.0;
	/** The real age since the crossing. */
	double AgeS = 0.0;
	/** The age the last update drew: AgeS, or PopStartS once on the frame that crosses the pop start. */
	double DrawnAgeS = 0.0;
	/** The age the previous drawn frame used, for SKKBGateBubble::DrawnAgeS. */
	double PreviousAgeS = 0.0;
	/** Set by Play so the frame Play was called in does not advance the age. */
	bool bFreshPlay = false;
	bool bPlaying = false;
	bool bHeld = false;
	SKKBGateBubble::FState State;
	double RadiusCm = 0.0;
	float AppliedFilmHalfCm = -1.f;
	float AppliedLensHalfCm = -1.f;

	/** The bounds both quads attach to: the ship's translucent sort anchor at the bubble's centre. */
	UPROPERTY(Transient)
	TObjectPtr<USphereComponent> Bounds;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> Film;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FilmMid;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> Lens;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LensMid;
};

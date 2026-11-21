#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "SKKBExpresswayTuning.generated.h"

/**
 * The feel every expressway flies: the pull that draws a ship onto the axis; the flow that carries it along; and the
 * two exits' eases. The shape of the gates, funnels and tube is the actor's own (ASKKBExpressway's
 * Expressway|Shape fields), so two expressways can differ without another asset.
 *
 * Distances are metres, speeds m/s, accelerations m/s^2 and times seconds. An ASKKBExpressway points at one of these
 * assets; fields an asset leaves unedited follow this class's C++ defaults, which
 * Expressway/Tests/SKKBExpresswayTuningDefaults.spec.cpp pins. Every number is clamped at 0 in the editor; the math
 * reads a negative as 0 too.
 */
UCLASS(BlueprintType)
class SEIKANKYUBIN_API USKKBExpresswayTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	USKKBExpresswayTuning();

	/**
	 * The pull's strength along the field, 0-1: 0 at the field's edge, 1 at the corridor's profile.
	 */
	const FRichCurve* GetPullCurve() const;

	/** The pull's strength along the field, 0-1 over the depth from its edge to the corridor; an empty curve reads the depth itself. Raising the middle makes the approach feel stronger farther out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull")
	FRuntimeFloatCurve PullCurve;

	/** The pull's largest acceleration, m/s^2: it chases the target lateral speed at up to this rate. Raising it snaps ships onto the axis faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull", meta = (ClampMin = "0"))
	float MaxPullAccelMs2 = 60.f;

	/** The pull's largest lateral speed, m/s. A ship's own speed can exceed it, which is how a pilot flies out. Raising it makes leaving harder and the ride stiffer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull", meta = (ClampMin = "0"))
	float MaxPullSpeedMs = 30.f;

	/** How long the pull takes to centre a ship, s: the predicted position's distance from the axis - the offset plus the lateral speed times CenteringLeadS - is divided by this time, capped at MaxPullSpeedMs. Raising it makes the pull gentler and slower to centre; below 0.01 s reads as 0.01 s. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull", meta = (ClampMin = "0"))
	float CenteringTimeS = 1.f;

	/** How far ahead the pull looks at a ship's lateral speed, s. It damps overshoot: raising it brakes earlier and stops the ship swinging past the axis. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull", meta = (ClampMin = "0"))
	float CenteringLeadS = 0.3f;

	/** How fast the flow speeds a ship up along the tube, m/s^2. Raising it reaches FlowTopSpeedMs sooner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (ClampMin = "0"))
	float FlowAccelMs2 = 250.f;

	/** The flow's top speed along the tube, m/s; the ship's own speed adds to it. Raising it makes the expressway faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (ClampMin = "0"))
	float FlowTopSpeedMs = 372.f;

	/** How hard the flow turns the nose toward its own direction while riding, as a share of a full stick push (0-0.95). While riding the stick slides the ship instead of turning it, so this is the only thing that turns the nose; 0 keeps the heading the ship entered with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (ClampMin = "0", ClampMax = "0.95"))
	float AlignAssist = 0.5f;

	/** The nose's angle off the flow direction at which the align push is full, deg. Raising it makes the push gentler over a wider error; lowering it snaps the nose back harder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (ClampMin = "0.1"))
	float AlignFullErrorDeg = 10.f;

	/** The slide's speed across the flow at full stick, m/s. Raising it slides the ship out of the corridor faster and beats the pull's capped speed at a lighter stick. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (ClampMin = "0"))
	float StrafeSpeedMs = 100.f;

	/** How fast the slide speeds up and stops, m/s^2. Raising it makes a flick of the stick bite and stop at once; lowering it glides into and out of the slide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow", meta = (ClampMin = "0"))
	float StrafeAccelMs2 = 120.f;

	/** How long the flow takes to ease to a stop after leaving the tube through a gate, s. The ship keeps the flow's speed at the gate and slows smoothly: the default 1 s carries it about 186 m past the gate at 372 m/s and brakes hardest at about 558 m/s^2; 0.7 s carries it about 130 m and 3 s about 558 m. 0 does not slow it: the flow's speed stays with the ship at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	float GateExitFadeS = 1.f;

	/** How long the flow takes to ease to a stop after leaving the tube sideways, s. The default 0.7 s throws the ship about 130 m at the flow's top speed; a longer time throws it farther. It also caps how long the slide keeps its exit speed inside the exited region; 0 does not hold the slide, and the flow's speed stays with the ship at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	float SideExitFadeS = 0.7f;

	/** The half-life of the ship's own speed after a hit, s: the recovery eases it back down to the flight limit. 0 or below reads as 0.01 s. Raising it makes the recovery linger and the ship fly farther. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	float HitRecoveryHalfLifeS = 0.3f;
};

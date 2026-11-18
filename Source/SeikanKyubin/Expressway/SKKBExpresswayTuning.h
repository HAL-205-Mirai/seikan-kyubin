#pragma once

#include "CoreMinimal.h"
#include "Curves/CurveFloat.h"
#include "Engine/DataAsset.h"
#include "SKKBExpresswayTuning.generated.h"

/**
 * The numbers every expressway flies: the shape of the gates, funnels and tube; the pull that draws a ship onto the
 * axis; the flow that carries it along; and the two exits' decays.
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

	/** The gate's opening radius, m. Through a funnel (FunnelLengthM above 0) the corridor tapers from this radius to TubeRadiusM; with no funnel the corridor stays at TubeRadiusM and this only sizes the drawn gate and the gate field's full-strength centre. Raising it makes a funneled entrance easier to enter from the side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float GateRadiusM = 30.f;

	/** The radius of the pull field around each gate, m: a sphere centred on the gate. The pull fades from full strength at the gate radius to nothing here. Raising it reaches ships farther out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float GateFieldRadiusM = 80.f;

	/** How far each funnel runs from its gate to the tube's mouth, m. 0 puts the gate on the mouth. A longer funnel gives the pull more room to line a ship up before the tube. Clamped in play to half the gate-to-gate distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float FunnelLengthM = 0.f;

	/** The tube's radius, m: the corridor and the drawn tube. The funnel mouths taper to it. Raising it makes the corridor easier to stay in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float TubeRadiusM = 30.f;

	/** The radius of the tube's pull field, m: a capsule around the tube from mouth to mouth, reaching this far past each mouth. The pull fades from full strength at the profile to nothing here. Raising it catches ships flying beside the tube. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = "0"))
	float TubeFieldRadiusM = 80.f;

	/** The pull's strength along the field, 0-1 over the depth from its edge to the corridor; an empty curve reads the depth itself. Raising the middle makes the approach feel stronger farther out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull")
	FRuntimeFloatCurve PullCurve;

	/** The pull's largest acceleration, m/s^2: it chases the target lateral speed at up to this rate. Raising it snaps ships onto the axis faster. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull", meta = (ClampMin = "0"))
	float MaxPullAccelMs2 = 60.f;

	/** The pull's largest lateral speed, m/s. A ship's own speed can exceed it, which is how a pilot flies out. Raising it makes leaving harder and the ride stiffer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pull", meta = (ClampMin = "0"))
	float MaxPullSpeedMs = 30.f;

	/** How long the pull takes to centre a ship, s: the predicted position's distance from the axis - the offset plus the lateral speed times CenteringLeadS - is divided by this time, capped at MaxPullSpeedMs. Raising it makes the pull gentler and slower to centre. */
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

	/** The share of a full stick push the flow uses to turn the nose toward its own direction while riding, 0-0.95: 0 turns the assist off. Raising it straightens the nose harder and fights the player's stick more. */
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

	/** How fast the flow dies at a gate exit, m/s^2: a constant deceleration. 0 or below clears it at once. Raising it makes the jump out shorter and sharper. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	float GateExitDecelMs2 = 531.f;

	/** How long the flow takes to ease to a stop after leaving the tube sideways, s. Longer throws the ship farther; 0 absorbs the flow at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	float SideExitFadeS = 3.f;

	/** The half-life of the ship's own speed after a hit, s: the recovery eases it back down to the flight limit. 0 or below reads as 0.01 s. Raising it makes the recovery linger and the ship fly farther. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exit", meta = (ClampMin = "0"))
	float HitRecoveryHalfLifeS = 0.3f;
};

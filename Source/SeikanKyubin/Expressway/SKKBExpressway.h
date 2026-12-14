#pragma once

#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"
#include "GameFramework/Actor.h"
#include "SKKBExpressway.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USKKBExpresswayShapeHandles;
class USKKBExpresswayTuning;

/** The tunnel wall's span, from PlaceTubeMesh to PlaceTunnel (defined in SKKBExpressway.cpp). */
struct FExpresswayTubeSpan;

/**
 * One neon star gate's colours, written into its slot materials by material slot name: FrameGlass (Shell and the
 * shell lines), Energy and Accent. A slot of another name, or a material without these parameters, ignores them.
 */
USTRUCT(BlueprintType)
struct FExpresswayWarpGateColors
{
	GENERATED_BODY()

	/**
	 * The energy tube in front, away from the tunnel. When the energy material blends by position (PlanarColorMix 1,
	 * as on SM_NeonStarGateHK), it is the left end of the blend across the gate's front instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor EnergyFront = FLinearColor(1.0f, 0.0284f, 0.3916f, 1.0f);

	/**
	 * The energy tube at the back, toward the tunnel. When the energy material blends by position (PlanarColorMix 1,
	 * as on SM_NeonStarGateHK), it is the right end of the blend across the gate's front instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor EnergyRear = FLinearColor(1.0f, 0.0284f, 0.3916f, 1.0f);

	/** The inner accent line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor AccentInner = FLinearColor(0.0284f, 0.7913f, 1.0f, 1.0f);

	/** The outer accent line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor AccentOuter = FLinearColor(1.0f, 0.4342f, 0.0144f, 1.0f);

	/** The translucent shell joining the tubes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor Shell = FLinearColor(0.807f, 0.9047f, 1.0f, 1.0f);

	/** The first colour of the lines on the shell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor ShellLineA = FLinearColor(1.0f, 0.0284f, 0.3916f, 1.0f);

	/** The second colour of the lines on the shell. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Warp Gate")
	FLinearColor ShellLineB = FLinearColor(0.0284f, 0.7913f, 1.0f, 1.0f);
};

/**
 * One expressway: two gates the planner drags in the level, its own shape (gate, funnel and tube sizes), a translucent
 * tunnel drawn between them from an open cylinder, and the tuning asset holding its feel. The ride reads GetShape()
 * and GetTuning().
 *
 * The look is a neon star gate standing at each gate, front away from the tube, and the tunnel wall with a
 * power flare from each gate; the camera layer inside it (streaks, a vignette and a scene-colour fringe) lives
 * on the ship's TunnelFx. The gates are in the actor's own frame, in centimetres, so moving or turning the actor moves
 * the whole expressway.
 *
 * The tunnel wall spans the same funnel-clamped section the corridor math reads: from the first funnel's mouth to the
 * second's, at the tube radius; the entrance flares rise from the tube radius as u^TunnelFunnelFlare (u = 0 at the
 * mouth, 1 at the gate), the trombone bell that meets the tube flat and flares hardest at the gate (the ride's
 * corridor edge keeps the straight taper). bShowGravityRange (or skkb.Expressway.ShowFields) adds translucent shells
 * over the two gate fields and the tube's capsule in play; bShowGravityRangeInEditor shows them in the editor
 * viewport too, on by default, so the editor shows the look and the gravity range together. All of it is placed from
 * the same FShape as the corridor math.
 */
UCLASS()
class SEIKANKYUBIN_API ASKKBExpressway : public AActor
{
	GENERATED_BODY()

public:
	ASKKBExpressway();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PreRegisterAllComponents() override;
	virtual void PostRegisterAllComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The feel this expressway reads: the Tuning asset, or the class defaults when it is null. */
	const USKKBExpresswayTuning& GetTuning() const;

	/** The gates in world centimetres and this actor's shape sizes converted to centimetres. */
	SKKBExpresswayMath::FShape GetShape() const;

	/** The warp gate's ring at gate 0 (A) or 1 (B), scaled to the gate radius and facing away from the tube. */
	UStaticMeshComponent* GetWarpGate(int32 GateIndex) const { return GateIndex == 0 ? WarpGateA.Get() : WarpGateB.Get(); }

	/** The translucent tunnel wall spanning the tube: the open cylinder the tube field's cylinder also uses. */
	UStaticMeshComponent* GetTunnelWall() const { return TunnelWall; }

	/** The tunnel's funnel flare at gate 0 (A) or 1 (B); always set, with an empty mesh when there is no funnel to draw. */
	UProceduralMeshComponent* GetTunnelFunnel(int32 GateIndex) const
	{
		return GateIndex == 0 ? TunnelFunnelA.Get() : TunnelFunnelB.Get();
	}

	/**
	 * The one dynamic material instance the tunnel wall and both tunnel funnels share; null while TunnelWallMaterial
	 * is cleared, when the wall and both tunnel funnels hide: no tunnel material, no tunnel.
	 */
	UMaterialInstanceDynamic* GetTunnelMaterial() const;

	/** The gravity-range sphere over gate 0 (A) or 1 (B). */
	UStaticMeshComponent* GetGateFieldSphere(int32 GateIndex) const
	{
		return GateIndex == 0 ? GateFieldSphereA.Get() : GateFieldSphereB.Get();
	}

	/** The gravity range's tube cylinder, spanning the first funnel's mouth to the second's. */
	UStaticMeshComponent* GetTubeFieldCylinder() const { return TubeFieldCylinder; }

	/** The gravity range's tube end sphere at the first mouth (0) or the second (1). */
	UStaticMeshComponent* GetTubeFieldEndSphere(int32 EndIndex) const
	{
		return EndIndex == 0 ? TubeFieldEndSphereA.Get() : TubeFieldEndSphereB.Get();
	}

	/**
	 * Shows or hides the gravity-range shells in play and records the choice in bShowGravityRange. This is the in-play
	 * switch: the editor viewport also follows bShowGravityRangeInEditor, so turning the shells off here leaves them
	 * showing in the editor while that switch is on. The shells also show in play while skkb.Expressway.ShowFields is
	 * non-zero.
	 */
	UFUNCTION(BlueprintCallable, Category = "Expressway|Look")
	void SetShowGravityRange(bool bShow);

	/** Gate A, in the actor's own frame, cm: the near end of the tube. Drag either gate in the viewport. */
	UPROPERTY(EditAnywhere, Category = "Expressway", meta = (MakeEditWidget))
	FVector GateA = FVector::ZeroVector;

	/** Gate B, in the actor's own frame, cm: the far end of the tube. */
	UPROPERTY(EditAnywhere, Category = "Expressway", meta = (MakeEditWidget))
	FVector GateB = FVector(200000.0, 0.0, 0.0);

	/**
	 * This expressway's gate opening radius, m. Through a funnel (FunnelLengthM above 0) the corridor tapers from this
	 * radius to TubeRadiusM; with no funnel the corridor stays at TubeRadiusM and this only sizes the drawn gate and
	 * the gate field's full-strength centre. Raising it makes a funneled entrance easier to enter from the side. The
	 * shape belongs to this expressway; a different feel comes from assigning another tuning asset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Shape", meta = (ClampMin = "0"))
	float GateRadiusM = 30.f;

	/**
	 * The radius of this expressway's pull field around each gate, m: a sphere centred on the gate. The pull fades
	 * from full strength at the gate radius to nothing here. Raising it reaches ships farther out. The shape belongs
	 * to this expressway; a different feel comes from assigning another tuning asset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Shape", meta = (ClampMin = "0"))
	float GateFieldRadiusM = 80.f;

	/**
	 * How far each of this expressway's funnels runs from its gate to the tube's mouth, m. 0 puts the gate on the
	 * mouth. A longer funnel gives the pull more room to line a ship up before the tube. Clamped in play to half the
	 * gate-to-gate distance. The shape belongs to this expressway; a different feel comes from assigning another
	 * tuning asset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Shape", meta = (ClampMin = "0"))
	float FunnelLengthM = 0.f;

	/**
	 * This expressway's tube radius, m: the corridor and the drawn tube. The funnel mouths taper to it. Raising it
	 * makes the corridor easier to stay in. The shape belongs to this expressway; a different feel comes from
	 * assigning another tuning asset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Shape", meta = (ClampMin = "0"))
	float TubeRadiusM = 30.f;

	/**
	 * The radius of this expressway's tube pull field, m: a capsule around the tube from mouth to mouth, reaching
	 * this far past each mouth. The pull fades from full strength at the profile to nothing here. Raising it catches
	 * ships flying beside the tube. The shape belongs to this expressway; a different feel comes from assigning
	 * another tuning asset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Shape", meta = (ClampMin = "0"))
	float TubeFieldRadiusM = 80.f;

	/** The feel this expressway flies: the pull, flow and exit numbers. Defaults to the shared DA_ExpresswayTuning. */
	UPROPERTY(EditAnywhere, Category = "Expressway")
	TObjectPtr<USKKBExpresswayTuning> Tuning;

	/**
	 * The open cylinder the tunnel wall and the tube field's cylinder are drawn with: 100 cm across and 100 cm tall
	 * along its local Z.
	 */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> TubeMeshAsset;

	/** The gravity-range shells' material: unlit, translucent and two-sided, with Color and Opacity parameters. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> FieldMaterial;

	/**
	 * Shows the gravity range in play: a translucent sphere over each gate and the tube field's capsule, each sized to
	 * the larger of its field radius and its gate/tube radius - the region the math pulls from (a field smaller than
	 * its radius still pulls out to the radius). The skkb.Expressway.ShowFields console variable shows them too, while
	 * it is non-zero. The editor viewport uses bShowGravityRangeInEditor, which this switch also turns on there.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	bool bShowGravityRange = false;

	/**
	 * Shows the gravity-range shells in the editor viewport; on by default, so the editor draws the same shells play
	 * can turn on. Play ignores it: bShowGravityRange or skkb.Expressway.ShowFields decides there.
	 */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	bool bShowGravityRangeInEditor = true;

	/**
	 * The warp gate ring mesh: front on local +Y, wearing the materials the mesh assigns, coloured by
	 * WarpGateColorsA / WarpGateColorsB. Set
	 * WarpGateMeshOpeningRadiusCm to its opening radius.
	 */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> WarpGateRingMesh;

	/**
	 * The ring mesh opening radius in its own units, cm. Set this to match a replacement mesh; 0 or below and NaN
	 * use 368 cm.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look", meta = (ClampMin = "1"))
	float WarpGateMeshOpeningRadiusCm = 371.41f;

	/** Multiplies the ring's size per mesh axis after the opening fit: X width, Y thickness, Z height. 0 or below uses 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look")
	FVector WarpGateRingSizeScale = FVector(0.83, 0.83, 0.82);

	/** Gate A's neon colours: each slot wears a dynamic instance of the mesh's own material with these colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look")
	FExpresswayWarpGateColors WarpGateColorsA;

	/** Gate B's neon colours: each slot wears a dynamic instance of the mesh's own material with these colours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look")
	FExpresswayWarpGateColors WarpGateColorsB;

	/**
	 * The tunnel wall's material: unlit, translucent and two-sided, made of light only (comets, rails, thick lines, rings
	 * and a haze), computed from the world position between the gates. One MID of it is shared by the wall and both tunnel funnels. Clearing it hides
	 * the tunnel (the wall and both funnels).
	 */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> TunnelWallMaterial;

	/**
	 * How bell-shaped the drawn funnel entrances are: the radius leaves the tube as u^TunnelFunnelFlare, with u = 1 at
	 * the gate and 0 at the mouth. 1 is the straight taper the ride's corridor edge reads; 3 is the default trombone
	 * bell (flat where it meets the tube, flaring harder toward the gate); higher flares harder at the gate. Values
	 * below 1 read as 1.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look", meta = (ClampMin = "1", UIMax = "6"))
	float TunnelFunnelFlare = 3.f;

	/**
	 * The tunnel's first colour. Each line of the wall takes one of the two colours: about 85 % of the lines are this
	 * one at gate A, half and half in the middle, and about 85 % are TunnelColorB at gate B.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look")
	FLinearColor TunnelColorA = FLinearColor(0.10f, 0.55f, 1.0f, 1.0f);

	/** The tunnel's second colour: the majority of the lines at gate B, the far end (see TunnelColorA). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look")
	FLinearColor TunnelColorB = FLinearColor(1.0f, 0.40f, 0.55f, 1.0f);

	/**
	 * How much the lines of the wall hide what is behind them: 0 hides the whole tunnel, 1 makes the lines solid. It
	 * does not set the brightness; TunnelGlow does.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float TunnelOpacity = 0.3f;

	/** How brightly the whole wall burns: comets, rails, thick lines, rings and haze. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelGlow = 1.2f;

	/**
	 * How many comet lines run around the tunnel: 120 primary lines at 1, their spacing growing with the radius; the
	 * default 0.3 draws 36.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelStreakDensity = 0.3f;

	/** How brightly the wall's small sparkles twinkle: 0 removes them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelSparkleDensity = 1.f;

	/** How far past a gate, in metres, the camera layer is fully on: about 0.2 s at 372 m/s. 0 makes it a step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelGateFadeM = 80.f;

	/** How far inside the tunnel wall, in metres, the camera layer is fully on. 0 makes it a step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelWallFadeM = 10.f;

	/**
	 * How many streaks the camera layer spawns a second at full strength; the sparkles emitter reads the same rate
	 * with a spawn probability of 0.2, adding about a fifth more.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelStreaksPerSecond = 600.f;

	/** How strong the camera's vignette gets inside the tunnel, 0 to 2; the base is the camera's own value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0", ClampMax = "2"))
	float TunnelVignette = 0.9f;

	/** How strong the camera's scene-colour fringe gets inside the tunnel, 0 to 5; the base is the camera's own value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0", ClampMax = "5"))
	float TunnelFringe = 2.f;

private:
	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TunnelWall;

	UPROPERTY(Transient, VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UProceduralMeshComponent> TunnelFunnelA;

	UPROPERTY(Transient, VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UProceduralMeshComponent> TunnelFunnelB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> GateFieldSphereA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> GateFieldSphereB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TubeFieldCylinder;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TubeFieldEndSphereA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TubeFieldEndSphereB;

	/** The editor's shape-handle marker: the visualizer binds to it and draws and drags the five shape values. */
	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<USKKBExpresswayShapeHandles> ShapeHandles;

	/** Which gravity-range shells the last placement could draw; the switch shows only these. */
	uint32 FieldShellMask = 0;

	/** Applies the actor's look assets to every drawing component the expressway owns. */
	void ApplyLookAssets();

	/** Places the warp gates, the tunnel and the field shells from one FShape. */
	void PlaceTubeMesh();

	/** Places the two warp gates from the shape; only a degenerate shape (no gate to stand one on) hides them. */
	void PlaceWarpGates(const SKKBExpresswayMath::FShape& Shape);

	/**
	 * Places the translucent tunnel wall and its two power flares from the shape values PlaceTubeMesh just computed,
	 * and feeds the one MID they share from the shape and the Tunnel* numbers. The flares run to the half-length
	 * funnel clamp; no tunnel material hides the whole tunnel. No switch hides it otherwise.
	 */
	void PlaceTunnel(const SKKBExpresswayMath::FShape& Shape, const FVector& Axis,
		const FExpresswayTubeSpan& TubeSpan, const double GateDistanceCm, const double FunnelClampCm,
		const double TubeRadiusCm);

	/**
	 * Shows the shells the last placement could draw: in a game world when bShowGravityRange or the cvar asks for
	 * them, in a non-game world when bShowGravityRangeInEditor or bShowGravityRange does.
	 */
	void UpdateFieldVisibility();

	/** Draws the gates, funnels, axis and pull fields while skkb.Expressway.Show is non-zero. Development builds only. */
	void DrawDebugShape() const;
};

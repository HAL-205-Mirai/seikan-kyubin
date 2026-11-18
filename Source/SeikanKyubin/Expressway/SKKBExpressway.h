#pragma once

#include "CoreMinimal.h"
#include "Expressway/ExpresswayMath.h"
#include "GameFramework/Actor.h"
#include "SKKBExpressway.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class USKKBExpresswayShapeHandles;
class USKKBExpresswayTuning;

/** The drawn tube's span, from PlaceTubeMesh to PlaceTunnel (defined in SKKBExpressway.cpp). */
struct FExpresswayTubeSpan;

/**
 * One expressway: two gates the planner drags in the level, its own shape (gate, funnel and tube sizes), a tube drawn
 * between them from an open cylinder, and the tuning asset holding its feel. Crash-test markers line the tube every
 * MarkerSpacingM. The ride reads GetShape() and GetTuning().
 *
 * The real look is a Polyfork warp gate standing at each gate, front away from the tube, and a translucent tunnel
 * wall with a conical entrance from each gate; the camera layer inside it (streaks, a vignette and a scene-colour
 * fringe) lives on the ship's TunnelFx. The gates are in the actor's own frame, in centimetres, so moving or turning
 * the actor moves the whole expressway.
 *
 * The drawn tube spans the same funnel-clamped section the corridor math reads: from the first funnel's mouth to the
 * second's, at the tube radius. A ring marks each gate, an open cone draws each funnel from the gate radius to the
 * tube radius, and bShowGravityRange (or skkb.Expressway.ShowFields) adds translucent shells over the two gate fields
 * and the tube's capsule. All of it is placed from the same FShape as the tube and the markers.
 *
 * The drawn tube, markers, rings and funnels are the debug look: the editor viewport draws them while
 * bShowDebugLookInEditor is on, while play hides them unless bShowDebugLookInGame or skkb.Expressway.ShowDebugLook
 * asks for them. The gravity-range shells keep their own switch.
 */
UCLASS()
class SEIKANKYUBIN_API ASKKBExpressway : public AActor
{
	GENERATED_BODY()

public:
	ASKKBExpressway();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The feel this expressway reads: the Tuning asset, or the class defaults when it is null. */
	const USKKBExpresswayTuning& GetTuning() const;

	/** The gates in world centimetres and this actor's shape sizes converted to centimetres. */
	SKKBExpresswayMath::FShape GetShape() const;

	/** The drawn tube; OnConstruction places it from the funnel and tube radii. */
	UStaticMeshComponent* GetTubeMesh() const { return TubeMesh; }

	/** The ring drawn at gate 0 (A) or 1 (B), at the gate and facing along the axis. */
	UStaticMeshComponent* GetGateRing(int32 GateIndex) const { return GateIndex == 0 ? GateRingA.Get() : GateRingB.Get(); }

	/**
	 * The Polyfork warp gate's ring at gate 0 (A) or 1 (B): the real gate, scaled to the gate radius and facing away
	 * from the tube. The dish parts hang from its sockets.
	 */
	UStaticMeshComponent* GetWarpGate(int32 GateIndex) const { return GateIndex == 0 ? WarpGateA.Get() : WarpGateB.Get(); }

	/** The warp gate's dish-yaw (radar turntable) at gate 0 (A) or 1 (B), seated on the ring's DishYaw socket. */
	UStaticMeshComponent* GetWarpGateDishYaw(int32 GateIndex) const
	{
		return GateIndex == 0 ? WarpGateDishYawA.Get() : WarpGateDishYawB.Get();
	}

	/** The warp gate's dish (radar) at gate 0 (A) or 1 (B), seated on the dish-yaw's DishTilt socket. */
	UStaticMeshComponent* GetWarpGateDishTilt(int32 GateIndex) const
	{
		return GateIndex == 0 ? WarpGateDishTiltA.Get() : WarpGateDishTiltB.Get();
	}

	/** The funnel mesh at gate 0 (A) or 1 (B): one open cone section, or none when there is no funnel to draw. */
	UProceduralMeshComponent* GetFunnelMesh(int32 GateIndex) const
	{
		return GateIndex == 0 ? FunnelA.Get() : FunnelB.Get();
	}

	/** The translucent tunnel wall spanning the tube: the real look's wall, the debug tube's open cylinder. */
	UStaticMeshComponent* GetTunnelWall() const { return TunnelWall; }

	/** The tunnel's funnel cone at gate 0 (A) or 1 (B), or none when there is no tunnel funnel to draw. */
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

	/** The crash-test marker instances the last placement made: eight per station (four when a marker this wide has no inside position), zero when the tube is hidden. */
	int32 GetMarkerCount() const;

	/**
	 * Shows or hides the gravity-range shells at once and records the choice in bShowGravityRange. The shells also
	 * show while skkb.Expressway.ShowFields is non-zero.
	 */
	UFUNCTION(BlueprintCallable, Category = "Expressway|Look")
	void SetShowGravityRange(bool bShow);

	/**
	 * Shows the debug look in play: the drawn tube, its crash-test markers, the gate rings and the funnels. Off by
	 * default, so PIE and the packaged game show only the real look; the editor viewport keeps drawing it. The
	 * skkb.Expressway.ShowDebugLook console variable shows it in play too, in every build, while it is non-zero.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	bool bShowDebugLookInGame = false;

	/**
	 * Shows the debug look in the editor viewport; off leaves only the real look. Play uses bShowDebugLookInGame.
	 * The editor viewport's Game View (G) shows what play shows, so it hides the debug look unless
	 * bShowDebugLookInGame is on.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	bool bShowDebugLookInEditor = true;

	/**
	 * Shows or hides the debug look in play at once and records the choice in bShowDebugLookInGame.
	 * skkb.Expressway.ShowDebugLook shows it too.
	 */
	UFUNCTION(BlueprintCallable, Category = "Expressway|Look")
	void SetShowDebugLookInGame(bool bShow);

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

	/** The mesh the tube is drawn with: an open cylinder 100 cm across and 100 cm tall along its local Z. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> TubeMeshAsset;

	/** The tube's material: unlit and two-sided, so the inside and the outside both show it. The funnels reuse it. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> TubeMaterial;

	/** The crash-test markers' material: unlit, two-sided and masked by the marker texture. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> MarkerMaterial;

	/** The gate rings' mesh: a torus around local Z, major radius 50 cm, minor radius 1 cm. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> GateRingMesh;

	/** The gate rings' material: unlit and emissive, with a Color vector parameter. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> GateMaterial;

	/** The gravity-range shells' material: unlit, translucent and two-sided, with Color and Opacity parameters. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> FieldMaterial;

	/**
	 * Shows the gravity range in the editor and in play: a translucent sphere over each gate and the tube field's
	 * capsule, each sized to the larger of its field radius and its gate/tube radius - the region the math pulls from
	 * (a field smaller than its radius still pulls out to the radius). The skkb.Expressway.ShowFields console variable
	 * shows them too, while it is non-zero.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	bool bShowGravityRange = false;

	/** A station of crash-test markers every this many metres along the tube, measured from the first mouth. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look", meta = (ClampMin = "1", UIMin = "1"))
	float MarkerSpacingM = 150.f;

	/** How far across one crash-test marker is, m; 0 hides every marker. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	float MarkerSizeM = 8.f;

	/** The Polyfork warp gate's ring mesh: opening radius 368 cm, front (status lamps and dish) on local +Y. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> WarpGateRingMesh;

	/** The warp gate's dish-yaw mesh: the radar turntable, seated on the ring's DishYaw socket. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> WarpGateDishYawMesh;

	/** The warp gate's dish mesh: the radar dish, seated on the dish-yaw's DishTilt socket. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UStaticMesh> WarpGateDishTiltMesh;

	/** The ring's energy band material (slot 1); its MID takes the WarpGate colour, intensity and pulse numbers. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> WarpGateEnergyMaterial;

	/** The ring's status lamp material (slot 2); its MID takes the WarpGate colour, intensity and pulse numbers. */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> WarpGateLampMaterial;

	/**
	 * The tunnel wall's material: unlit, translucent and two-sided, its nebula, streaks and sparkles computed from the
	 * world position between the gates. One MID of it is shared by the wall and both tunnel funnels. Clearing it hides
	 * the tunnel (the wall and both funnels).
	 */
	UPROPERTY(EditAnywhere, Category = "Expressway|Look")
	TObjectPtr<UMaterialInterface> TunnelWallMaterial;

	/** The tunnel's colour at gate A, the near end (the target image's cyan-blue). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	FLinearColor TunnelColorA = FLinearColor(0.10f, 0.55f, 1.0f, 1.0f);

	/** The tunnel's colour at gate B, the far end (the target image's pink-orange). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	FLinearColor TunnelColorB = FLinearColor(1.0f, 0.40f, 0.55f, 1.0f);

	/** How opaque the wall gets where its haze is densest: 0 invisible, 1 solid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float TunnelOpacity = 0.3f;

	/** How brightly the wall's nebula, streaks and sparkles burn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelGlow = 1.5f;

	/**
	 * How many light streaks run around the tunnel: 120 whole bands at 1, their spacing growing with the radius; the
	 * default 0.25 draws 30.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float TunnelStreakDensity = 0.25f;

	/** How brightly the wall's small sparkles twinkle: 0 leaves the haze alone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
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

	/** How fast the two dishes spin, degrees per second about each dish-yaw's local Z. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float WarpGateDishSpinDegS = 20.f;

	/**
	 * The dishes' fixed tilt, degrees about the dish's local X, opening raised toward the ring's +Z: 0 level with the
	 * tube, 50 the design's limit where the dish starts to hit the mount.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0", ClampMax = "50"))
	float WarpGateDishTiltDeg = 25.f;

	/** The ring's energy band glow colour (the Polyfork night cyan by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	FLinearColor WarpGateEnergyColor = FLinearColor(0.0685f, 0.6584f, 0.6584f, 1.f);

	/** The ring's energy band glow intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	float WarpGateEnergyIntensity = 2.f;

	/** The ring's status lamp glow colour (the Polyfork night amber by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	FLinearColor WarpGateLampColor = FLinearColor(1.f, 0.4793f, 0.0685f, 1.f);

	/** The ring's status lamp glow intensity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look")
	float WarpGateLampIntensity = 1.6f;

	/** How much the gate glow pulses: 0 steady, 1 the full sine of the glow material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0", ClampMax = "1"))
	float WarpGatePulseAmount = 0.25f;

	/** The gate glow's pulse rate, Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Expressway|Look", meta = (ClampMin = "0"))
	float WarpGatePulseHz = 0.5f;

private:
	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TubeMesh;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UInstancedStaticMeshComponent> Markers;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> GateRingA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> GateRingB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateDishYawA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateDishYawB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateDishTiltA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> WarpGateDishTiltB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UProceduralMeshComponent> FunnelA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UProceduralMeshComponent> FunnelB;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UStaticMeshComponent> TunnelWall;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
	TObjectPtr<UProceduralMeshComponent> TunnelFunnelA;

	UPROPERTY(VisibleAnywhere, Category = "Expressway")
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

	/** Draws the tube and the markers, then the rings, the funnels and the field shells, from one FShape. */
	void PlaceTubeMesh();

	/** Places the two warp gates and their dishes from the shape; they are real look, so no switch hides them. */
	void PlaceWarpGates(const SKKBExpresswayMath::FShape& Shape);

	/**
	 * Places the translucent tunnel wall and its two funnels from the shape values PlaceTubeMesh just computed, and
	 * feeds the one MID they share from the shape and the Tunnel* numbers. The funnels keep their surface at the
	 * half-length funnel clamp; no tunnel material hides the whole tunnel. Real look: no switch hides it.
	 */
	void PlaceTunnel(const SKKBExpresswayMath::FShape& Shape, const FVector& Axis, const FRotator& AxisRotation,
		const FExpresswayTubeSpan& TubeSpan, const double GateDistanceCm, const double FunnelClampCm,
		const double GateRadiusCm, const double TubeRadiusCm);

	/** Shows the shells the last placement could draw when bShowGravityRange or the cvar asks for them. */
	void UpdateFieldVisibility();

	/** Hides the placed debug parts in play unless bShowDebugLookInGame or skkb.Expressway.ShowDebugLook asks for them. */
	void UpdateDebugLookVisibility();

	/** Draws the gates, funnels, axis and pull fields while skkb.Expressway.Show is non-zero. Development builds only. */
	void DrawDebugShape() const;
};

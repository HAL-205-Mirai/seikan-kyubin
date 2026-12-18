#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Ship/Exhaust/SKKBDriftBoost.h"
#include "Ship/Exhaust/SKKBExhaustBend.h"
#include "Ship/Exhaust/SKKBExhaustColour.h"
#include "Ship/Exhaust/SKKBExhaustDrive.h"
#include "Ship/Exhaust/SKKBExhaustShape.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "SKKBExhaustFlameComponent.generated.h"

class ASKKBShipPawn;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UProceduralMeshComponent;
class USphereComponent;
class USKKBShipTuning;

/**
 * The scout's exhaust, ported from Candidate H (PORTING-H.md): the 13 flame pieces, the recessed root glow, the
 * nozzle glow billboard, five burner sparkles and one point light, all hanging under one hidden bounds sphere at
 * the ExhaustNozzle attach point. The component drives the levels with FSKKBExhaustDrive, takes the colours from
 * SKKBExhaustColour, builds the flame shape with SKKBExhaustShape whenever the drive's motion clock advances and
 * writes the materials' parameters every frame. Only a hull whose mesh has an M_Thruster slot gets it: the engine-cube fallback and editor previews do
 * not.
 */
UCLASS(ClassGroup = Ship)
class SEIKANKYUBIN_API USKKBExhaustFlameComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBExhaustFlameComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

	/** Tests and TickComponent: advances the drive (or samples the hold), then draws the frame. */
	void StepExhaust(const FSKKBExhaustInput& Input, float DeltaSeconds);

	/** Drive.Reset(), then applies the rest frame at once: every part hidden, the light off, the thruster at rest. */
	void ResetExhaust();

	/**
	 * Called by ASKKBShipPawn::ApplyShipTuning after Glow->ApplyGlow(). No-op before BeginPlay or outside a game
	 * world. Otherwise reads the hull's current mesh: eligible -> makes the parts once (or shows them again) and
	 * writes the thruster; not eligible -> hides every part and stops updating.
	 */
	void RefreshFromShip();

	/** Fixed levels, step and motion time for captures; unset = live input. Setting or clearing it redraws at once. */
	void SetHold(const TOptional<FSKKBExhaustLevels>& Hold);

	/** 1 flame pieces + root glow, 2 nozzle glow, 4 sparkles, 8 light; default 15. Masked-out parts are hidden. */
	void SetCaptureParts(int32 Mask);

	/** DebugCoverage on the piece and root-glow MIDs (the PIE geometry check captures white). */
	void SetDebugCoverage(bool bOn);

	const FSKKBExhaustLevels& GetLevels() const { return Levels; }

	/** The live turn bend in degrees, with X yawing right and Y pitching up. */
	FVector2f GetTurnBendDeg() const { return TurnBend.GetBendDeg(); }

	/** The turn bend sampled by the last rebuild. Held frames use zero. */
	FVector2f GetAppliedTurnBendDeg() const { return AppliedTurnBendDeg; }

	/** cm per prototype unit at the ship's current ModelRadiusM; the measured value before any ship exists. */
	float GetUnitsToCm() const;

	/** Eligible and parts made. */
	bool HasParts() const { return bEligible && bPartsMade; }

	/** Piece Index in prototype slot order, 0..12; null when the part was not made. */
	UProceduralMeshComponent* GetPiece(int32 Index) const;

	UProceduralMeshComponent* GetRootGlow() const { return RootGlowComponent; }
	UMaterialBillboardComponent* GetNozzleGlow() const { return NozzleGlowComponent; }
	UMaterialBillboardComponent* GetSparkle(int32 Index) const;
	UPointLightComponent* GetLight() const { return LightComponent; }
	USphereComponent* GetBoundsParent() const { return BoundsParent; }

#if WITH_DEV_AUTOMATION_TESTS
	/** UpdateMeshSection calls so far, root glow included. */
	int32 GetRebuildCountForTest() const { return RebuildCount; }
#endif

	UPROPERTY(EditDefaultsOnly, Category = "Exhaust")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Exhaust")
	TObjectPtr<UMaterialInterface> RootGlowMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Exhaust")
	TObjectPtr<UMaterialInterface> NozzleGlowMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Exhaust")
	TObjectPtr<UMaterialInterface> SparkleMaterial;

private:
	/** Where the parts are made from: the ship's numbers and its hull mesh. Null before BeginPlay or without an owner. */
	const USKKBShipTuning* GetTuning() const;
	ASKKBShipPawn* GetShip() const;
	bool IsInGameWorld() const;

	/** Makes the bounds parent and every part whose material is set, once. Logs one warning when a material is missing. */
	void MakeParts(ASKKBShipPawn& Ship, const USKKBShipTuning& Tuning);

	/** Grows the shared sphere (x1.1 margin, never shrinks) to every built mesh's and billboard's reach. */
	void GrowBounds(const USKKBShipTuning& Tuning, float UnitsToCm,
		const FSKKBExhaustMeshData* PieceMeshes, const FSKKBExhaustMeshData* RootGlowMesh);

	/** Rebuilds the geometry when the motion time, the hold, the tuning or UnitsToCm changed; re-rolls the sparkles on a new step. */
	void UpdateRender(const USKKBShipTuning& Tuning, float UnitsToCm);

	/** Builds and uploads the visible pieces (ParallelFor) and the root glow, then keeps the shared bounds. Returns
	 *  whether a mesh section was actually submitted (an empty rest pass submits nothing). */
	bool RebuildGeometry(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Tuning, float UnitsToCm);

	/** Writes every part's live material parameters for this frame. */
	void ApplyMaterials(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Tuning, float UnitsToCm);

	/** Shows the parts this frame and the capture mask allow, and hides the rest. */
	void ApplyVisibility(const FSKKBExhaustFrame& Frame, const USKKBShipTuning& Tuning);

	/** Hides every part and turns the light off. */
	void HideAllParts();

	/** The thruster plate's intensity and colour from the old PR's rule, on this frame's levels. */
	void WriteThruster(const USKKBShipTuning& Tuning);

	/** Rebuilds the nozzle-glow and sparkle billboards' elements when their fixed size changes. */
	void ResizeBillboards(const USKKBShipTuning& Tuning, float UnitsToCm);

	/** The nozzle glow's half extent in cm (the billboard element's BaseSize). */
	static float NozzleGlowHalfExtentCm(const USKKBShipTuning& Tuning, float UnitsToCm);

	/** The sparkles' fixed half extent in cm. */
	static float SparkleHalfExtentCm(const USKKBShipTuning& Tuning, float UnitsToCm);

	/** Sets UnitsToCm on Mid when the material exposes it; returns whether it does. */
	static bool SetUnitsToCmIfExposed(UMaterialInstanceDynamic* Mid, float UnitsToCm);

	/** The prototype's draw rank of piece Index: 2, then tiers 2, 3, 1, 0 (Global Constraints, "Draw order"). */
	static int32 PieceRank(int32 Index);

	/** The drive's smoothed levels, its motion clock and its 30 Hz sparkle step. */
	FSKKBExhaustDrive Drive;
	FSKKBExhaustLevels Levels;

	FSKKBExhaustBend TurnBend;
	FVector2f AppliedTurnBendDeg = FVector2f::ZeroVector;
	FQuat PreviousNozzleRotation = FQuat::Identity;
	bool bHasPreviousNozzleRotation = false;

	/** Fixed levels, step and motion time for captures, when set. */
	TOptional<FSKKBExhaustLevels> Hold;

	/** The 30 Hz roll whose sparkles every frame uses, and the frame the geometry and materials were last built from. */
	FSKKBExhaustRoll SparkleRoll;
	FSKKBExhaustFrame DrawnFrame;
	FSKKBExhaustColours Colours;

	/** The drift boost's tint this frame, taken from the ship's USKKBDriftBoostComponent; Level 0 when there is none. */
	SKKBDriftBoost::FFlameTint BoostTint;

	double LastRenderedMotionTimeS = -1.0;
	uint32 LastSparkleStep = MAX_uint32;
	/**
	 * The tuning object the geometry was built from: a replacement with the same version and units must redraw. Weak
	 * (index and serial), not an address: a collected tuning's slot can be reused by a new one, and a stale or
	 * different object counts as replaced.
	 */
	TWeakObjectPtr<const USKKBShipTuning> LastTuning;
	uint32 LastTuningEditVersion = MAX_uint32;
	float LastUnitsToCm = -1.f;

	/** The last fixed sizes written to the billboards, so SetElements runs only when they change. */
	float LastNozzleGlowHalfCm = -1.f;
	float LastSparkleHalfCm = -1.f;
	float LastLightRadiusCm = -1.f;
	float LastLightOffsetCm = -1.f;

	/** True once each material's MIDs are known to expose UnitsToCm (the flame material does; the others do not). */
	bool bPieceMidsExposeUnitsToCm = false;
	bool bRootGlowMidExposesUnitsToCm = false;
	bool bNozzleGlowMidExposesUnitsToCm = false;
	bool bSparkleMidsExposeUnitsToCm = false;

	int32 CaptureMask = 15;
	bool bDebugCoverage = false;

	bool bBegunPlay = false;
	bool bPartsMade = false;
	bool bEligible = false;
	bool bForceRebuild = true;
	bool bWarnedMissingMaterials = false;

	/** UpdateMeshSection calls so far; the rebuild tests read it. */
	int32 RebuildCount = 0;

	UPROPERTY(Transient)
	TObjectPtr<USphereComponent> BoundsParent;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> PieceComponents;

	UPROPERTY(Transient)
	TObjectPtr<UProceduralMeshComponent> RootGlowComponent;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> NozzleGlowComponent;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> SparkleComponents;

	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> LightComponent;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PieceMids;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RootGlowMid;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> NozzleGlowMid;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> SparkleMids;
};

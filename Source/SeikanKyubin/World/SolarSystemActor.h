#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SolarSystemActor.generated.h"

class AOrbitActor;
class APlanetActor;
class USceneComponent;
class USolarSystemPreset;

/**
 * Drives the orbits and planets of one solar system. Each planet resolves its own orbit reference,
 * so this actor only recomputes derived state and owns the explicit preset workflow. Nothing here
 * applies a preset from construction or BeginPlay.
 */
UCLASS(Blueprintable)
class SEIKANKYUBIN_API ASolarSystemActor : public AActor
{
	GENERATED_BODY()

public:
	ASolarSystemActor();

	/** Turns off gravity on the player ship as it spawns, before its first physics step. */
	UPROPERTY(EditAnywhere, Category="Solar System") bool bDisableShipGravity = true;

	/** The preset the editor workflow reads. No code path applies it on its own. */
	UPROPERTY(EditAnywhere, Category="Solar System") TObjectPtr<USolarSystemPreset> Preset;

	UPROPERTY(VisibleAnywhere, Category="Solar System") TObjectPtr<USceneComponent> Root;

	UPROPERTY(EditAnywhere, Category="Solar System") TArray<TObjectPtr<AOrbitActor>> Orbits;
	UPROPERTY(EditAnywhere, Category="Solar System") TArray<TObjectPtr<APlanetActor>> Planets;

	/** The central body. It has no orbit and stays at the system origin. */
	UPROPERTY(EditAnywhere, Category="Solar System") TObjectPtr<APlanetActor> Star;

	/** Redraws every ring and re-places every planet. Never spawns or destroys. */
	UFUNCTION(BlueprintCallable, Category="Solar System") void Rebuild();

	/** Updates the actors the preset matches by id and creates the missing ones. Never deletes. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Solar System") void ApplyPreset();

	/**
	 * Writes the preset values over the matched actors only and carries the preset's gravity switch
	 * onto this actor. Creates nothing.
	 */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Solar System") void ResetToPreset();

	/** Re-runs the generator with the preset seed and writes the result into the matched actors. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Solar System") void RegenerateProcedural();

	/** Recomputes derived state only. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Solar System") void RefreshVisuals();

	/** Logs the assembly problems: duplicate ids, null references, degenerate normals, boundary. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category="Solar System") void ValidateSystem();

	/** Redraws every ring and re-places every planet. Writes no authored field. */
	void RefreshDerived();

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

#if WITH_EDITOR
	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditUndo() override;
#endif

private:
	/** True while RefreshDerived() runs, so a construction pass that re-enters it cannot recurse. */
	bool bIsRefreshing = false;

	/** True once a broken assembly reported, so the message is not repeated per construction pass. */
	bool bReportedIncompleteLayout = false;

	/** The body the last refresh marked as the star, so the flag can be cleared when the reference moves. */
	UPROPERTY(Transient) TObjectPtr<APlanetActor> PreviousStar;

	bool HasCompleteLayout() const;
	void DisableShipGravity();

	/**
	 * Derives the star role from the Star reference: the flag, and the appearance rebuilt by the
	 * star's own refresh. No other body is ever marked, and the radii are written only by the
	 * preset workflow.
	 */
	void ApplyStarRole();

	/** Shared by ApplyPreset() and ResetToPreset(), which differ only in creating missing actors. */
	void WritePresetToMatchedActors(bool bCreateMissing, const TCHAR* OperationName);

	AOrbitActor* FindOrbitById(FName OrbitId) const;
	APlanetActor* FindPlanetById(FName PlanetId) const;
	AOrbitActor* SpawnOrbitActor();
	APlanetActor* SpawnPlanetActor();

	/** The boundary the preset declares, or the default one when no preset is assigned. */
	float WorldBoundary() const;

	/** Each ValidateSystem() section logs its own findings and returns how many it found. */
	int32 ReportDuplicateIds() const;
	int32 ReportBrokenReferences() const;
	int32 ReportGeometryIssues() const;
};

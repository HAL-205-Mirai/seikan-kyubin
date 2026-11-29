#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StellarSystemActor.generated.h"

class APlanet;
class AStar;
class AStellarOrbitActor;
class UStellarSystemDefinition;

UCLASS()
class SEIKANKYUBIN_API AStellarSystemActor : public AActor
{
	GENERATED_BODY()

public:
	AStellarSystemActor();

	/** The data the bodies are derived from. A game world builds them once, before BeginPlay; set this before FinishSpawning when spawning at runtime. */
	UPROPERTY(EditAnywhere, Category="Stellar System") TObjectPtr<UStellarSystemDefinition> Definition;

	void RebuildBodies();
	void DestroyBodies();
	APlanet* FindPlanet(FName PlanetId) const;
	/** The planet PlanetId of the system whose definition asset is named SystemId, in any system actor of World. */
	static APlanet* FindPlanetInWorld(const UWorld* World, FName SystemId, FName PlanetId);
	AStellarOrbitActor* FindOrbit(FName OrbitId) const;
	AStar* FindStar(FName StarId) const;
	const TMap<FName, TObjectPtr<APlanet>>& GetPlanets() const { return PlanetsById; }

protected:
	virtual void PostRegisterAllComponents() override;
	virtual void PreInitializeComponents() override;
	virtual void UnregisterAllComponents(bool bForReregister = false) override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
	virtual void PostEditUndo() override;
	virtual void PostEditMove(bool bFinished) override;
#endif

private:
	// A duplicated system must never destroy bodies referenced by the original system's registry.
	UPROPERTY(Transient, DuplicateTransient, NonTransactional, VisibleInstanceOnly, Category="Bodies") TMap<FName, TObjectPtr<APlanet>> PlanetsById;
	UPROPERTY(Transient, DuplicateTransient, NonTransactional, VisibleInstanceOnly, Category="Bodies") TMap<FName, TObjectPtr<AStellarOrbitActor>> OrbitsById;
	UPROPERTY(Transient, DuplicateTransient, NonTransactional, VisibleInstanceOnly, Category="Bodies") TMap<FName, TObjectPtr<AStar>> StarsById;
	bool bRebuilding = false;
};

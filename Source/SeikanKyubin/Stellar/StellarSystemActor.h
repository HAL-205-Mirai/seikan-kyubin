#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Stellar/StellarReadSet.h"
#include "StellarSystemActor.generated.h"

class APlanet;
class AStar;
class AStellarOrbitActor;
class UPlanetAttributeDefinition;
class UStellarSystemDefinition;
struct FPlanetAttributes;

UCLASS()
class SEIKANKYUBIN_API AStellarSystemActor : public AActor
{
	GENERATED_BODY()

public:
	AStellarSystemActor();

	/** The data the bodies are derived from. A game world builds them once, before BeginPlay; set this before FinishSpawning when spawning at runtime. */
	UPROPERTY(EditAnywhere, Category="Stellar System") TObjectPtr<UStellarSystemDefinition> Definition;
	UPROPERTY(EditAnywhere, Category="Stellar System") TObjectPtr<UPlanetAttributeDefinition> PlanetAttributes;

	void RebuildBodies();
	void DestroyBodies();
	APlanet* FindPlanet(FName PlanetId) const;
	/** The planet PlanetId of the system whose definition asset is named SystemId, in any system actor of World. */
	static APlanet* FindPlanetInWorld(const UWorld* World, FName SystemId, FName PlanetId);
	/** The display name of planet PlanetId in the system whose definition asset is named SystemId; PlanetId as text when it has none or the system is not in World. */
	static FText FindPlanetDisplayNameInWorld(const UWorld* World, FName SystemId, FName PlanetId);
	AStellarOrbitActor* FindOrbit(FName OrbitId) const;
	AStar* FindStar(FName StarId) const;
	/** The attributes row of PlanetId; null without a PlanetAttributes asset or a row. */
	const FPlanetAttributes* FindPlanetAttributes(FName PlanetId) const;
	const TMap<FName, TObjectPtr<APlanet>>& GetPlanets() const { return PlanetsById; }
#if WITH_EDITOR
	/** True when a change to Object needs a rebuild: RebuildBodies read it, read something that contains it, or read the class whose defaults it is in. */
	bool DependsOn(const UObject* Object) const;
#endif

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
#if WITH_EDITOR
	StellarReadSet::FReadObjects ReadObjects;
#endif
};

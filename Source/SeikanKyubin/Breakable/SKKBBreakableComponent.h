#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "SKKBBreakableComponent.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;
class UPrimitiveComponent;

/** Who broke a breakable, where, and how fast they were going. */
USTRUCT(BlueprintType)
struct SEIKANKYUBIN_API FSKKBBreakContext
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Breakable")
	TWeakObjectPtr<AActor> Breaker;

	/** Where the break happened, in cm. */
	UPROPERTY(BlueprintReadOnly, Category = "Breakable")
	FVector PointCm = FVector::ZeroVector;

	/** The breaker's velocity at the break, in cm/s. */
	UPROPERTY(BlueprintReadOnly, Category = "Breakable")
	FVector BreakerVelocityCmS = FVector::ZeroVector;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSKKBBrokenSignature, USKKBBreakableComponent*, Breakable,
	const FSKKBBreakContext&, Context);

/**
 * One breakable body: the component owns what a break changes, so the actor's own class stays free of it. Its
 * collider is made a query-only, response-ignoring primitive on the Breakable object channel (ConfigureCollider);
 * the breaker finds it by an object-type sweep and never by physics or overlap events. A break hides the owner over
 * FadeSeconds and broadcasts OnBroken; a broken body stays broken until Restore.
 */
UCLASS(ClassGroup = SKKB, meta = (BlueprintSpawnableComponent))
class SEIKANKYUBIN_API USKKBBreakableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USKKBBreakableComponent();

	/** The object channel a collider answers to; DefaultEngine.ini names it Breakable. */
	static constexpr ECollisionChannel CollisionChannel = ECC_GameTraceChannel2;

	/** The collision profile ConfigureCollider gives the collider; DefaultEngine.ini defines it. */
	static const FName ProfileName;

	/** Native notification before any OnBroken listener can remove the owner. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FBreakRecorded, AActor*);
	static FBreakRecorded OnBreakRecorded;

	/**
	 * The primitive a break switches off and hides. Unset means the owner's primitive with the largest bounds
	 * sphere radius, so the actor needs no extra collider when its own largest part is the one to hit.
	 */
	UPROPERTY(EditAnywhere, Category = "Breakable",
		meta = (UseComponentPicker, AllowedClasses = "/Script/Engine.PrimitiveComponent"))
	FComponentReference Collider;

	/** How long the owner takes to shrink to nothing when it breaks; 0 hides it at once. */
	UPROPERTY(EditAnywhere, Category = "Breakable", meta = (ClampMin = "0", Units = "s"))
	float FadeSeconds = 0.f;

	/** The burst a break plays at the break point; null plays nothing. */
	UPROPERTY(EditAnywhere, Category = "Breakable|Burst")
	TObjectPtr<UNiagaraSystem> BurstSystem;

	/** What share of the breaker's velocity the shards, dust and chunks inherit. */
	UPROPERTY(EditAnywhere, Category = "Breakable|Burst", meta = (ClampMin = "0"))
	float InheritVelocityScale = 0.3f;

	/** Chunk size as a fraction of the collider radius. */
	UPROPERTY(EditAnywhere, Category = "Breakable|Burst", meta = (ClampMin = "0"))
	float ChunkSizeScale = 0.4f;

	/** Inclusive range of chunk counts per break. */
	UPROPERTY(EditAnywhere, Category = "Breakable|Burst")
	FInt32Interval ChunkCountRange = FInt32Interval(3, 5);

	/** The colour of the shards, dust and chunks; the asteroid sets it from its look's BurstColor. */
	UPROPERTY(EditAnywhere, Category = "Breakable|Burst")
	FLinearColor BurstColor = FLinearColor(0.222f, 0.174f, 0.155f);

	/** Marks the owner broken and starts the fade; false, and nothing changed, when it is already broken. */
	UFUNCTION(BlueprintCallable, Category = "Breakable")
	bool Break(const FSKKBBreakContext& Context);

	/** Undoes a break: the owner is shown again at the scale it broke at, and its collider answers queries again. */
	UFUNCTION(BlueprintCallable, Category = "Breakable")
	void Restore();

	UFUNCTION(BlueprintPure, Category = "Breakable")
	bool IsBroken() const { return bBroken; }

	/** The primitive Break switches off; null before BeginPlay, or when the owner has no primitive. */
	UPrimitiveComponent* GetCollider() const { return ColliderPrimitive.Get(); }

	/** The burst the last break played; null when nothing has broken, or the break had no system. The burst is
	 *  owned by the world, not by the broken actor, so it outlives the actor's fade and a belt rebuild. */
	UFUNCTION(BlueprintPure, Category = "Breakable|Burst")
	UNiagaraComponent* GetLastBurst() const { return LastBurst.Get(); }

#if WITH_DEV_AUTOMATION_TESTS
	/** Prepare parameters without activating, so headless tests can inspect and destroy the component. */
	void SetBurstSetupOnlyForTest(bool bSetupOnly) { bBurstSetupOnlyForTest = bSetupOnly; }
#endif

	/** Breakable, Context: one break, after the collider went off and the fade (if any) started. */
	UPROPERTY(BlueprintAssignable, Category = "Breakable")
	FSKKBBrokenSignature OnBroken;

	/**
	 * Makes a primitive a breakable's collider: the SKKBBreakable profile (QueryOnly, object type Breakable, every
	 * response Ignore) and no overlap events. An actor whose root simulates physics needs a dedicated collider: this
	 * turns the chosen primitive query-only.
	 */
	static void ConfigureCollider(UPrimitiveComponent& Collider);

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** The primitive Collider names, or the owner's largest when it names none. */
	UPrimitiveComponent* ResolveCollider() const;

	/** Creates the burst component at the break point, hands it the numbers, and starts it. */
	void SpawnBurst(const FSKKBBreakContext& Context, float RadiusCm);

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LastBurst;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> ColliderPrimitive;

	/** The root scale when the break started; Restore and the fade both return to it. */
	FVector FadeStartScale = FVector::OneVector;

	float FadeElapsedS = 0.f;
	bool bBroken = false;

	/** True only while the fade runs; the component ticks no other time. */
	bool bFading = false;
#if WITH_DEV_AUTOMATION_TESTS
	bool bBurstSetupOnlyForTest = false;
#endif
};

#include "Breakable/SKKBBreakableComponent.h"

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"
#include "NiagaraComponent.h"
#include "NiagaraComponentSettings.h"
#include "NiagaraSystem.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogSKKBBreakable, Log, All);

namespace
{
	/** The owner's primitive with the largest bounds sphere: the part of the actor a break should hide. */
	UPrimitiveComponent* FindLargestBreakableCollider(const AActor& InActor)
	{
		UPrimitiveComponent* Largest = nullptr;
		float LargestRadius = -1.f;
		TInlineComponentArray<UPrimitiveComponent*> Primitives;
		InActor.GetComponents(Primitives);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			if (Primitive->Bounds.SphereRadius > LargestRadius)
			{
				LargestRadius = Primitive->Bounds.SphereRadius;
				Largest = Primitive;
			}
		}
		return Largest;
	}
}

const FName USKKBBreakableComponent::ProfileName(TEXT("SKKBBreakable"));
USKKBBreakableComponent::FBreakRecorded USKKBBreakableComponent::OnBreakRecorded;

USKKBBreakableComponent::USKKBBreakableComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	// Only a fade ticks: Break starts it, and it stops when the fade is over.
	PrimaryComponentTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> BurstAsset(
		TEXT("/Game/FX/Break/NS_SKKBBreakBurst.NS_SKKBBreakBurst"));
	BurstSystem = BurstAsset.Object;
}

void USKKBBreakableComponent::BeginPlay()
{
	Super::BeginPlay();

	ColliderPrimitive = ResolveCollider();
	if (UPrimitiveComponent* Primitive = ColliderPrimitive.Get())
	{
		ConfigureCollider(*Primitive);
		if (bBroken)
		{
			Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	else
	{
		UE_LOG(LogSKKBBreakable, Warning, TEXT("Breakable on '%s' found no primitive collider"),
			GetOwner() ? *GetOwner()->GetName() : TEXT("no owner"));
	}
}

void USKKBBreakableComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bFading)
	{
		return;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		bFading = false;
		SetComponentTickEnabled(false);
		return;
	}

	FadeElapsedS += DeltaTime;
	const float Alpha = FMath::Clamp(FadeElapsedS / FadeSeconds, 0.f, 1.f);
	Owner->SetActorScale3D(FMath::Lerp(FadeStartScale, FVector::ZeroVector, Alpha));
	if (Alpha >= 1.f)
	{
		bFading = false;
		Owner->SetActorHiddenInGame(true);
		SetComponentTickEnabled(false);
	}
}

bool USKKBBreakableComponent::Break(const FSKKBBreakContext& Context)
{
	if (bBroken)
	{
		return false;
	}

	bBroken = true;
	OnBreakRecorded.Broadcast(GetOwner());

	// R is the collider's bounds sphere: the same radius the breaker swept against. Read it before hiding.
	const float RadiusCm = ColliderPrimitive ? ColliderPrimitive->Bounds.SphereRadius : 0.f;

	if (UPrimitiveComponent* Primitive = ColliderPrimitive.Get())
	{
		Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	AActor* Owner = GetOwner();
	FadeStartScale = Owner ? Owner->GetActorScale3D() : FVector::OneVector;
	FadeElapsedS = 0.f;
	bFading = false;
	if (Owner && FadeSeconds > 0.f)
	{
		bFading = true;
		SetComponentTickEnabled(true);
	}
	else if (Owner)
	{
		Owner->SetActorHiddenInGame(true);
	}

	if (BurstSystem)
	{
		SpawnBurst(Context, RadiusCm);
	}

	OnBroken.Broadcast(this, Context);
	return true;
}

void USKKBBreakableComponent::SpawnBurst(const FSKKBBreakContext& Context, const float RadiusCm)
{
	LastBurst = nullptr;
	UWorld* World = GetWorld();
	if (!World || !BurstSystem || !FNiagaraComponentSettings::IsSystemAllowedToRun(BurstSystem))
	{
		return;
	}

	// World-owned, not owned by the breaking actor: the actor hides itself at the end of its fade (at once
	// with FadeSeconds 0) and a belt rebuild destroys it, and a component it owns would stop drawing or die
	// with it. Niagara's own CreateNiagaraSystem builds a free-standing component the same way; doing it
	// here rather than with SpawnSystemAtLocation keeps it working under -nullrhi.
	UNiagaraComponent* Burst = NewObject<UNiagaraComponent>(World, NAME_None, RF_Transient);
	Burst->SetAsset(BurstSystem);
	Burst->SetAutoActivate(false);
	Burst->SetWorldLocation(Context.PointCm);
	Burst->RegisterComponentWithWorld(World);

	Burst->SetVariableLinearColor(TEXT("User.RockColor"), BurstColor);
	Burst->SetVariableFloat(TEXT("User.RockRadius"), RadiusCm);
	Burst->SetVariableVec3(TEXT("User.InheritVelocity"), Context.BreakerVelocityCmS * InheritVelocityScale);
	// Monolith's dynamic-input pins take literals only, so the asset cannot multiply User.RockRadius; the
	// sizes are computed here and sent as their own user parameters (the brief's fallback path).
	Burst->SetVariableFloat(TEXT("User.ShardSize"), 0.15f * RadiusCm);
	Burst->SetVariableFloat(TEXT("User.DustSizeStart"), 0.5f * RadiusCm);
	Burst->SetVariableInt(TEXT("User.ShardCount"), FMath::RandRange(8, 12));
	Burst->SetVariableFloat(TEXT("User.ChunkSize"), ChunkSizeScale * RadiusCm);
	Burst->SetVariableInt(TEXT("User.ChunkCount"), FMath::RandRange(ChunkCountRange.Min, ChunkCountRange.Max));
	Burst->SetAutoDestroy(true);
#if WITH_DEV_AUTOMATION_TESTS
	if (bBurstSetupOnlyForTest)
	{
		LastBurst = Burst;
		return;
	}
#endif
	Burst->Activate(true);
	LastBurst = IsValid(Burst) && Burst->IsRegistered() ? Burst : nullptr;
}

void USKKBBreakableComponent::Restore()
{
	if (!bBroken)
	{
		return;
	}

	bBroken = false;
	bFading = false;
	FadeElapsedS = 0.f;
	SetComponentTickEnabled(false);

	if (AActor* Owner = GetOwner())
	{
		Owner->SetActorHiddenInGame(false);
		Owner->SetActorScale3D(FadeStartScale);
	}

	if (UPrimitiveComponent* Primitive = ColliderPrimitive.Get())
	{
		ConfigureCollider(*Primitive);
	}
}

UPrimitiveComponent* USKKBBreakableComponent::ResolveCollider() const
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	// An unset reference is an empty one; any part of it set is left to the engine's own resolution, which handles
	// OverrideComponent, OtherActor, a property name and PathToComponent (what the component picker writes).
	const bool bReferenceUnset = !Collider.OverrideComponent.IsValid() && Collider.ComponentProperty.IsNone()
		&& Collider.PathToComponent.IsEmpty() && !Collider.OtherActor.IsValid();
	if (!bReferenceUnset)
	{
		UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Collider.GetComponent(Owner));
		if (Primitive && Primitive->GetOwner() != Owner)
		{
			UE_LOG(LogSKKBBreakable, Warning, TEXT("Collider '%s' belongs to another actor, not '%s'"),
				*GetNameSafe(Primitive), *GetNameSafe(Owner));
			return nullptr;
		}
		return Primitive;
	}
	return FindLargestBreakableCollider(*Owner);
}

void USKKBBreakableComponent::ConfigureCollider(UPrimitiveComponent& InCollider)
{
	InCollider.SetCollisionProfileName(ProfileName);
	InCollider.SetGenerateOverlapEvents(false);
}

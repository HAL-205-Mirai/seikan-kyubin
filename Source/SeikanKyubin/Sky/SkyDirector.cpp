#include "Sky/SkyDirector.h"

#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Sky/SkyBlendMath.h"
#include "Stellar/StellarSystemActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogSkyDirector, Log, All);

namespace
{
	const FName SkyWeightNames[SkyBlendMath::SlotCount] = { TEXT("SkyWeight0"), TEXT("SkyWeight1"), TEXT("SkyWeight2") };
}

ASkyDirector::ASkyDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ASkyDirector::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	const UWorld* World = GetWorld();
	if (World && !World->IsGameWorld() && Collection)
	{
		WriteEditorPreviewWeights();
	}
}

void ASkyDirector::WriteEditorPreviewWeights()
{
	const bool bShowCollectionDefaults = EditorPreviewSlot == ESkyEditorPreview::CollectionDefaults;
	const int32 PreviewSlot = static_cast<int32>(EditorPreviewSlot) - static_cast<int32>(ESkyEditorPreview::Slot0);
	for (int32 Slot = 0; Slot < SkyBlendMath::SlotCount; ++Slot)
	{
		const FCollectionScalarParameter* Parameter = Collection->GetScalarParameterByName(SkyWeightNames[Slot]);
		if (!Parameter)
		{
			continue;
		}
		const float Weight = bShowCollectionDefaults ? Parameter->DefaultValue : (Slot == PreviewSlot ? 1.f : 0.f);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, SkyWeightNames[Slot], Weight);
	}
}

void ASkyDirector::BeginPlay()
{
	Super::BeginPlay();

	if (!HasValidSetup())
	{
		SetActorTickEnabled(false);
	}
}

bool ASkyDirector::HasValidSetup() const
{
	if (!Collection)
	{
		UE_LOG(LogSkyDirector, Error, TEXT("%s: Collection is not set; the sky stays on the collection defaults."), *GetName());
		return false;
	}
	for (const FName& Name : SkyWeightNames)
	{
		if (!Collection->GetScalarParameterByName(Name))
		{
			UE_LOG(LogSkyDirector, Error, TEXT("%s: %s has no scalar %s; the sky stays on the collection defaults."),
				*GetName(), *Collection->GetName(), *Name.ToString());
			return false;
		}
	}
	if (Systems.IsEmpty() || Systems.Num() > SkyBlendMath::SlotCount)
	{
		UE_LOG(LogSkyDirector, Error, TEXT("%s: %d systems, but the sky needs 1 to %d; the sky stays on the collection defaults."),
			*GetName(), Systems.Num(), SkyBlendMath::SlotCount);
		return false;
	}
	for (int32 Slot = 0; Slot < Systems.Num(); ++Slot)
	{
		if (!Systems[Slot])
		{
			UE_LOG(LogSkyDirector, Error, TEXT("%s: Systems[%d] is not set; the sky stays on the collection defaults."), *GetName(), Slot);
			return false;
		}
	}
	return true;
}

void ASkyDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		WriteWeights(Camera->GetCameraLocation());
	}
}

void ASkyDirector::WriteWeights(const FVector& CameraLocation)
{
	TArray<double, TInlineAllocator<SkyBlendMath::SlotCount>> DistancesCm;
	for (const AStellarSystemActor* System : Systems)
	{
		DistancesCm.Add(FVector::Dist(CameraLocation, System->GetActorLocation()));
	}

	const TArray<float> Weights = SkyBlendMath::Weights(DistancesCm, TransitionLengthCm);
	for (int32 Slot = 0; Slot < SkyBlendMath::SlotCount; ++Slot)
	{
		const float Weight = Weights.IsValidIndex(Slot) ? Weights[Slot] : 0.f;
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, SkyWeightNames[Slot], Weight);
	}
}

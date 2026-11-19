#include "Sky/SkyDirector.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Sky/SkyBlendMath.h"
#include "Stellar/StellarSystemActor.h"

#if WITH_EDITOR
#include "Debug/DebugDrawService.h"
#include "DrawDebugHelpers.h"
#include "Editor.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "LevelEditorViewport.h"
#include "SceneView.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogSkyDirector, Log, All);

namespace
{
	const FName SkyWeightNames[SkyBlendMath::SlotCount] = { TEXT("SkyWeight0"), TEXT("SkyWeight1"), TEXT("SkyWeight2") };

#if WITH_EDITOR
	const FColor SlotColours[SkyBlendMath::SlotCount] = { FColor::Cyan, FColor::Magenta, FColor::Yellow };
	const FColor PairLineColour(128, 128, 128);
	const FColor EvenSplitColour = FColor::White;
	const FColor BlendEdgeColour = FColor::Orange;
	constexpr double BlendEdgeWeight = 0.05;
	constexpr float OriginPointSize = 16.f;
	constexpr float BlendPointSize = 10.f;
	constexpr float LabelLineHeight = 14.f;
#endif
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
	if (World && !World->IsGameWorld() && Collection && EditorPreviewSlot != ESkyEditorPreview::FollowViewportCamera)
	{
		WriteEditorPreviewWeights();
	}
}

bool ASkyDirector::ShouldTickIfViewportsOnly() const
{
	const UWorld* World = GetWorld();
	return World && !World->IsGameWorld();
}

void ASkyDirector::WriteEditorPreviewWeights()
{
	const bool bShowCollectionDefaults = EditorPreviewSlot == ESkyEditorPreview::CollectionDefaults;
	const int32 PreviewSlot = static_cast<int32>(EditorPreviewSlot) - static_cast<int32>(ESkyEditorPreview::Slot0);
	WrittenWeights.Init(0.f, SkyBlendMath::SlotCount);
	for (int32 Slot = 0; Slot < SkyBlendMath::SlotCount; ++Slot)
	{
		const FCollectionScalarParameter* Parameter = Collection->GetScalarParameterByName(SkyWeightNames[Slot]);
		if (!Parameter)
		{
			continue;
		}
		WrittenWeights[Slot] = bShowCollectionDefaults ? Parameter->DefaultValue : (Slot == PreviewSlot ? 1.f : 0.f);
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, SkyWeightNames[Slot], WrittenWeights[Slot]);
	}
	WriteDistanceFogColour();
}

void ASkyDirector::BeginPlay()
{
	Super::BeginPlay();

	if (const FString Problem = FindSetupProblem(); !Problem.IsEmpty())
	{
		UE_LOG(LogSkyDirector, Error, TEXT("%s: %s; the sky stays on the collection defaults."), *GetName(), *Problem);
		SetActorTickEnabled(false);
	}
}

FString ASkyDirector::FindSetupProblem() const
{
	if (!Collection)
	{
		return TEXT("Collection is not set");
	}
	for (const FName& Name : SkyWeightNames)
	{
		if (!Collection->GetScalarParameterByName(Name))
		{
			return FString::Printf(TEXT("%s has no scalar %s"), *Collection->GetName(), *Name.ToString());
		}
	}
	if (Systems.IsEmpty() || Systems.Num() > SkyBlendMath::SlotCount)
	{
		return FString::Printf(TEXT("%d systems, but the sky needs 1 to %d"), Systems.Num(), SkyBlendMath::SlotCount);
	}
	for (int32 Slot = 0; Slot < Systems.Num(); ++Slot)
	{
		if (!Systems[Slot])
		{
			return FString::Printf(TEXT("Systems[%d] is not set"), Slot);
		}
	}
	return FString();
}

void ASkyDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (GetWorld()->IsGameWorld())
	{
		TickPlay(DeltaSeconds);
		return;
	}
#if WITH_EDITOR
	TickEditor();
#endif
}

void ASkyDirector::TickPlay(float DeltaSeconds)
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera)
	{
		return;
	}
	const TArray<float> TargetWeights = TargetWeightsAt(Camera->GetCameraLocation());
	CurrentWeights = CurrentWeights.IsEmpty()
		? TargetWeights
		: SkyBlendMath::SmoothWeights(CurrentWeights, TargetWeights, BlendTimeS, DeltaSeconds);
	WriteWeights(CurrentWeights);
}

TArray<float> ASkyDirector::TargetWeightsAt(const FVector& CameraLocation) const
{
	TArray<double, TInlineAllocator<SkyBlendMath::SlotCount>> DistancesCm;
	for (const AStellarSystemActor* System : Systems)
	{
		DistancesCm.Add(FVector::Dist(CameraLocation, System->GetActorLocation()));
	}
	return SkyBlendMath::Weights(DistancesCm, TransitionLengthCm);
}

void ASkyDirector::WriteWeights(TConstArrayView<float> Weights)
{
	for (int32 Slot = 0; Slot < SkyBlendMath::SlotCount; ++Slot)
	{
		const float Weight = Weights.IsValidIndex(Slot) ? Weights[Slot] : 0.f;
		UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, SkyWeightNames[Slot], Weight);
	}
	WrittenWeights = Weights;
	WriteDistanceFogColour();
}

void ASkyDirector::WriteDistanceFogColour() const
{
	if (!DistanceFog)
	{
		return;
	}
	UExponentialHeightFogComponent* Fog = DistanceFog->GetComponent();
	const FLinearColor Colour = SkyBlendMath::AtLuminance(GetFogTint(), DistanceFogBrightness);
	// Sky weights never reach exactly 0, so the colour drifts by tiny amounts each frame; each write rebuilds the fog's render state.
	if (!Fog->FogInscatteringLuminance.Equals(Colour, 1e-5f))
	{
		Fog->SetFogInscatteringColor(Colour);
	}
}

FLinearColor ASkyDirector::GetFogTint() const
{
	return SkyBlendMath::BlendHues(WrittenWeights, FogTints);
}

#if WITH_EDITOR
void ASkyDirector::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();

	const UWorld* World = GetWorld();
	if (World && !World->IsGameWorld() && !SystemLabelsHandle.IsValid())
	{
		SystemLabelsHandle = UDebugDrawService::Register(TEXT("Editor"), FDebugDrawDelegate::CreateUObject(this, &ASkyDirector::DrawSystemLabels));
	}
}

void ASkyDirector::UnregisterAllComponents(bool bForReregister)
{
	UDebugDrawService::Unregister(SystemLabelsHandle);
	SystemLabelsHandle.Reset();
	Super::UnregisterAllComponents(bForReregister);
}

void ASkyDirector::TickEditor()
{
	if (!FindSetupProblem().IsEmpty())
	{
		return;
	}
	const FLevelEditorViewportClient* Viewport = GCurrentLevelEditingViewportClient;
	if (EditorPreviewSlot == ESkyEditorPreview::FollowViewportCamera && Viewport && Viewport->GetWorld() == GetWorld())
	{
		WriteWeights(TargetWeightsAt(Viewport->GetViewLocation()));
	}
	if (IsSelectedInEditor())
	{
		DrawBlendPoints();
	}
}

void ASkyDirector::DrawBlendPoints() const
{
	const UWorld* World = GetWorld();
	for (int32 Slot = 0; Slot < Systems.Num(); ++Slot)
	{
		DrawDebugPoint(World, Systems[Slot]->GetActorLocation(), OriginPointSize, SlotColours[Slot]);
	}

	const double BlendEdgeOffsetCm = SkyBlendMath::OffsetFromMidpointCm(BlendEdgeWeight, TransitionLengthCm);
	for (int32 First = 0; First < Systems.Num(); ++First)
	{
		for (int32 Second = First + 1; Second < Systems.Num(); ++Second)
		{
			const FVector From = Systems[First]->GetActorLocation();
			const FVector To = Systems[Second]->GetActorLocation();
			const FVector Midpoint = (From + To) * 0.5;
			const FVector Along = (To - From).GetSafeNormal();
			DrawDebugLine(World, From, To, PairLineColour);
			DrawDebugPoint(World, Midpoint, BlendPointSize, EvenSplitColour);
			DrawDebugPoint(World, Midpoint - Along * BlendEdgeOffsetCm, BlendPointSize, BlendEdgeColour);
			DrawDebugPoint(World, Midpoint + Along * BlendEdgeOffsetCm, BlendPointSize, BlendEdgeColour);
		}
	}
}

void ASkyDirector::DrawSystemLabels(UCanvas* Canvas, APlayerController* PlayerController) const
{
	const FSceneView* View = Canvas->SceneView;
	if (!IsSelectedInEditor() || !View || View->Family->Scene->GetWorld() != GetWorld() || !FindSetupProblem().IsEmpty())
	{
		return;
	}

	const TArray<float> Weights = TargetWeightsAt(View->ViewLocation);
	for (int32 Slot = 0; Slot < Systems.Num(); ++Slot)
	{
		const FVector Origin = Systems[Slot]->GetActorLocation();
		const FVector ScreenPosition = Canvas->Project(Origin);
		if (ScreenPosition.Z <= 0.0)
		{
			continue;
		}
		const int32 DistanceM = FMath::RoundToInt(FVector::Dist(View->ViewLocation, Origin) / 100.0);
		const FString Name = FString::Printf(TEXT("Slot %d  %s"), Slot, *Systems[Slot]->GetActorLabel());
		const FString Numbers = FString::Printf(TEXT("weight %.2f   distance %s m"), Weights[Slot], *FString::FormatAsNumber(DistanceM));
		Canvas->SetDrawColor(SlotColours[Slot]);
		Canvas->DrawText(GEngine->GetSmallFont(), Name, ScreenPosition.X, ScreenPosition.Y);
		Canvas->DrawText(GEngine->GetSmallFont(), Numbers, ScreenPosition.X, ScreenPosition.Y + LabelLineHeight);
	}
}
#endif

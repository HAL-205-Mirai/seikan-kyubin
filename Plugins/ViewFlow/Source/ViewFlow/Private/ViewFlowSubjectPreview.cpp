#include "ViewFlowSubjectPreview.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/UObjectGlobals.h"
#include "ViewFlowAsset.h"

namespace
{
	double ScaleToFit(const double WantedSize, const double MeshSize)
	{
		return MeshSize > UE_KINDA_SMALL_NUMBER ? WantedSize / MeshSize : 1.0;
	}
}

AViewFlowSubjectPreview::AViewFlowSubjectPreview()
{
	PrimaryActorTick.bCanEverTick = false;
	// PIE loads the level from disk and keeps editor-only actors, so BeginPlay still destroys the stand-in there.
	bIsEditorOnlyActor = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

#if WITH_EDITORONLY_DATA
	bLockLocation = true;
#endif
}

void AViewFlowSubjectPreview::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

#if WITH_EDITOR
	const UWorld* World = GetWorld();
	if (!PropertyChangedHandle.IsValid() && World && World->WorldType == EWorldType::Editor)
	{
		PropertyChangedHandle = FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(this, &AViewFlowSubjectPreview::RerunWhenFlowChanges);
	}
#endif

	UStaticMesh* PreviewMesh = Flow ? Flow->MenuScene.SubjectPreviewMesh.LoadSynchronous() : nullptr;
	Mesh->SetStaticMesh(PreviewMesh);
	if (!Flow)
	{
		return;
	}

	SetActorTransform(Flow->MenuScene.GetSubjectAnchor());
	if (!PreviewMesh)
	{
		return;
	}

	const FBoxSphereBounds MeshBounds = PreviewMesh->GetBounds();
	const FVector Scale(
		ScaleToFit(Flow->MenuScene.SubjectPreviewSize.X, MeshBounds.BoxExtent.X * 2.0),
		ScaleToFit(Flow->MenuScene.SubjectPreviewSize.Y, MeshBounds.BoxExtent.Y * 2.0),
		ScaleToFit(Flow->MenuScene.SubjectPreviewSize.Z, MeshBounds.BoxExtent.Z * 2.0));
	Mesh->SetRelativeScale3D(Scale);
	Mesh->SetRelativeLocation(-MeshBounds.Origin * Scale);
}

void AViewFlowSubjectPreview::BeginPlay()
{
	Super::BeginPlay();

	if (!GetLevel()->IsPersistentLevel())
	{
		Destroy();
	}
}

#if WITH_EDITOR
void AViewFlowSubjectPreview::BeginDestroy()
{
	FCoreUObjectDelegates::OnObjectPropertyChanged.Remove(PropertyChangedHandle);
	PropertyChangedHandle.Reset();
	Super::BeginDestroy();
}

void AViewFlowSubjectPreview::RerunWhenFlowChanges(UObject* ChangedObject, FPropertyChangedEvent& Event)
{
	if (Flow && ChangedObject == Flow && IsValid(this))
	{
		RerunConstructionScripts();
	}
}
#endif

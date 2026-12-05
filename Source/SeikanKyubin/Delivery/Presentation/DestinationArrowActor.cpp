#include "Delivery/Presentation/DestinationArrowActor.h"

#include "Components/StaticMeshComponent.h"
#include "Delivery/Presentation/DestinationArrowConfig.h"
#include "Delivery/Presentation/DestinationArrowLook.h"
#include "Materials/MaterialInstanceDynamic.h"

ADestinationArrowActor::ADestinationArrowActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("ArrowCentre")));

	ArrowMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArrowMesh"));
	ArrowMesh->SetupAttachment(GetRootComponent());
	ArrowMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArrowMesh->SetGenerateOverlapEvents(false);
	ArrowMesh->SetCastShadow(false);
	ArrowMesh->SetVisibility(false);
}

void ADestinationArrowActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The widget refreshes during the Slate tick, after this world tick; a gap of two frames means it stopped ticking.
	if (GFrameCounter - LastRefreshFrame > 1)
	{
		Hide();
	}
}

void ADestinationArrowActor::Initialize(const UDestinationArrowConfig& Config)
{
	ArrowMesh->SetStaticMesh(Config.ArrowMesh);
	ArrowMaterial = UMaterialInstanceDynamic::Create(Config.ArrowMaterial, this);
	ArrowMesh->SetMaterial(0, ArrowMaterial);
}

void ADestinationArrowActor::Refresh(const FTransform& RelativeToCamera)
{
	SetActorRelativeTransform(RelativeToCamera);
	ArrowMesh->SetVisibility(true);
	LastRefreshFrame = GFrameCounter;
}

void ADestinationArrowActor::ApplyLook(const UDestinationArrowLook& Look)
{
	ArrowMaterial->SetVectorParameterValue(TEXT("Color"), Look.Color);
	ArrowMaterial->SetScalarParameterValue(TEXT("FillOpacity"), Look.FillOpacity);
	ArrowMaterial->SetScalarParameterValue(TEXT("EdgeOpacity"), Look.EdgeOpacity);
	ArrowMaterial->SetScalarParameterValue(TEXT("EdgeWidth"), Look.EdgeWidth);
	ArrowMaterial->SetScalarParameterValue(TEXT("EdgeBrightness"), Look.EdgeBrightness);
	ArrowMaterial->SetScalarParameterValue(TEXT("TailFadeStart"), Look.TailFadeStart);
	ArrowMaterial->SetScalarParameterValue(TEXT("BackFaceOpacity"), Look.BackFaceOpacity);
}

void ADestinationArrowActor::Hide()
{
	ArrowMesh->SetVisibility(false);
}

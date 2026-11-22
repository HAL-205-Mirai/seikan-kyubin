#include "Delivery/Round/OrderDirectorComponent.h"

#include "Delivery/Orders/OrderStrategy.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderDirectorConfig.h"
#include "EngineUtils.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"

DEFINE_LOG_CATEGORY_STATIC(LogOrderDirector, Log, All);

UOrderDirectorComponent::UOrderDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = false;
}

void UOrderDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	Stream.GenerateNewSeed();
}

bool UOrderDirectorComponent::TryOfferOrder()
{
	UOrderBoardComponent* Board = GetOwner()->FindComponentByClass<UOrderBoardComponent>();
	if (!Board || !Board->GetOrders().IsEmpty())
	{
		return false;
	}
	if (!Config)
	{
		WarnOnce(EOfferBlock::NoConfig, 0);
		return false;
	}
	if (!Config->Strategy)
	{
		WarnOnce(EOfferBlock::NoStrategy, 0);
		return false;
	}
	if (Config->AllowedSystems.IsEmpty())
	{
		WarnOnce(EOfferBlock::NoAllowedSystems, 0);
		return false;
	}

	const TArray<FDeliveryPlaceRef> Candidates = CollectCandidates();
	const TOptional<FOrderDraft> Draft = Config->Strategy->MakeOrder(Candidates, Stream);
	if (!Draft)
	{
		WarnOnce(EOfferBlock::NoDraft, Candidates.Num());
		return false;
	}
	WarnedBlock = EOfferBlock::None;
	Board->Add(Draft->CargoType, Draft->PickupPlace, Draft->Destination);
	return true;
}

TArray<FDeliveryPlaceRef> UOrderDirectorComponent::CollectCandidates() const
{
	TArray<FDeliveryPlaceRef> Candidates;
	if (!Config)
	{
		return Candidates;
	}
	for (TActorIterator<AStellarSystemActor> It(GetWorld()); It; ++It)
	{
		const UStellarSystemDefinition* Definition = It->Definition;
		if (!Definition || !Config->AllowedSystems.Contains(Definition))
		{
			continue;
		}
		for (const TPair<FName, TObjectPtr<APlanet>>& Entry : It->GetPlanets())
		{
			if (IsValid(Entry.Value) && Entry.Value->CanCapture())
			{
				Candidates.Add({ Definition->GetFName(), Entry.Value->PlanetId });
			}
		}
	}
	return Candidates;
}

void UOrderDirectorComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TryOfferOrder();
}

void UOrderDirectorComponent::WarnOnce(EOfferBlock Block, int32 CandidateCount)
{
	if (Block == WarnedBlock)
	{
		return;
	}
	WarnedBlock = Block;
	switch (Block)
	{
	case EOfferBlock::NoConfig:
		UE_LOG(LogOrderDirector, Warning, TEXT("%s has no Config; no order is offered"), *GetPathName());
		break;
	case EOfferBlock::NoStrategy:
		UE_LOG(LogOrderDirector, Warning, TEXT("Config '%s' has no Strategy; no order is offered"), *Config->GetName());
		break;
	case EOfferBlock::NoAllowedSystems:
		UE_LOG(LogOrderDirector, Warning, TEXT("Config '%s' allows no system; no order is offered"), *Config->GetName());
		break;
	case EOfferBlock::NoDraft:
		UE_LOG(LogOrderDirector, Warning, TEXT("Strategy of '%s' made no order from %d capturable planets in this world"),
			*Config->GetName(), CandidateCount);
		break;
	case EOfferBlock::None:
		break;
	}
}

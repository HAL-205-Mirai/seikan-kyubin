#include "ViewFlowLibrary.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ViewFlowDirector.h"

namespace
{
	AViewFlowDirector* FindDirector(const UObject* WorldContextObject)
	{
		const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
		if (!World)
		{
			return nullptr;
		}
		const TActorIterator<AViewFlowDirector> FirstDirector(World);
		return FirstDirector ? *FirstDirector : nullptr;
	}
}

bool UViewFlowLibrary::GoToView(const UObject* WorldContextObject, const FName View)
{
	AViewFlowDirector* Director = FindDirector(WorldContextObject);
	return Director ? Director->GoTo(View) : false;
}

void UViewFlowLibrary::SetParallaxActive(const UObject* WorldContextObject, const bool bActive)
{
	if (AViewFlowDirector* Director = FindDirector(WorldContextObject))
	{
		Director->SetParallaxActive(bActive);
	}
}

FVector2D UViewFlowLibrary::GetParallax(const UObject* WorldContextObject)
{
	const AViewFlowDirector* Director = FindDirector(WorldContextObject);
	return Director ? Director->GetParallax() : FVector2D::ZeroVector;
}

#include "ViewFlowLibrary.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ViewFlowDirector.h"

bool UViewFlowLibrary::GoToView(const UObject* WorldContextObject, const FName View)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World)
	{
		return false;
	}
	const TActorIterator<AViewFlowDirector> FirstDirector(World);
	return FirstDirector ? FirstDirector->GoTo(View) : false;
}

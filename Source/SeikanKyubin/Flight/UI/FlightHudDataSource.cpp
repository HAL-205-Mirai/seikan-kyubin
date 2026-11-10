#include "Flight/UI/FlightHudDataSource.h"

#include "Blueprint/UserWidget.h"
#include "Flight/Game/SKKBPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogFlightHudData, Log, All);

void UFlightHudDataSource::Gather(FHudFrameInput& Out, float DeltaTime)
{
	// The UI subsystem creates the source inside the HUD widget it feeds.
	const UUserWidget* Hud = Cast<UUserWidget>(GetOuter());
	ASKKBPlayerController* Controller = Hud ? Cast<ASKKBPlayerController>(Hud->GetOwningPlayer()) : nullptr;
	if (!Controller)
	{
		if (!bWarnedNoController)
		{
			bWarnedNoController = true;
			UE_LOG(LogFlightHudData, Warning, TEXT("%s cannot reach an ASKKBPlayerController (outer %s); the HUD keeps its default values."), *GetName(), *GetNameSafe(GetOuter()));
		}
		return;
	}
	Controller->GatherHudFrame(Out);
}

#include "Flight/UI/FlightHudDataSource.h"

#include "Blueprint/UserWidget.h"
#include "Flight/Game/FCSPlayerController.h"

void UFlightHudDataSource::Gather(FHudFrameInput& Out, float DeltaTime)
{
	// The UI subsystem creates the source inside the HUD widget it feeds.
	const UUserWidget* Hud = Cast<UUserWidget>(GetOuter());
	if (AFCSPlayerController* Controller = Hud ? Cast<AFCSPlayerController>(Hud->GetOwningPlayer()) : nullptr)
	{
		Controller->GatherHudFrame(Out);
	}
}

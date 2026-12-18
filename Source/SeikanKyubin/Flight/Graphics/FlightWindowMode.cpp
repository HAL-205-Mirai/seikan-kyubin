#include "Flight/Graphics/FlightWindowMode.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "UnrealClient.h"

namespace
{
	const FIntPoint WindowedResolution(1280, 720);

	UGameUserSettings* GetUserSettings()
	{
		return GEngine ? GEngine->GetGameUserSettings() : nullptr;
	}
}

namespace FlightWindowMode
{
	bool IsFullscreen()
	{
		// The viewport holds the window mode that is on screen; the user settings can lag behind it.
		if (!GIsEditor && GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
		{
			return GEngine->GameViewport->Viewport->IsFullscreen();
		}
		const UGameUserSettings* Settings = GetUserSettings();
		return Settings && Settings->GetFullscreenMode() != EWindowMode::Windowed;
	}

	void SetFullscreen(bool bFullscreen)
	{
		UGameUserSettings* Settings = GetUserSettings();
		if (!Settings)
		{
			return;
		}
		Settings->SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
		if (GIsEditor)
		{
			// SaveSettings writes the scalability state into the editor's settings.
			return;
		}
		Settings->SetScreenResolution(bFullscreen ? Settings->GetDesktopResolution() : WindowedResolution);
		Settings->ApplyResolutionSettings(false);
		Settings->ConfirmVideoMode();
		Settings->SaveSettings();
	}
}

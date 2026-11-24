#include "UI/Palette/ThemePaletteLibrary.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Palette/ThemePaletteSubsystem.h"

FLinearColor UThemePaletteLibrary::GetThemeColor(const UObject* WorldContextObject, FName Token)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	if (const UThemePaletteSubsystem* Palette = GameInstance ? GameInstance->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		return Palette->GetColor(Token);
	}
	const UThemePaletteAsset* DefaultPalette = GetDefault<UThemePaletteSettings>()->DefaultPalette.LoadSynchronous();
	return ThemePaletteColor::GetOrMagenta(DefaultPalette ? DefaultPalette->Resolve() : TMap<FName, FLinearColor>(), Token);
}

FSlateColor UThemePaletteLibrary::GetThemeSlateColor(const UObject* WorldContextObject, FName Token)
{
	return FSlateColor(GetThemeColor(WorldContextObject, Token));
}

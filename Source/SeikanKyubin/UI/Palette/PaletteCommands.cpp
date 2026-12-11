#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSubsystem.h"

#if !UE_BUILD_SHIPPING

namespace
{
	TArray<FAssetData> FindPaletteAssets()
	{
		TArray<FAssetData> Assets;
		IAssetRegistry::GetChecked().GetAssetsByClass(UThemePaletteAsset::StaticClass()->GetClassPathName(), Assets);
		return Assets;
	}

	void ListPalettesCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		for (const FAssetData& Asset : FindPaletteAssets())
		{
			Out.Logf(TEXT("%s"), *Asset.GetObjectPathString());
		}
	}

	void SetPaletteCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		if (Args.Num() != 1)
		{
			Out.Logf(TEXT("Usage: palette.Set <AssetName>"));
			return;
		}
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		UThemePaletteSubsystem* Subsystem = GameInstance ? GameInstance->GetSubsystem<UThemePaletteSubsystem>() : nullptr;
		if (!Subsystem)
		{
			Out.Logf(TEXT("palette.Set: PIE or a game world only"));
			return;
		}
		const FName AssetName(Args[0]);
		for (const FAssetData& Asset : FindPaletteAssets())
		{
			if (Asset.AssetName == AssetName)
			{
				Subsystem->SetPalette(Cast<UThemePaletteAsset>(Asset.GetAsset()));
				Out.Logf(TEXT("palette.Set: %s"), *Asset.GetObjectPathString());
				return;
			}
		}
		Out.Logf(TEXT("palette.Set: no palette named %s; palette.List shows them"), *Args[0]);
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ListPalettesConsoleCommand(
		TEXT("palette.List"),
		TEXT("palette.List: lists every UThemePaletteAsset in the asset registry."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&ListPalettesCommand));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SetPaletteConsoleCommand(
		TEXT("palette.Set"),
		TEXT("palette.Set <AssetName>: makes that palette the active one of this game instance."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SetPaletteCommand));
}

#endif // !UE_BUILD_SHIPPING

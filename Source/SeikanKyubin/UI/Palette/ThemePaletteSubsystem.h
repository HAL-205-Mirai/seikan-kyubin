#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ThemePaletteSubsystem.generated.h"

class UThemePaletteAsset;
class USKKBBgmProfile;
class USKKBSfxProfile;
class USKKBStyleProfile;
class USKKBUISoundProfile;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnThemePaletteChanged);

/** The active palette of one game instance, written to the target collection of each of its game worlds. */
UCLASS()
class SEIKANKYUBIN_API UThemePaletteSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category="Palette") void SetPalette(UThemePaletteAsset* Palette);
	UFUNCTION(BlueprintPure, Category="Palette") FLinearColor GetColor(FName Token) const;

	UPROPERTY(BlueprintAssignable, Category="Palette") FOnThemePaletteChanged OnPaletteChanged;

private:
	void HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues Values);
	void WriteCollection(UWorld* World) const;

	/** Keep the soft-loaded profiles alive in a cooked game, where each profile's Get would reload it after each GC. */
	UPROPERTY() TObjectPtr<const USKKBStyleProfile> StyleProfile;
	UPROPERTY() TObjectPtr<const USKKBUISoundProfile> UISoundProfile;
	UPROPERTY() TObjectPtr<const USKKBBgmProfile> BgmProfile;
	UPROPERTY() TObjectPtr<const USKKBSfxProfile> SfxProfile;
	UPROPERTY() TObjectPtr<UThemePaletteAsset> Active;
	TMap<FName, FLinearColor> Resolved;
	FDelegateHandle PostWorldInitializationHandle;
};

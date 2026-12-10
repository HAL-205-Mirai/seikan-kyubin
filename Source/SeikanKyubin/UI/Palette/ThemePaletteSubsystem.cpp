#include "UI/Palette/ThemePaletteSubsystem.h"

#include "Audio/SKKBBgmProfile.h"
#include "Audio/SKKBSfxProfile.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/SKKBStyleProfile.h"

void UThemePaletteSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	StyleProfile = &USKKBStyleProfile::Get();
	UISoundProfile = &USKKBUISoundProfile::Get();
	BgmProfile = &USKKBBgmProfile::Get();
	SfxProfile = &USKKBSfxProfile::Get();
	Active = StyleProfile->DefaultPalette;
	Resolved = Active ? Active->Resolve() : TMap<FName, FLinearColor>();
	// MPC values are per world, so each new world of this game instance needs its own write.
	PostWorldInitializationHandle = FWorldDelegates::OnPostWorldInitialization.AddUObject(
		this, &UThemePaletteSubsystem::HandlePostWorldInitialization);
}

void UThemePaletteSubsystem::Deinitialize()
{
	FWorldDelegates::OnPostWorldInitialization.Remove(PostWorldInitializationHandle);
	Super::Deinitialize();
}

void UThemePaletteSubsystem::SetPalette(UThemePaletteAsset* Palette)
{
	Active = Palette;
	Resolved = Palette ? Palette->Resolve() : TMap<FName, FLinearColor>();
	WriteCollection(GetGameInstance()->GetWorld());
	OnPaletteChanged.Broadcast();
}

FLinearColor UThemePaletteSubsystem::GetColor(FName Token) const
{
	return ThemePaletteColor::GetOrMagenta(Resolved, Token);
}

void UThemePaletteSubsystem::HandlePostWorldInitialization(UWorld* World, const UWorld::InitializationValues Values)
{
	if (World->IsGameWorld() && World->GetGameInstance() == GetGameInstance())
	{
		WriteCollection(World);
	}
}

void UThemePaletteSubsystem::WriteCollection(UWorld* World) const
{
	const UMaterialParameterCollection* Collection = GetDefault<UThemePaletteSettings>()->TargetCollection.LoadSynchronous();
	UMaterialParameterCollectionInstance* Instance = World && Collection ? World->GetParameterCollectionInstance(Collection) : nullptr;
	if (!Instance)
	{
		return;
	}
	for (const TPair<FName, FLinearColor>& Color : Resolved)
	{
		// Returns false without a log for a name the collection lacks.
		Instance->SetVectorParameterValue(Color.Key, Color.Value);
	}
}

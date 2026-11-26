#include "ViewFlowDirector.h"

#include "Components/LightComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/Level.h"
#include "Engine/LevelStreamingDynamic.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "ViewFlowLog.h"
#include "ViewFlowMath.h"
#include "ViewFlowSubjectPreview.h"

namespace
{
	const TCHAR* AllowedMenuMaterialPaths[] = {
		TEXT("/ViewFlow/M_ViewFlowMenuOpaque.M_ViewFlowMenuOpaque"),
		TEXT("/ViewFlow/M_ViewFlowMenuLit.M_ViewFlowMenuLit"),
	};
}

bool FViewFlowMenuSceneInstance::Load(UObject* WorldContextOwner, const FViewFlowMenuScene& Settings, const FTransform& Home)
{
	const FTransform LevelTransform = ViewFlowMath::MenuLevelTransform(Settings.GetSubjectAnchor(), Home);
	bool bLoaded = false;
	Streaming = ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr(WorldContextOwner, Settings.Level, LevelTransform.GetLocation(), LevelTransform.Rotator(), bLoaded);
	if (!bLoaded)
	{
		UE_LOG(LogViewFlow, Warning, TEXT("The menu level '%s' failed to load."), *Settings.Level.ToString());
		return false;
	}
	Anchor = Home;
	UE_LOG(LogViewFlow, Log, TEXT("Loading the menu level '%s' at %s."), *Settings.Level.ToString(), *LevelTransform.GetLocation().ToString());
	return true;
}

bool FViewFlowMenuSceneInstance::IsStreamingIn() const
{
	if (!Streaming)
	{
		return false;
	}
	switch (Streaming->GetLevelStreamingState())
	{
	case ELevelStreamingState::Unloaded:
	case ELevelStreamingState::Loading:
	case ELevelStreamingState::LoadedNotVisible:
	case ELevelStreamingState::MakingVisible:
		return true;
	default:
		return false;
	}
}

void FViewFlowMenuSceneInstance::CollectActors(TArray<AActor*>& OutActors) const
{
	const ULevel* Level = Streaming ? Streaming->GetLoadedLevel() : nullptr;
	if (Level)
	{
		OutActors.Append(Level->Actors);
	}
}

bool FViewFlowMenuSceneInstance::StartFollowing(TConstArrayView<AActor*> Actors, const FTransform& Target)
{
	return MoveActorsTo(Actors, Target);
}

void FViewFlowMenuSceneInstance::Follow(TConstArrayView<AActor*> Actors, const FTransform& Target)
{
	MoveActorsTo(Actors, Target);
}

bool FViewFlowMenuSceneInstance::MoveActorsTo(TConstArrayView<AActor*> Actors, const FTransform& Target)
{
	if (Actors.IsEmpty() || Target.Equals(Anchor))
	{
		return false;
	}

	const FTransform Delta = ViewFlowMath::RelocationDelta(Anchor, Target);
	for (AActor* Actor : Actors)
	{
		if (Actor && !Actor->GetAttachParentActor() && Actor->IsRootComponentMovable())
		{
			Actor->SetActorTransform(Actor->GetActorTransform() * Delta);
		}
	}
	Anchor = Target;
	return true;
}

void FViewFlowMenuSceneInstance::SetShown(TConstArrayView<AActor*> Actors, const bool bShown)
{
	for (AActor* Actor : Actors)
	{
		if (Actor)
		{
			Actor->SetActorHiddenInGame(!bShown);
			Actor->SetActorEnableCollision(false);
		}
	}
}

void FViewFlowMenuSceneInstance::FadeLights(TConstArrayView<AActor*> Actors, const float Weight)
{
	for (const AActor* Actor : Actors)
	{
		if (!Actor)
		{
			continue;
		}
		TArray<ULightComponent*> Lights;
		Actor->GetComponents<ULightComponent>(Lights);
		for (ULightComponent* Light : Lights)
		{
			const float Authored = AuthoredLightIntensities.FindOrAdd(Light, Light->Intensity);
			Light->SetIntensity(Authored * Weight);
		}
	}
}

int32 FViewFlowMenuSceneInstance::CheckMaterialsOnce(TConstArrayView<AActor*> Actors)
{
	if (bMaterialsChecked || Actors.IsEmpty())
	{
		return 0;
	}
	bMaterialsChecked = true;

	// The allowed parents grow when the translucent menu parent arrives (V7).
	TArray<const UMaterial*> AllowedBaseMaterials;
	for (const TCHAR* Path : AllowedMenuMaterialPaths)
	{
		if (UMaterialInterface* AllowedParent = LoadObject<UMaterialInterface>(nullptr, Path))
		{
			AllowedBaseMaterials.Add(AllowedParent->GetBaseMaterial());
		}
	}
	int32 Problems = 0;
	for (const AActor* Actor : Actors)
	{
		if (!Actor || Actor->IsA<AViewFlowSubjectPreview>())
		{
			continue;
		}
		TArray<UMeshComponent*> Meshes;
		Actor->GetComponents<UMeshComponent>(Meshes);
		for (const UMeshComponent* Mesh : Meshes)
		{
			for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				UMaterialInterface* Material = Mesh->GetMaterial(Slot);
				if (Material && AllowedBaseMaterials.Contains(Material->GetBaseMaterial()))
				{
					continue;
				}
				++Problems;
				UE_LOG(LogViewFlow, Error, TEXT("Menu actor '%s' component '%s' slot %d uses material '%s'; menu materials must be instances of M_ViewFlowMenuOpaque or M_ViewFlowMenuLit."),
					*Actor->GetName(), *Mesh->GetName(), Slot, Material ? *Material->GetPathName() : TEXT("none"));
			}
		}
	}
	return Problems;
}

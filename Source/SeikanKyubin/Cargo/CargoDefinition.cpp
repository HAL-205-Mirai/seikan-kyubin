#include "Cargo/CargoDefinition.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UCargoDefinition::UCargoDefinition()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh = Cube.Object;
}

void UCargoDefinition::ApplyTo(UStaticMeshComponent& Target, const float SizeScale) const
{
	if (!Mesh)
	{
		return;
	}
	Target.SetStaticMesh(Mesh);
	Target.SetRelativeScale3D(GetMeshScale(SizeScale));
	// A star's point light is too far away to resolve a small part's shadow, so it falls on the cargo as blocks (as on
	// the ship's parts).
	Target.SetCastShadow(false);

	Target.EmptyOverrideMaterials();
	if (Material)
	{
		for (int32 Slot = 0; Slot < Target.GetNumMaterials(); ++Slot)
		{
			Target.SetMaterial(Slot, Material);
		}
	}
	ApplyColourTo(Target);
}

FVector UCargoDefinition::GetMeshScale(const float SizeScale) const
{
	const double EdgeCm = DisplayEdgeCm * SizeScale;
	const double LongestSideCm = Mesh ? Mesh->GetBoundingBox().GetSize().GetMax() : 0.0;
	return FVector(LongestSideCm > UE_KINDA_SMALL_NUMBER ? EdgeCm / LongestSideCm : 1.0);
}

void UCargoDefinition::ApplyColourTo(UPrimitiveComponent& Target) const
{
	Target.SetCustomPrimitiveDataVector3(1, FVector(Colour.R, Colour.G, Colour.B));
	Target.SetCustomPrimitiveDataFloat(4, GlowBoost);
}

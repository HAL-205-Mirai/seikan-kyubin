#include "World/WorldBoundaryVisualComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "World/WorldBoundaryVisualMath.h"

namespace
{
constexpr int32 BoundaryExtentIndex = 0;
constexpr int32 IsSphereIndex = 1;
constexpr int32 RippleAgeIndex = 2;
constexpr int32 ShipPositionIndex = 3;
constexpr int32 ContactPositionIndex = 7;

void BuildSurface(UProceduralMeshComponent* Surface, bool bSphere, double Extent)
{
	TArray<FVector> Vertices;
	TArray<int32> Indices;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	if (bSphere)
	{
		constexpr int32 Longitude = 512;
		constexpr int32 Latitude = 256;
		for (int32 Y = 0; Y <= Latitude; ++Y)
		{
			const double Phi = -PI / 2.0 + PI * Y / Latitude;
			for (int32 X = 0; X <= Longitude; ++X)
			{
				const double Theta = 2.0 * PI * X / Longitude;
				const FVector Normal(FMath::Cos(Phi) * FMath::Cos(Theta), FMath::Cos(Phi) * FMath::Sin(Theta), FMath::Sin(Phi));
				Vertices.Add(Normal * Extent);
				Normals.Add(-Normal);
				UVs.Emplace(static_cast<double>(X) / Longitude, static_cast<double>(Y) / Latitude);
			}
		}
		for (int32 Y = 0; Y < Latitude; ++Y)
		{
			for (int32 X = 0; X < Longitude; ++X)
			{
				const int32 A = Y * (Longitude + 1) + X;
				const int32 B = A + 1;
				const int32 C = A + Longitude + 1;
				const int32 D = C + 1;
				if (Y > 0) { Indices.Append({ A, C, B }); }
				if (Y < Latitude - 1) { Indices.Append({ B, C, D }); }
			}
		}
	}
	else
	{
		for (int32 Axis = 0; Axis < 3; ++Axis)
		{
			for (int32 Sign : { -1, 1 })
			{
				FVector Normal = FVector::ZeroVector;
				FVector U = FVector::ZeroVector;
				FVector V = FVector::ZeroVector;
				Normal[Axis] = Sign;
				U[(Axis + 1) % 3] = 1.0;
				V[(Axis + 2) % 3] = Sign;
				const int32 Start = Vertices.Num();
				Vertices.Append({ (Normal - U - V) * Extent, (Normal + U - V) * Extent,
					(Normal + U + V) * Extent, (Normal - U + V) * Extent });
				Normals.Append({ -Normal, -Normal, -Normal, -Normal });
				UVs.Append({ FVector2D(0, 0), FVector2D(1, 0), FVector2D(1, 1), FVector2D(0, 1) });
				Indices.Append({ Start, Start + 2, Start + 1, Start, Start + 3, Start + 2 });
			}
		}
	}
	Surface->CreateMeshSection(0, Vertices, Indices, Normals, UVs, TArray<FColor>(), TArray<FProcMeshTangent>(), false);
}
}

UWorldBoundaryVisualComponent::UWorldBoundaryVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

bool UWorldBoundaryVisualComponent::InitializeBoundary(const WorldBoundaryMath::FBoundary& Boundary,
	AActor* Ship, UMaterialInterface* Material)
{
	if (!GetOwner() || !Ship || !Material || !FMath::IsFinite(Boundary.Extent) || Boundary.Extent <= 0.0
		|| Boundary.Centre.ContainsNaN() || Boundary.Rotation.ContainsNaN() || !Boundary.Rotation.IsNormalized()
		|| (Boundary.Shape != WorldBoundaryMath::EShape::Sphere && Boundary.Shape != WorldBoundaryMath::EShape::Box))
	{
		return false;
	}

	const bool bSphere = Boundary.Shape == WorldBoundaryMath::EShape::Sphere;
	if (Surface) Surface->DestroyComponent();
	DynamicMaterial = nullptr;
	Surface = NewObject<UProceduralMeshComponent>(GetOwner());
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetCastShadow(false);
	BuildSurface(Surface, bSphere, Boundary.Extent);
	Surface->RegisterComponent();
	Surface->SetWorldTransform(FTransform(bSphere ? FQuat::Identity : Boundary.Rotation, Boundary.Centre));
	DynamicMaterial = Surface->CreateDynamicMaterialInstance(0, Material);
	if (!DynamicMaterial)
	{
		Surface->DestroyComponent();
		Surface = nullptr;
		return false;
	}
	ShipActor = Ship;
	RippleStartTime = -1.0;
	Surface->SetCustomPrimitiveDataFloat(BoundaryExtentIndex, Boundary.Extent);
	Surface->SetCustomPrimitiveDataFloat(IsSphereIndex, bSphere ? 1.0f : 0.0f);
	Surface->SetCustomPrimitiveDataFloat(RippleAgeIndex, -1.0f);
	Surface->SetCustomPrimitiveDataVector4(ShipPositionIndex, FVector4(Ship->GetActorLocation(), 0.0));
	Surface->SetCustomPrimitiveDataVector4(ContactPositionIndex, FVector4(0.0, 0.0, 0.0, 0.0));
	return true;
}

void UWorldBoundaryVisualComponent::StartRipple(const FVector& ContactPoint)
{
	if (Surface && GetWorld() && !ContactPoint.ContainsNaN())
	{
		RippleStartTime = GetWorld()->GetTimeSeconds();
		Surface->SetCustomPrimitiveDataVector4(ContactPositionIndex, FVector4(ContactPoint, 0.0));
		Surface->SetCustomPrimitiveDataFloat(RippleAgeIndex, 0.0f);
	}
}

void UWorldBoundaryVisualComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Surface || !GetWorld()) return;
	if (const AActor* Ship = ShipActor.Get())
	{
		Surface->SetCustomPrimitiveDataVector4(ShipPositionIndex, FVector4(Ship->GetActorLocation(), 0.0));
	}
	else
	{
		Surface->SetVisibility(false);
	}
	Surface->SetCustomPrimitiveDataFloat(RippleAgeIndex,
		WorldBoundaryVisualMath::RippleAge(RippleStartTime, GetWorld()->GetTimeSeconds()));
}

void UWorldBoundaryVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Surface) Surface->DestroyComponent();
	Surface = nullptr;
	DynamicMaterial = nullptr;
	ShipActor.Reset();
	Super::EndPlay(EndPlayReason);
}

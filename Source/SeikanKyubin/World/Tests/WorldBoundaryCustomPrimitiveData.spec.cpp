#include "Misc/AutomationTest.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "World/WorldBoundaryVisualComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWorldBoundaryCustomPrimitiveDataTest,
	"SeikanKyubin.World.WorldBoundaryCustomPrimitiveData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWorldBoundaryCustomPrimitiveDataTest::RunTest(const FString& Parameters)
{
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/MI_WorldBoundary"));
	if (!TestNotNull(TEXT("MI_WorldBoundary loads"), Material))
	{
		return false;
	}

	// GetNumMaterials() returns the section count and the index lookup iterates GetNumMaterials()/GetMaterial(i); without section 0 the slot is never enumerated.
	UProceduralMeshComponent* Probe = NewObject<UProceduralMeshComponent>();
	Probe->CreateMeshSection(0, {FVector::ZeroVector}, {}, {}, {}, {}, {}, false);
	Probe->SetMaterial(0, Material);

	const int32 BoundaryExtent = Probe->GetCustomPrimitiveDataIndexForScalarParameter(TEXT("BoundaryExtentCm"));
	const int32 IsSphere = Probe->GetCustomPrimitiveDataIndexForScalarParameter(TEXT("IsSphere"));
	const int32 RippleAge = Probe->GetCustomPrimitiveDataIndexForScalarParameter(TEXT("RippleAgeSeconds"));
	const int32 ShipPosition = Probe->GetCustomPrimitiveDataIndexForVectorParameter(TEXT("ShipPosition"));
	const int32 ContactPosition = Probe->GetCustomPrimitiveDataIndexForVectorParameter(TEXT("ContactPosition"));

	TestTrue(TEXT("MI_WorldBoundary exposes all five custom primitive data parameters"),
		BoundaryExtent != INDEX_NONE && IsSphere != INDEX_NONE && RippleAge != INDEX_NONE
			&& ShipPosition != INDEX_NONE && ContactPosition != INDEX_NONE);

	TestEqual(TEXT("BoundaryExtentCm index"), BoundaryExtent, UWorldBoundaryVisualComponent::BoundaryExtentIndex);
	TestEqual(TEXT("IsSphere index"), IsSphere, UWorldBoundaryVisualComponent::IsSphereIndex);
	TestEqual(TEXT("RippleAgeSeconds index"), RippleAge, UWorldBoundaryVisualComponent::RippleAgeIndex);
	TestEqual(TEXT("ShipPosition index"), ShipPosition, UWorldBoundaryVisualComponent::ShipPositionIndex);
	TestEqual(TEXT("ContactPosition index"), ContactPosition, UWorldBoundaryVisualComponent::ContactPositionIndex);

	TestTrue(TEXT("ShipPosition and ContactPosition vector ranges do not overlap"),
		UWorldBoundaryVisualComponent::ShipPositionIndex + 4 <= UWorldBoundaryVisualComponent::ContactPositionIndex);
	return true;
}

#endif

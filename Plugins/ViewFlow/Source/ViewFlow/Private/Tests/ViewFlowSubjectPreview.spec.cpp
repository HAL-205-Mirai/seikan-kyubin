#include "Misc/AutomationTest.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ViewFlowAsset.h"
#include "ViewFlowSubjectPreview.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FViewFlowSubjectPreviewSpec, "ViewFlow.Preview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	UViewFlowAsset* Asset = nullptr;

	AViewFlowSubjectPreview* SpawnPreview()
	{
		AViewFlowSubjectPreview* Preview = World->SpawnActorDeferred<AViewFlowSubjectPreview>(AViewFlowSubjectPreview::StaticClass(), FTransform::Identity);
		Preview->Flow = Asset;
		Preview->FinishSpawning(FTransform::Identity);
		return Preview;
	}

	UStaticMeshComponent* FindMesh(const AViewFlowSubjectPreview* Preview) const
	{
		return Preview->FindComponentByClass<UStaticMeshComponent>();
	}

	void TestBoundsMatchSizeAndAnchor(const TCHAR* MeshPath)
	{
		Asset->MenuScene.SubjectPreviewMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(MeshPath));
		const AViewFlowSubjectPreview* Preview = SpawnPreview();
		const UStaticMeshComponent* Mesh = FindMesh(Preview);
		if (!TestNotNull(TEXT("mesh component"), Mesh) || !TestNotNull(TEXT("static mesh"), Mesh->GetStaticMesh().Get()))
		{
			return;
		}

		const FBoxSphereBounds Bounds = Mesh->CalcBounds(Mesh->GetComponentTransform());
		TestTrue(*FString::Printf(TEXT("%s size %s"), MeshPath, *(Bounds.BoxExtent * 2.0).ToString()), (Bounds.BoxExtent * 2.0).Equals(Asset->MenuScene.SubjectPreviewSize, 1.0));
		TestTrue(*FString::Printf(TEXT("%s centre %s"), MeshPath, *Bounds.Origin.ToString()), Bounds.Origin.Equals(Asset->MenuScene.SubjectLocation, 1.0));
	}

END_DEFINE_SPEC(FViewFlowSubjectPreviewSpec)

void FViewFlowSubjectPreviewSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
		World->InitializeActorsForPlay(FURL());

		Asset = NewObject<UViewFlowAsset>(GetTransientPackage());
		Asset->MenuScene.SubjectLocation = FVector(300.0, -200.0, 50.0);
		Asset->MenuScene.SubjectPreviewSize = FVector(1200.0, 800.0, 300.0);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
		Asset = nullptr;
	});

	It("places the actor at the subject anchor", [this]()
	{
		Asset->MenuScene.SubjectYaw = 90.f;
		const AViewFlowSubjectPreview* Preview = SpawnPreview();
		const FTransform Anchor = Asset->MenuScene.GetSubjectAnchor();
		TestTrue(TEXT("location"), Preview->GetActorLocation().Equals(Anchor.GetLocation(), 1e-3));
		TestTrue(TEXT("rotation"), Preview->GetActorRotation().Equals(Anchor.Rotator(), 1e-3));
	});

	It("sizes the default cube to the preview size, centred on the anchor", [this]()
	{
		TestBoundsMatchSizeAndAnchor(TEXT("/Engine/BasicShapes/Cube.Cube"));
	});

	It("sizes another mesh to the preview size, centred on the anchor", [this]()
	{
		TestBoundsMatchSizeAndAnchor(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	});

	It("shows no mesh when the asset has none", [this]()
	{
		Asset->MenuScene.SubjectPreviewMesh = nullptr;
		const AViewFlowSubjectPreview* Preview = SpawnPreview();
		const UStaticMeshComponent* Mesh = FindMesh(Preview);
		TestNotNull(TEXT("mesh component"), Mesh);
		TestNull(TEXT("static mesh"), Mesh ? Mesh->GetStaticMesh().Get() : nullptr);
	});
}

#endif

#include "Misc/AutomationTest.h"

#include "Cargo/CargoActor.h"
#include "Cargo/CargoDefinition.h"
#include "Cargo/CargoSourceActor.h"
#include "Cargo/CargoSourceSpawner.h"
#include "Cargo/CargoSourceList.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Stellar/StellarSystemActor.h"
#include "Stellar/StellarSystemDefinition.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FCargoDefinitionSpec, "SKKB.Cargo.Definition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	UWorld* World = nullptr;
	const FLinearColor Colour = FLinearColor(0.25f, 0.5f, 0.75f);

	void TestColourAt(const TCHAR* What, const UStaticMeshComponent& Component, const int32 FirstIndex)
	{
		const TArray<float>& Data = Component.GetCustomPrimitiveData().Data;
		if (!TestTrue(FString::Printf(TEXT("%s has data"), What), Data.Num() >= FirstIndex + 3))
		{
			return;
		}
		TestEqual(FString::Printf(TEXT("%s R"), What), Data[FirstIndex], Colour.R);
		TestEqual(FString::Printf(TEXT("%s G"), What), Data[FirstIndex + 1], Colour.G);
		TestEqual(FString::Printf(TEXT("%s B"), What), Data[FirstIndex + 2], Colour.B);
	}

END_DEFINE_SPEC(FCargoDefinitionSpec)

void FCargoDefinitionSpec::Define()
{
	BeforeEach([this]()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		TestNotNull(TEXT("test world"), World);
	});

	AfterEach([this]()
	{
		if (World)
		{
			World->DestroyWorld(false);
		}
		World = nullptr;
	});

	It("ApplyTo puts the colour into custom primitive data 1 to 3", [this]()
	{
		TStrongObjectPtr<UCargoDefinition> Definition(NewObject<UCargoDefinition>());
		Definition->Colour = Colour;
		UStaticMeshComponent* Target = NewObject<UStaticMeshComponent>(GetTransientPackage());
		Definition->ApplyTo(*Target);
		TestColourAt(TEXT("target"), *Target, 1);
	});

	It("ApplyTo puts the glow boost into custom primitive data 4", [this]()
	{
		TStrongObjectPtr<UCargoDefinition> Definition(NewObject<UCargoDefinition>());
		Definition->GlowBoost = 0.2f;
		UStaticMeshComponent* Target = NewObject<UStaticMeshComponent>(GetTransientPackage());
		Definition->ApplyTo(*Target);
		const TArray<float>& Data = Target->GetCustomPrimitiveData().Data;
		if (TestTrue(TEXT("target has index 4"), Data.Num() >= 5))
		{
			TestEqual(TEXT("glow boost"), Data[4], 0.2f);
		}
	});

	It("ApplyTo turns off the cargo's shadow", [this]()
	{
		TStrongObjectPtr<UCargoDefinition> Definition(NewObject<UCargoDefinition>());
		UStaticMeshComponent* Target = NewObject<UStaticMeshComponent>(GetTransientPackage());
		Definition->ApplyTo(*Target);
		TestFalse(TEXT("cast shadow"), Target->CastShadow);
	});

	It("a cargo from a field item carries its kind's colour on the mesh", [this]()
	{
		TStrongObjectPtr<UCargoDefinition> Definition(NewObject<UCargoDefinition>());
		Definition->Colour = Colour;
		TStrongObjectPtr<UStellarSystemDefinition> System(NewObject<UStellarSystemDefinition>());
		TStrongObjectPtr<UCargoSourceList> List(NewObject<UCargoSourceList>());
		UScatterCargoSource* Source = NewObject<UScatterCargoSource>(List.Get());
		Source->System = System.Get();
		Source->Cargo = Definition.Get();
		Source->Count = 3;
		List->Sources.Add(Source);
		World->SpawnActor<AStellarSystemActor>(FVector::ZeroVector, FRotator::ZeroRotator)->Definition = System.Get();
		ACargoSourceSpawner* Spawner = World->SpawnActor<ACargoSourceSpawner>(FVector::ZeroVector, FRotator::ZeroRotator);
		Spawner->Sources = List.Get();
		Spawner->DispatchBeginPlay();

		if (!TestEqual(TEXT("one source actor"), Spawner->GetSourceActors().Num(), 1)
			|| !TestEqual(TEXT("spawned"), Spawner->GetSourceActors()[0]->GetCargoCount(), 3))
		{
			return;
		}
		const ACargoSourceActor& SourceActor = *Spawner->GetSourceActors()[0];
		TestColourAt(TEXT("mesh"), *SourceActor.GetCargoMesh(), 1);
	});
}

#endif

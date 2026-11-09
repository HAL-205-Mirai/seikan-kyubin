#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "EditorCategoryUtils.h"
#include "Stellar/Planet.h"
#include "Stellar/PlanetVisualDefinition.h"
#include "Stellar/Star.h"
#include "Stellar/StellarSystemDefinition.h"
#include "Stellar/StellarValidation.h"
#include "UObject/UnrealType.h"

BEGIN_DEFINE_SPEC(FStellarEditorDetailsSpec, "SeikanKyubin.Stellar.EditorDetails",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
END_DEFINE_SPEC(FStellarEditorDetailsSpec)

void FStellarEditorDetailsSpec::Define()
{
	It("hides actor categories a transient body never uses and keeps its own", [this]()
	{
		const UClass* PlanetBlueprint = LoadClass<APlanet>(nullptr, TEXT("/Game/Stellar/BP_Planet.BP_Planet_C"));
		const UClass* StarBlueprint = LoadClass<AStar>(nullptr, TEXT("/Game/Stellar/BP_Star.BP_Star_C"));
		if (!TestNotNull(TEXT("BP_Planet"), PlanetBlueprint) || !TestNotNull(TEXT("BP_Star"), StarBlueprint)) return;
		for (const UClass* Class : TArray<const UClass*>{APlanet::StaticClass(), AStar::StaticClass(), PlanetBlueprint, StarBlueprint})
		{
			for (const TCHAR* Hidden : {TEXT("Rendering"), TEXT("Actor"), TEXT("Replication"), TEXT("Networking"), TEXT("Input"),
				TEXT("Physics"), TEXT("Game"), TEXT("HLOD"), TEXT("Cooking"), TEXT("DataLayers"), TEXT("WorldPartition"),
				TEXT("LevelInstance"), TEXT("Tick")})
			{
				TestTrue(FString::Printf(TEXT("%s hides %s"), *Class->GetName(), Hidden), FEditorCategoryUtils::IsCategoryHiddenFromClass(Class, FString(Hidden)));
			}
			for (const TCHAR* Kept : {TEXT("Transform"), TEXT("Collision")})
			{
				TestFalse(FString::Printf(TEXT("%s keeps %s"), *Class->GetName(), Kept), FEditorCategoryUtils::IsCategoryHiddenFromClass(Class, FString(Kept)));
			}
		}
		for (const TCHAR* Kept : {TEXT("Visual"), TEXT("Capture"), TEXT("Planet"), TEXT("Orbit")})
		{
			TestFalse(FString::Printf(TEXT("planet keeps %s"), Kept), FEditorCategoryUtils::IsCategoryHiddenFromClass(PlanetBlueprint, FString(Kept)));
		}
	});

	It("edits capture settings only on the class defaults", [this]()
	{
		for (const FName Name : {GET_MEMBER_NAME_CHECKED(APlanet, CaptureSettings), GET_MEMBER_NAME_CHECKED(APlanet, CaptureOverrides),
			GET_MEMBER_NAME_CHECKED(APlanet, bDrawCaptureSphere)})
		{
			const FProperty* Property = FindFProperty<FProperty>(APlanet::StaticClass(), Name);
			if (!TestNotNull(*Name.ToString(), Property)) continue;
			TestTrue(FString::Printf(TEXT("%s is editable"), *Name.ToString()), Property->HasAnyPropertyFlags(CPF_Edit));
			TestTrue(FString::Printf(TEXT("%s is not editable on instances"), *Name.ToString()), Property->HasAnyPropertyFlags(CPF_DisableEditOnInstance));
		}
	});

	It("gives every field shown in the stellar data assets a tooltip", [this]()
	{
		for (const UStruct* Struct : TArray<const UStruct*>{UStellarSystemDefinition::StaticClass(), FStarDefinition::StaticStruct(), FOrbitDefinition::StaticStruct(),
			FPlanetDefinition::StaticStruct(), FStellarValidationIssue::StaticStruct(), FStellarPotentialCollision::StaticStruct(),
			UPlanetVisualDefinition::StaticClass(), FPlanetVisual::StaticStruct(), FPlanetGlow::StaticStruct()})
		{
			for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::ExcludeSuper); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_Edit))
				{
					TestTrue(FString::Printf(TEXT("%s.%s tooltip"), *Struct->GetName(), *It->GetName()), !It->GetMetaData(TEXT("ToolTip")).IsEmpty());
				}
			}
		}
	});
}

#endif

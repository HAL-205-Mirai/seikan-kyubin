#include "SeikanKyubinEditor.h"

#include "Delivery/World/ShootingGateShapeComponent.h"
#include "Editor/UnrealEdEngine.h"
#include "Expressway/SKKBExpresswayShapeHandles.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "SKKBExpresswayShapeVisualizer.h"
#include "SKKBExpresswayTuningCustomization.h"
#include "SKKBScoreTuningCustomization.h"
#include "SKKBShootingGateVisualizer.h"
#include "SKKBShipTuningCustomization.h"
#include "UnrealEdGlobals.h"

DEFINE_LOG_CATEGORY(LogSeikanKyubinEditor);

void FSeikanKyubinEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBShipTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBShipTuningCustomization::MakeInstance));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBScoreTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBScoreTuningCustomization::MakeInstance));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBExpresswayTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBExpresswayTuningCustomization::MakeInstance));

	// The expressway's shape drag handles: a component visualizer on the marker component its actor owns.
	if (GUnrealEd)
	{
		GUnrealEd->RegisterComponentVisualizer(USKKBExpresswayShapeHandles::StaticClass()->GetFName(),
			MakeShared<FSKKBExpresswayShapeVisualizer>());
		GUnrealEd->RegisterComponentVisualizer(UShootingGateShapeComponent::StaticClass()->GetFName(),
			MakeShared<FSKKBShootingGateVisualizer>());
	}
}

void FSeikanKyubinEditorModule::ShutdownModule()
{
	// The visualizer class lives in this module, so it must go before the module unloads.
	if (GUnrealEd)
	{
		GUnrealEd->UnregisterComponentVisualizer(USKKBExpresswayShapeHandles::StaticClass()->GetFName());
		GUnrealEd->UnregisterComponentVisualizer(UShootingGateShapeComponent::StaticClass()->GetFName());
	}

	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBShipTuning"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBScoreTuning"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBExpresswayTuning"));
	}
}

IMPLEMENT_MODULE(FSeikanKyubinEditorModule, SeikanKyubinEditor)

#include "SeikanKyubinEditor.h"

#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "SeikanScoreTuningCustomization.h"
#include "SeikanShipTuningCustomization.h"

DEFINE_LOG_CATEGORY(LogSeikanKyubinEditor);

void FSeikanKyubinEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SeikanShipTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSeikanShipTuningCustomization::MakeInstance));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SeikanScoreTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSeikanScoreTuningCustomization::MakeInstance));
}

void FSeikanKyubinEditorModule::ShutdownModule()
{
	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SeikanShipTuning"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SeikanScoreTuning"));
	}
}

IMPLEMENT_MODULE(FSeikanKyubinEditorModule, SeikanKyubinEditor)

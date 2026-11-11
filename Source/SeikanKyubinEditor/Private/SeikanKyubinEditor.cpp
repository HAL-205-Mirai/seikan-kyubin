#include "SeikanKyubinEditor.h"

#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "SKKBScoreTuningCustomization.h"
#include "SKKBShipTuningCustomization.h"

DEFINE_LOG_CATEGORY(LogSeikanKyubinEditor);

void FSeikanKyubinEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyEditor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBShipTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBShipTuningCustomization::MakeInstance));
	PropertyEditor.RegisterCustomClassLayout(TEXT("SKKBScoreTuning"),
		FOnGetDetailCustomizationInstance::CreateStatic(&FSKKBScoreTuningCustomization::MakeInstance));
}

void FSeikanKyubinEditorModule::ShutdownModule()
{
	if (FModuleManager::Get().IsModuleLoaded(TEXT("PropertyEditor")))
	{
		FPropertyEditorModule& PropertyEditor = FModuleManager::GetModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBShipTuning"));
		PropertyEditor.UnregisterCustomClassLayout(TEXT("SKKBScoreTuning"));
	}
}

IMPLEMENT_MODULE(FSeikanKyubinEditorModule, SeikanKyubinEditor)

#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "Modules/ModuleInterface.h"

DECLARE_LOG_CATEGORY_EXTERN(LogSeikanKyubinEditor, Log, All);

/** The game's editor module: details-panel customizations for the tuning assets, and editor-only tests. */
class FSeikanKyubinEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};

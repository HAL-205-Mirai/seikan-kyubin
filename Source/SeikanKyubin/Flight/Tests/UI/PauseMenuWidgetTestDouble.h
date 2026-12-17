#pragma once

#include "CoreMinimal.h"
#include "Flight/UI/PauseMenuWidget.h"
#include "PauseMenuWidgetTestDouble.generated.h"

class UFlightInputSettings;
class USKKBSettingRowWidgetTestDouble;

/** A pause menu with a widget tree built in C++: the two rows and the two buttons; the window mode is a plain flag. */
UCLASS()
class UPauseMenuWidgetTestDouble : public UPauseMenuWidget
{
	GENERATED_BODY()

public:
	using UPauseMenuWidget::Row_InvertY;
	using UPauseMenuWidget::Row_Fullscreen;
	using UPauseMenuWidget::Btn_Resume;
	using UPauseMenuWidget::Btn_Quit;
	using UPauseMenuWidget::AdvanceFade;

	/** The settings the menu reads and writes: a bare object, so no save slot is touched. */
	UPROPERTY() TObjectPtr<UFlightInputSettings> Settings;

	/** Stands in for the window mode, so a spec never changes the editor's window. */
	bool bFullscreen = false;

	void Assemble();
	void RunConstruct() { NativeConstruct(); }
	USKKBSettingRowWidgetTestDouble* GetInvertRow() const;
	USKKBSettingRowWidgetTestDouble* GetFullscreenRow() const;

protected:
	virtual UFlightInputSettings* GetInputSettings() const override { return Settings; }
	virtual bool ReadFullscreen() const override { return bFullscreen; }
	virtual void WriteFullscreen(bool bInFullscreen) override { bFullscreen = bInFullscreen; }
};

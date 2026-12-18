#pragma once

#include "CoreMinimal.h"
#include "UI/Components/SKKBSettingOptionWidget.h"
#include "SKKBSettingOptionWidgetTestDouble.generated.h"

class USKKBBox;

/** An option plate that builds its own widget tree when the row creates it: a label, a hit button, one SKKB Box and the body, outline and flash parts. */
UCLASS()
class USKKBSettingOptionWidgetTestDouble : public USKKBSettingOptionWidget
{
	GENERATED_BODY()

public:
	using USKKBSettingOptionWidget::Txt_Label;
	using USKKBSettingOptionWidget::Btn_Hit;
	using USKKBSettingOptionWidget::Body;
	using USKKBSettingOptionWidget::Outline;
	using USKKBSettingOptionWidget::Flash;
	using USKKBSettingOptionWidget::Motion;

	UPROPERTY() TObjectPtr<USKKBBox> Plate;

	virtual bool Initialize() override;

	void RunTick(float DeltaSeconds) { NativeTick(FGeometry(), DeltaSeconds); }

private:
	void Assemble();
};

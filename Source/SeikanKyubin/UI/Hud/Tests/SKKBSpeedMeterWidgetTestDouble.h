#pragma once

#include "CoreMinimal.h"
#include "UI/Hud/SKKBSpeedMeterWidget.h"
#include "SKKBSpeedMeterWidgetTestDouble.generated.h"

/** A speed meter with its widget tree built in C++: every BindWidget name of the Blueprint. */
UCLASS()
class USKKBSpeedMeterWidgetTestDouble : public USKKBSpeedMeterWidget
{
	GENERATED_BODY()

public:
	using USKKBSpeedMeterWidget::Img_Glow;
	using USKKBSpeedMeterWidget::Img_Shadow;
	using USKKBSpeedMeterWidget::Img_BarFill;
	using USKKBSpeedMeterWidget::Img_DriftFill;
	using USKKBSpeedMeterWidget::Img_DialFace;
	using USKKBSpeedMeterWidget::Img_DialFrame;
	using USKKBSpeedMeterWidget::Img_BarFrame;
	using USKKBSpeedMeterWidget::Clip_BarFill;
	using USKKBSpeedMeterWidget::Clip_DriftFill;
	using USKKBSpeedMeterWidget::Txt_Speed;

	void Assemble();
	void RunPreConstruct() { NativePreConstruct(); }
	void RunTick(float DeltaSeconds) { NativeTick(FGeometry(), DeltaSeconds); }
};

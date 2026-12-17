#pragma once

#include "CoreMinimal.h"
#include "UI/Button/SKKBHeroButtonWidget.h"
#include "SKKBHeroButtonWidgetTestDouble.generated.h"

class UMaterialInstanceDynamic;

/** A hero button with a widget tree built in C++: Hit, the plate box, the fill ring (with a material instance of M_UIRing) and the chevrons. */
UCLASS()
class USKKBHeroButtonWidgetTestDouble : public USKKBHeroButtonWidget
{
	GENERATED_BODY()

public:
	using USKKBHeroButtonWidget::Hit;
	using USKKBHeroButtonWidget::Img_FillRing;
	using USKKBHeroButtonWidget::Img_Chevrons;
	using USKKBHeroButtonWidget::Box;

	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	void Assemble();
	void RunInitialized() { NativeOnInitialized(); }
	void RunPreConstruct() { NativePreConstruct(); }
	void RunConstruct() { NativeConstruct(); }
	void RunTick(float DeltaSeconds) { NativeTick(FGeometry(), DeltaSeconds); }
	void EnterFocusPath() { NativeOnAddedToFocusPath(FFocusEvent()); }
	void LeaveFocusPath() { NativeOnRemovedFromFocusPath(FFocusEvent()); }
};

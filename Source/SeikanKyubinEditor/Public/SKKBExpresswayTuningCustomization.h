#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/**
 * Lays USKKBExpresswayTuning out as Shape, Flow, Exit and Pull, through the fields' real property handles, so the
 * fields' storage paths do not change.
 */
class FSKKBExpresswayTuningCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
};

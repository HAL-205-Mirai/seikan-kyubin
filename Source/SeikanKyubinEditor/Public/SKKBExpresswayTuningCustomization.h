#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/**
 * Lays USKKBExpresswayTuning out as Flow, Exit and Pull, through the fields' real property handles, so the fields'
 * storage paths do not change. The shape is on the ASKKBExpressway actor, not in this asset.
 */
class FSKKBExpresswayTuningCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
};

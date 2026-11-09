#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/**
 * Lays USeikanShipTuning out as Size, Flight and Camera, Effects and Body, with the real Body.* and Control.*
 * property handles, so the fields' storage paths do not change.
 */
class FSeikanShipTuningCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
};

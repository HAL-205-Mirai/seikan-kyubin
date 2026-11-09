#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/**
 * Lays USeikanScoreTuning's Score fields out in named groups, with the real Score.* property handles, so the
 * fields' storage paths do not change.
 */
class FSeikanScoreTuningCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
};

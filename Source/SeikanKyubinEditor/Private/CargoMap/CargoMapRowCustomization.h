#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

/** Shows one element of an array property of the viewed asset, expanded, and nothing else. */
class FCargoMapRowCustomization : public IDetailCustomization
{
public:
	FCargoMapRowCustomization(FName InArrayPropertyName, int32 InElementIndex);

	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;

private:
	FName ArrayPropertyName;
	int32 ElementIndex;
};

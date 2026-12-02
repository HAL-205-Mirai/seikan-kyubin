#pragma once

#include "CoreMinimal.h"
#include "Flow/SKKBFlowViewWidget.h"
#include "SKKBFlowViewWidgetTestDouble.generated.h"

/** A flow view whose reveal contents are two borders in a C++ built widget tree; the list can be replaced. */
UCLASS()
class USKKBFlowViewWidgetTestDouble : public USKKBFlowViewWidget
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<TObjectPtr<UWidget>> Contents;

	void Assemble();

protected:
	virtual TArray<UWidget*> GetRevealContents() const override;
};

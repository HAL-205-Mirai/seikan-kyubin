#pragma once

#include "CoreMinimal.h"
#include "Components/TextBlock.h"
#include "UI/Style/SKKBStyleProfile.h"
#include "SKKBText.generated.h"

/** A text block whose font is the font of its role in the style profile; its own Font is overwritten. */
UCLASS()
class SEIKANKYUBIN_API USKKBText : public UTextBlock
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance")
	ESKKBTextRole Role = ESKKBTextRole::Action;

	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif
};

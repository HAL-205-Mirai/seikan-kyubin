#pragma once

#include "CoreMinimal.h"
#include "Components/RichTextBlock.h"
#include "UI/Style/SKKBStyleProfile.h"
#include "SKKBRichText.generated.h"

namespace SKKBRichText
{
	/** Wraps the text in the colour tag: <c hex="RRGGBBAA">Text</>. The hex is the sRGB form of the colour. */
	SEIKANKYUBIN_API FText Coloured(const FText& Text, const FLinearColor& Colour);

	/** Reads RRGGBB or RRGGBBAA, with or without a leading #, as an sRGB colour; unset for anything else. */
	SEIKANKYUBIN_API TOptional<FLinearColor> ParseHex(const FString& Hex);
}

/** A rich text block whose font is the font of its role in the style profile, and that reads the colour tag <c hex="35C3EA">text</>. */
UCLASS()
class SEIKANKYUBIN_API USKKBRichText : public URichTextBlock
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance")
	ESKKBTextRole Role = ESKKBTextRole::Action;

	/** 0 keeps the role's size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Appearance", meta=(ClampMin="0"))
	int32 FontSizeOverride = 0;

	virtual void SynchronizeProperties() override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual void CreateDecorators(TArray<TSharedRef<class ITextDecorator>>& OutDecorators) override;
};

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"

/** Helpers for the C++-built widget trees (pause menu, key overlay). */
namespace FlightWidgets
{
	/** The UI's orange: the pause menu's lit buttons and hint, the key overlay's title and respawn bar. */
	inline const FLinearColor AccentColor(1.f, 0.55f, 0.1f, 1.f);

	/** A text block in Tree: the default font (with its CJK fallback) at Size points. */
	inline UTextBlock* MakeText(UWidgetTree* Tree, const FString& Text, int32 Size, const FLinearColor& Color = FLinearColor::White)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = Block->GetFont();
		Font.Size = Size;
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		return Block;
	}
}

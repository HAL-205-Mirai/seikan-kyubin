#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "KeyOverlayWidget.generated.h"

class UBorder;
class UGridPanel;
class UHorizontalBox;
class UProgressBar;
class UTextBlock;

/**
 * The live key list in the top-right corner: the current mode's keys for the device used last, in the chosen
 * language. Rebuilds itself when any of those change; hidden when the overlay is switched off, there is no ship, or
 * the ship has no control modes (the plugin ship). Created by AFCSPlayerController; builds its widget tree in C++.
 */
UCLASS()
class SEIKANKYUBIN_API UKeyOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Re-reads the settings and the ship; redraws the lines only when their text changed. Safe before the tree is built. */
	void Refresh();

	/** The title and lines as shown, one per line ("JET · Keyboard/Mouse\nNose down / up  W / S\n…"); empty when hidden. */
	UFUNCTION(BlueprintPure, Category = "Flight|Overlay")
	FString GetOverlayText() const { return ShownText; }

	/** True while the panel is on screen. */
	UFUNCTION(BlueprintPure, Category = "Flight|Overlay")
	bool IsShowing() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** Shown and hidden instead of the widget itself: a collapsed widget is not ticked, so it could never come back. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Panel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;

	UPROPERTY(Transient)
	TObjectPtr<UGridPanel> Lines;

	/** "Respawn" and a bar, shown while the respawn key is held. */
	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> RespawnRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RespawnText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> RespawnBar;

	FString ShownText;
};

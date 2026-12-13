#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Cargo/CargoColour.h"
#include "Styling/SlateBrush.h"
#include "SKKBHudPlanetTagCardWidget.generated.h"

class APlanet;
class UImage;
class UMaterialInterface;
class UTextBlock;
class UTexture2D;

/** One planet's tag card: its cargo colour, name, satisfaction and reward. The cells are painted, the rest is the WBP's tree. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudPlanetTagCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Show(const APlanet& Planet, const FText& Name);

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cargo")
	TMap<EPlanetColour, TObjectPtr<UTexture2D>> CubeIcons;

	/** The filled cells, in the planet's cargo colour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cargo")
	TMap<EPlanetColour, FLinearColor> CellColours;

	/** The filled cells of a satisfied planet; the material's U runs along the whole bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cells")
	TObjectPtr<UMaterialInterface> RainbowMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cells")
	FLinearColor CellTrackColour = FLinearColor::FromSRGBColor(FColor(0xDD, 0xE8, 0xF1));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cells")
	FLinearColor CellLineColour = FLinearColor::FromSRGBColor(FColor(0x1D, 0x3F, 0x86));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cells", meta = (ClampMin = "0"))
	float CellGap = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cells", meta = (ClampMin = "0"))
	float CellLineThickness = 2.f;

	/** One cell per satisfaction point up to this target; above it one bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Cells", meta = (ClampMin = "1"))
	int32 MaxCells = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Reward")
	FText UpgradeLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Reward")
	FText UpgradeDoneLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Reward")
	FText UnlockLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Reward")
	FText UnlockDoneLabel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Reward")
	FLinearColor LabelColour = FLinearColor::FromSRGBColor(FColor(0x3F, 0x55, 0x8F));

	/** The reward's type word once the planet is satisfied. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "PlanetTag|Reward")
	FLinearColor DoneColour = FLinearColor::FromSRGBColor(FColor(0x27, 0x9A, 0x72));

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Cube;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Name;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_Satisfaction;

	/** Shown in place of the satisfaction once the planet is satisfied. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SatisfiedPill;

	/** The cells' place; the cells are painted over it. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> Cells;

	/** Collapsed for a planet without a reward. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> RewardRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_RewardIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_RewardName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> Txt_RewardType;

private:
	FSlateBrush RainbowBrush;
	FSlateBrush BoxBrush;
	int32 PaintedSatisfaction = 0;
	int32 PaintedTarget = 0;
	EPlanetColour PaintedColour = EPlanetColour::None;
};

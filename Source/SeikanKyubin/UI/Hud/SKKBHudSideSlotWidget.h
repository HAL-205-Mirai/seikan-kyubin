#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SKKBHudSideSlotWidget.generated.h"

class UImage;
class UMaterialInstanceDynamic;
class USizeBox;
struct FSKKBHudRewardLightLook;
class UTextBlock;
class UTexture2D;

/** One slot of the top-right UPGRADE and CARGO rows: an icon on a framed plate, an optional level number and an ink overlay for the disabled look. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudSideSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** DisabledShare 1 shows the disabled look, 0 the plain one; an unset Level hides the number. */
	void Show(UTexture2D* Icon, TOptional<int32> Level, float DisabledShare);

	/** The reward light over the plate, its ring and star, and the level number's punch. */
	void ShowLight(const FSKKBHudRewardLightLook& Look);

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;

	/** The icon's box, centred on the plate: the slot's size less the icon's inset on each side. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideSlot", meta = (ClampMin = "0"))
	float IconSize = 48.f;

	/** The ink overlay's opacity at the full disabled look. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideSlot", meta = (ClampMin = "0", ClampMax = "1"))
	float DisabledAlpha = 0.55f;

	/** The level number's centre (X) and baseline (Y), as shares of the icon's box. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideSlot")
	FVector2D LevelPosition = FVector2D(0.815, 0.89875);

	/** Holds the icon and the level number; sized to IconSize. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USizeBox> IconBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> Img_Icon;

	/** In an Overlay inside IconBox, aligned top left: placed from LevelPosition. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Txt_Level;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> DisabledOverlay;

	/** The star's centre from the slot's centre, as shares of the slot's size. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideSlot|Reward")
	FVector2D StarOffset = FVector2D(0.4, -0.4);

	/** Under the icon; its material (M_UIRewardSlotLight) takes the scalars Light and White. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> LightGlow;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LightRing;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LightStar;

private:
	void PlaceLevel();

	TOptional<int32> ShownLevel;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LightMaterial;
};

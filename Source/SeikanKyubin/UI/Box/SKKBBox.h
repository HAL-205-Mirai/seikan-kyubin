#pragma once

#include "CoreMinimal.h"
#include "Components/ContentWidget.h"
#include "Styling/SlateBrush.h"
#include "UI/Box/SKKBBoxLook.h"
#include "UI/Motion/SKKBMotionProfile.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "SKKBBox.generated.h"

class SBorder;
class SSKKBPlateLeaf;
class UMaterialInstanceDynamic;
class UMaterialInterface;

/**
 * One plate drawn by the plate material behind one child. The box sizes to the child plus the padding, leans the child with the plate's slant,
 * multiplies the Content colour into the child and holds its look for each state.
 */
UCLASS()
class SEIKANKYUBIN_API USKKBBox : public UContentWidget
{
	GENERATED_BODY()

public:
	USKKBBox();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Content")
	FMargin Padding;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Look")
	FSKKBBoxLook Look;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="States")
	FSKKBBoxStates States;

	/** Every value except the selection radius. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion")
	FSKKBTransition Transition;

	/** The radius of the selection fill. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Motion")
	FSKKBTransition SelectionTransition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, AdvancedDisplay, Category="Plate")
	TSoftObjectPtr<UMaterialInterface> Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Plate/M_UIPlate.M_UIPlate")));

	/** Where the selection fill grows from, in shares of the plate's width and height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FVector2D SelectionOrigin = FVector2D(0.5, 0.5);

	/** Blends from what the box shows now to the state's look. */
	UFUNCTION(BlueprintCallable, Category="Box")
	void SetState(ESKKBUIState InState);

	/** Shows the state's look at once. */
	UFUNCTION(BlueprintCallable, Category="Box")
	void SnapToState(ESKKBUIState InState);

	UFUNCTION(BlueprintPure, Category="Box")
	ESKKBUIState GetState() const { return State; }

	void Advance(float DeltaSeconds);

	/** What the plate shows now. */
	const FSKKBPlateParams& GetParams() const { return Current; }

	/** The colour multiplied into the child now. */
	const FLinearColor& GetContentColor() const { return CurrentContentColor; }

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent) override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;

private:
	UFUNCTION() void HandlePaletteChanged();
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	FSKKBPlateParams ResolveTarget(const FSKKBBoxLook& StateLook) const;
	FLinearColor ResolveContentColor(const FSKKBBoxLook& StateLook) const;
	void ShowVisible(bool bShow);
	void ApplyChildShear();
	void RetargetForPlateSize(const FVector2D& LocalSize);
	void TickPlate(const FVector2D& LocalSize, float DeltaSeconds);
	void WriteMaterial(const FVector2D& LocalSize);

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;

	TSharedPtr<SSKKBPlateLeaf> Leaf;
	TSharedPtr<SBorder> ContentHolder;
	FSlateBrush Brush;

	ESKKBUIState State = ESKKBUIState::Default;
	FSKKBPlateParams From;
	FSKKBPlateParams To;
	FSKKBPlateParams Current;
	FLinearColor FromContentColor = FLinearColor::White;
	FLinearColor ToContentColor = FLinearColor::White;
	FLinearColor CurrentContentColor = FLinearColor::White;
	float ElapsedSeconds = 0.f;
	float TransitionSeconds = 0.f;
	float SelectionSeconds = 0.f;
	bool bTransitionDone = true;
	bool bShowsAState = false;
	bool bMaterialStale = true;
	FVector2D PlateSize = FVector2D::ZeroVector;
	FVector2D WrittenSize = FVector2D::ZeroVector;
	TOptional<ESlateVisibility> VisibilityBeforeCollapse;
};

class UWidgetTree;

namespace SKKBBoxState
{
	/** Shows the state's look at once on every SKKB Box in the tree. */
	SEIKANKYUBIN_API void SnapTree(const UWidgetTree& Tree, ESKKBUIState State);

	/** The same for Root, its children and, when Root is a user widget, its own tree. */
	SEIKANKYUBIN_API void SnapSubtree(UWidget& Root, ESKKBUIState State);
}

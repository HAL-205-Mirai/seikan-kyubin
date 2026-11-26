#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Styling/SlateBrush.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "SKKBPlate.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;

/** One plate drawn by the plate material in the look of a plate style; it blends from one style to the next. */
UCLASS()
class SEIKANKYUBIN_API USKKBPlate : public UWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	TObjectPtr<USKKBPlateStyle> Style;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	TSoftObjectPtr<UMaterialInterface> Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/UI/Plate/M_UIPlate.M_UIPlate")));

	/** Where the selection fill grows from, in shares of the plate's width and height. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Plate")
	FVector2D SelectionOrigin = FVector2D(0.5, 0.5);

	UFUNCTION(BlueprintCallable, Category="Plate")
	void SetStyle(USKKBPlateStyle* InStyle);

	/** Blends from what the plate shows now; the selection radius takes SelectionFillSeconds and eases out. */
	UFUNCTION(BlueprintCallable, Category="Plate")
	void TransitionTo(USKKBPlateStyle* InStyle, float Seconds, float SelectionFillSeconds);

	UFUNCTION(BlueprintCallable, Category="Plate")
	void SetSelectionOrigin(FVector2D InOrigin);

	/** Shears Content against the slant of the plate's style, so text and icons lean with a slanted plate; a plate that is not slanted clears the shear. */
	UFUNCTION(BlueprintCallable, Category="Plate")
	void ShearToSlant(UWidget* Content) const;

	void Advance(float DeltaSeconds);

	const FSKKBPlateParams& GetParams() const { return Current; }

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION() void HandlePaletteChanged();

	FSKKBPlateParams ResolveStyle(const USKKBPlateStyle* InStyle) const;
	void TickPlate(const FVector2D& LocalSize, float DeltaSeconds);
	void WriteMaterial(const FVector2D& LocalSize);

	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;

	TSharedPtr<class SSKKBPlateLeaf> Leaf;
	FSlateBrush Brush;
	FSKKBPlateParams From;
	FSKKBPlateParams To;
	FSKKBPlateParams Current;
	float ElapsedSeconds = 0.f;
	float TransitionSeconds = 0.f;
	float SelectionSeconds = 0.f;
	bool bTransitionDone = true;
	bool bMaterialStale = true;
	FVector2D WrittenSize = FVector2D::ZeroVector;
};

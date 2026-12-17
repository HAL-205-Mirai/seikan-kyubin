#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Curves/CurveFloat.h"
#include "Score/SKKBScoreComponent.h"
#include "UI/Hud/SKKBHudOrderFrame.h"
#include "UI/Hud/SKKBHudReveal.h"
#include "UI/Hud/SKKBHudRewardLight.h"
#include "UI/Hud/SKKBHudRuleHint.h"
#include "UI/Hud/SKKBHudToastQueue.h"
#include "ViewFlowInterfaces.h"
#include "SKKBHudWidget.generated.h"

class USKKBHudComboWidget;
class USKKBHudControlHintsWidget;
class USKKBHudDestinationArrowWidget;
class USKKBHudMissionBarWidget;
class USKKBHudOrderTicketWidget;
class USKKBHudCargoRowWidget;
class USKKBHudPlanetTagWidget;
class USKKBHudUpgradeRowWidget;
class USKKBHudScoreViewModel;
class USKKBHudScoreWidget;
class USKKBHudShiftCardWidget;
class USKKBHudToastWidget;
class USKKBHudTimeViewModel;
class USKKBHudWaypointLayerWidget;
class USKKBSpeedMeterViewModel;
class USKKBSpeedMeterWidget;
class UViewFlowTiltBox;
class UImage;
class URetainerBox;
class ASKKBGameState;
class ASKKBShipPawn;
class UCargoTypeDefinition;
class USKKBProgressionComponent;
enum class EHudSound : uint8;
enum class EShipUpgrade : uint8;

namespace SKKBHudTilt
{
	/** The tilt box perspective for a field of view in degrees across the speed meter's 560-unit reference box; the field of view is clamped to 10-170, the camera's range. */
	SEIKANKYUBIN_API float PerspectiveForFov(float FovDegrees);
}

namespace SKKBHudRewardToast
{
	/** Format takes {Name} and {Level}. */
	SEIKANKYUBIN_API FSKKBHudToastMessage ForUpgrade(const FText& Format, const FText& Name, const FLinearColor& NameColour, UTexture2D* Icon, int32 NewLevel);

	/** Format takes {Name}. */
	SEIKANKYUBIN_API FSKKBHudToastMessage ForUnlock(const FText& Format, const FText& Name, const FLinearColor& NameColour, UTexture2D* Icon);
}

/**
 * The HUD. It owns the viewmodels, feeds them from the player's ship each tick and hands them to the child views.
 * The view flow shows it in the gameplay view and collapses it in the others; a collapsed HUD does not tick.
 */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBHudWidget : public UUserWidget, public IViewFlowRevealable
{
	GENERATED_BODY()

public:
	USKKBHudWidget(const FObjectInitializer& ObjectInitializer);

	float GetMeterTiltFovAtSpeed(float SpeedMs) const;

	/** Sets the meter tilt's perspective for the speed and redraws the tilt. */
	void RefreshMeterTilt(float SpeedMs) const;

	float GetShiftEndDelayS() const { return ShiftEndDelayS; }

	/** False without a toast, or when 10 messages already wait: the message is ignored. */
	UFUNCTION(BlueprintCallable, Category="Hud")
	bool PushToast(const FSKKBHudToastMessage& Message);

	/** Bind OnDismiss here; null when the HUD has no toast. */
	UFUNCTION(BlueprintPure, Category="Hud")
	USKKBHudToastWidget* GetToast() const { return Toast; }

	virtual void SetFlowReveal_Implementation(float Progress, bool bInteractive) override;
	virtual void SetFlowIrisActive_Implementation(bool bActive) override;

protected:
	/** The speed meter tilt's field of view in degrees by the ship's speed in m/s. A wider one makes the perspective stronger. */
	UPROPERTY(EditAnywhere, Category="Hud")
	FRuntimeFloatCurve MeterTiltFovBySpeed;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidget))
	TObjectPtr<USKKBSpeedMeterWidget> SpeedMeter;

	/** Wraps the whole HUD. It draws through its iris material while the flow's iris is over the HUD. */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<URetainerBox> IrisRetainer;

	/** The box that leans the speed meter towards the screen centre. */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<UViewFlowTiltBox> MeterTilt;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudScoreWidget> Score;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<UUserWidget> Time;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudComboWidget> Combo;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudOrderTicketWidget> OrderTicket;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudMissionBarWidget> MissionBar;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudWaypointLayerWidget> WaypointLayer;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudDestinationArrowWidget> DestinationArrow;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudPlanetTagWidget> PlanetTag;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudUpgradeRowWidget> UpgradeRow;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudCargoRowWidget> CargoRow;

	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudToastWidget> Toast;

	/** The control hints; the waypoints and the planet tag keep clear of it. */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudControlHintsWidget> ControlHints;

	/** The round's start card, shown during the opening. */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudShiftCardWidget> ShiftStart;

	/** The round's end card, shown after the HUD has hidden. */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<USKKBHudShiftCardWidget> ShiftEnd;

	/**
	 * The reward mote: the last child of the root canvas, anchored top left with alignment (1, 0.5), its head at the right end.
	 * Its material (M_UIRewardMote) takes the scalar Aspect, its length over its height.
	 */
	UPROPERTY(BlueprintReadOnly, Category="Hud", meta=(BindWidgetOptional))
	TObjectPtr<UImage> Img_RewardMote;

	UPROPERTY(EditAnywhere, Category="Hud|Reward")
	FSKKBHudRewardMoteTuning RewardMote;

	/** Pushed when the ship picks up a special order; its icon is the cargo's. After its dismiss the MISSION bar's hints flash. */
	UPROPERTY(EditAnywhere, Category="Hud|Toast")
	FSKKBHudToastMessage SpecialOrderStartToast;

	UPROPERTY(EditAnywhere, Category="Hud|Boundary Warning")
	FText BoundaryWarningText;

	UPROPERTY(EditAnywhere, Category="Hud|Boundary Warning")
	TObjectPtr<UTexture2D> BoundaryWarningIcon;

	/** Pushed when an upgrade level goes up. {Name} is the upgrade's display name, {Level} the new level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Toast")
	FText UpgradeToastFormat;

	/** Pushed when a cargo is unlocked. {Name} is the cargo's display name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Toast")
	FText UnlockToastFormat;

	/** The colour of an upgrade's name in its toast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Toast")
	FLinearColor UpgradeToastNameColour = FLinearColor(0.871367f, 0.093059f, 0.346704f);

	/** The end card starts this long after the round's end, when the HUD has hidden. */
	UPROPERTY(EditAnywhere, Category="Hud", meta=(ClampMin="0.0", Units="s"))
	float ShiftEndDelayS = 1.f;

	UPROPERTY(EditAnywhere, Category="Hud")
	FSKKBHudRevealTuning Reveal;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void FeedCarriedOrder(const UDeliveryOrder* Carried, float DeltaSeconds);
	void FeedShiftCards();
	void RequestTitleSounds(const USKKBHudShiftCardWidget& Card, EHudSound StartSound, EHudSound LandSound) const;
	float GetRoundReveal(const ASKKBGameState* GameState) const;
	void ApplyReveal(float Opacity);
	/** Flies the mote from the ship to the slot that waits for the flash, over the last FlightS before it. */
	void FlyRewardMote(const FGeometry& MyGeometry, const ASKKBShipPawn* Ship) const;
	void PushRuleToasts(const UDeliveryOrder& Carried, const FSKKBHudRuleToastFrame& Frame);
	FSKKBHudToastMessage MakeSpecialOrderToast(const UDeliveryOrder& Order, const FText& Text, ESKKBOrderToastKind Kind) const;

	UFUNCTION()
	void HandleToastDismissed(const FSKKBHudToastMessage& Message);

	/** The game state's progression component may not exist yet at construct: NativeTick tries again until it is bound. */
	void BindProgression();
	void UnbindProgression();
	void HandleUpgradeRaised(EShipUpgrade Upgrade, int32 NewLevel);
	void HandleCargoUnlocked(const UCargoTypeDefinition& Cargo);

	TWeakObjectPtr<USKKBProgressionComponent> BoundProgression;
	FDelegateHandle UpgradeRaisedHandle;
	FDelegateHandle CargoUnlockedHandle;

	FSKKBHudOrderTracker OrderTracker;

	FSKKBHudRuleToasts RuleToasts;

	/** Keeps the last carried order alive after the board drops it, so the tracker can read its final state. */
	UPROPERTY(Transient)
	TObjectPtr<const UDeliveryOrder> LastCarriedOrder;

	/** The tick's one drain of the score queue: this widget is the queue's only reader, and later components read the notices from here. */
	FSKKBScoreDrain LastScoreDrain;

	UPROPERTY(Transient)
	TObjectPtr<USKKBSpeedMeterViewModel> SpeedMeterViewModel;

	UPROPERTY(Transient)
	TObjectPtr<USKKBHudScoreViewModel> ScoreViewModel;

	UPROPERTY(Transient)
	TObjectPtr<USKKBHudTimeViewModel> TimeViewModel;
};

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Hud/SKKBSpeedMeterMotion.h"
#include "SKKBSpeedMeterWidget.generated.h"

class UImage;
class USizeBox;
class USKKBText;

/** The speed meter: a dial with the speed, a bar whose fill is a clipped texture, and a drift strip drawn by a material. A viewmodel drives it through View Bindings. */
UCLASS(Abstract)
class SEIKANKYUBIN_API USKKBSpeedMeterWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName DialFrameColourToken = TEXT("accent");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName DialRingColourToken = TEXT("dim");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName DialFaceColourToken = TEXT("bg");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName InkColourToken = TEXT("ink");

	/** One colour per bar level, lowest first; the ring takes the first up to its maximum and the last above it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour")
	TArray<FLinearColor> BarLevelColours = {
		FLinearColor::FromSRGBColor(FColor(0x6B, 0xA5, 0xF1)),
		FLinearColor::FromSRGBColor(FColor(0xEA, 0xC5, 0x48)),
		FLinearColor::FromSRGBColor(FColor(0xCD, 0x2F, 0x58)) };

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName BarTrackColourToken = TEXT("dim");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Colour", meta=(GetOptions="GetThemeTokenOptions"))
	FName BarFrameColourToken = TEXT("accent");

	/** Width of a clip box at a value of 0, in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Fill", meta=(ClampMin="0"))
	float FillMinWidth = 176.f;

	/** Width of a clip box at a value of 1, in stage units. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Fill", meta=(ClampMin="0"))
	float FillMaxWidth = 416.f;

	/** The boost energy bar (0 to 1). In the designer this is a preview value; the binding drives it in game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetBoostEnergy01, Category="Speed Meter|Fill", meta=(ClampMin="0", ClampMax="1"))
	float BoostEnergy01 = 0.6f;

	/** The drift strip (0 to 1 over the 3 charge levels). In the designer this is a preview value; the HUD feeds it from the ship's drift charge in game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetDrift01, Category="Speed Meter|Fill", meta=(ClampMin="0", ClampMax="1"))
	float Drift01 = 0.55f;

	/** Boost energy values where the level rises; they match the dividers drawn in T_SpeedMeter_BarFrame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Fill")
	TArray<float> BarLevelThresholds = { 1.f / 3.f, 0.75f };

	/** True while the afterburner burns the boost energy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetBurning, Category="Speed Meter|Fill")
	bool bBurning = false;

	/** Ship speed in m/s for the ring. In the designer this is a preview value; the binding drives it in game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetSpeedMs, Category="Speed Meter|Dial", meta=(ClampMin="0"))
	float SpeedMs = 60.f;

	/** End of the ring's first (cruise) round: the ship's top speed. In the designer this is a preview value; the binding drives it in game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetCruiseCapMs, Category="Speed Meter|Dial", meta=(ClampMin="1"))
	float CruiseCapMs = 60.f;

	/** End of the ring's second (afterburner) round: the ship's boost cap. In the designer this is a preview value; the binding drives it in game. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, BlueprintSetter=SetBoostCapMs, Category="Speed Meter|Dial", meta=(ClampMin="1"))
	float BoostCapMs = 100.f;

	/** End of the ring's third (expressway) round, where the rainbow runs; keep it at the expressway tuning's FlowTopSpeedMs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Dial", meta=(ClampMin="1"))
	float ExpresswayTopSpeedMs = 372.f;

	/** Scale of an average speed objective on the mission bar. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Dial", meta=(ClampMin="1"))
	float DialMaxSpeedMs = 100.f;

	/** The impulse bands reach their top scroll speed this many m/s above the boost cap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Dial", meta=(ClampMin="1"))
	float DialOverSpeedAboveBoostMs = 20.f;

	/** The impulse bands (rotating star) start at this share of the first round. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Dial", meta=(ClampMin="0", ClampMax="1"))
	float DialImpulseStartShare = 0.5f;

	/** The impulse bands fade in over this many m/s after their start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Dial", meta=(ClampMin="0"))
	float DialImpulseRampMs = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Speed Meter|Motion", meta=(ShowOnlyInnerProperties))
	FSKKBSpeedMeterMotionParams Motion;

	UFUNCTION(BlueprintCallable, Category="Speed Meter")
	void SetBoostEnergy01(float InBoostEnergy01);

	UFUNCTION(BlueprintCallable, Category="Speed Meter")
	void SetDrift01(float InDrift01);

	UFUNCTION(BlueprintCallable, Category="Speed Meter")
	void SetBurning(bool bInBurning);

	UFUNCTION(BlueprintCallable, Category="Speed Meter")
	void SetSpeedMs(float InSpeedMs);

	UFUNCTION(BlueprintCallable, Category="Speed Meter")
	void SetCruiseCapMs(float InCruiseCapMs);

	UFUNCTION(BlueprintCallable, Category="Speed Meter")
	void SetBoostCapMs(float InBoostCapMs);

	/** Writes the theme colours to every image and to both texts. */
	void ApplyTheme();

	/** Colour of a bar level; an out-of-range level takes the nearest entry. */
	FLinearColor GetBarLevelColour(int32 Level) const;

	float GetDialMaxSpeedMs() const { return DialMaxSpeedMs; }

	/** The round and fill the speed ring drew last. */
	const FSKKBRoundLook& GetDialLook() const { return DialLook; }

	/** Strength of the rotating star the speed ring drew last, 0..1. */
	float GetDialImpulse01() const { return DialImpulse01; }

	/** The level and fill the drift strip drew last. */
	const FSKKBRoundLook& GetDriftLook() const { return DriftLook; }

	/** The white flash mix the drift strip drew last, 0..1. */
	float GetDriftFlash01() const { return DriftFlash01; }

protected:
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_Glow;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_Shadow;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_BarTrack;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<USizeBox> Clip_BarFill;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_BarFill;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_DriftTrack;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<USizeBox> Clip_DriftFill;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_DriftFill;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_BarFrame;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_DialFrame;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_DialRing;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_DialSpeed;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<UImage> Img_DialFace;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<USKKBText> Txt_Speed;
	UPROPERTY(BlueprintReadOnly, Category="Speed Meter", meta=(BindWidget)) TObjectPtr<USKKBText> Txt_Unit;

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandlePaletteChanged();
	UFUNCTION() TArray<FName> GetThemeTokenOptions() const;

	void ApplyDriftFill(float DeltaSeconds);
	void ApplyMotionLook(const FSKKBSpeedMeterMotionOutput& Output);
	void ApplyDialSpeed(float DeltaSeconds);
	float WidthAt(float Value01) const;
	float GetFillImageWidth(const UImage& Image) const;
	void UpdateDriftFlash(float DeltaSeconds);

	FSKKBSpeedMeterMotionState MotionState;
	/** Turns the impulse bands have travelled, 0..1; summed here because the scroll speed changes with the ship speed. */
	float DialImpulsePhase = 0.f;
	/** Below 0 means not started: the first use takes the real value. */
	float DisplayedDrift01 = -1.f;
	/** Below 0 means not started: the first sample is not a rise. */
	float PreviousDrift01 = -1.f;
	float SecondsSinceDriftRise = TNumericLimits<float>::Max();
	float DriftFlashClock = 0.f;
	FSKKBRoundLook DriftLook;
	FSKKBRoundLook DialLook;
	float DialImpulse01 = 0.f;
	float DriftFlash01 = 0.f;
};

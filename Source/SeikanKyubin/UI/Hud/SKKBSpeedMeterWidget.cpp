#include "UI/Hud/SKKBSpeedMeterWidget.h"

#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SizeBox.h"
#include "Engine/GameInstance.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "UI/Style/SKKBText.h"

void USKKBSpeedMeterWidget::SetBoostEnergy01(float InBoostEnergy01)
{
	BoostEnergy01 = FMath::Clamp(InBoostEnergy01, 0.f, 1.f);
}

void USKKBSpeedMeterWidget::SetDrift01(float InDrift01)
{
	Drift01 = FMath::Clamp(InDrift01, 0.f, 1.f);
}

void USKKBSpeedMeterWidget::SetBurning(bool bInBurning)
{
	bBurning = bInBurning;
}

void USKKBSpeedMeterWidget::SetSpeedMs(float InSpeedMs)
{
	SpeedMs = FMath::Max(InSpeedMs, 0.f);
}

void USKKBSpeedMeterWidget::SetCruiseCapMs(float InCruiseCapMs)
{
	CruiseCapMs = FMath::Max(InCruiseCapMs, 1.f);
}

void USKKBSpeedMeterWidget::SetBoostCapMs(float InBoostCapMs)
{
	BoostCapMs = FMath::Max(InBoostCapMs, 1.f);
}

void USKKBSpeedMeterWidget::ApplyDialSpeed(float DeltaSeconds)
{
	DialLook = SKKBSpeedMeterMotion::DialLook(SpeedMs, CruiseCapMs, BoostCapMs, ExpresswayTopSpeedMs);
	const float ImpulseStartMs = CruiseCapMs * DialImpulseStartShare;
	DialImpulse01 = SKKBSpeedMeterMotion::Impulse01(SpeedMs, ImpulseStartMs + DialImpulseRampMs, DialImpulseRampMs);
	UMaterialInstanceDynamic* Ring = Img_DialSpeed->GetDynamicMaterial();
	if (!Ring)
	{
		return;
	}
	const float OverSpeed01 = SKKBSpeedMeterMotion::OverSpeed01(SpeedMs, BoostCapMs, BoostCapMs + DialOverSpeedAboveBoostMs);
	const float ScrollSpeed = FMath::Lerp(Motion.DialImpulseScrollSpeed, Motion.DialImpulseScrollSpeedOver, OverSpeed01);
	DialImpulsePhase = FMath::Frac(DialImpulsePhase + ScrollSpeed * DeltaSeconds);

	Ring->SetScalarParameterValue(TEXT("Speed01"), DialLook.SegmentFill01);
	Ring->SetScalarParameterValue(TEXT("Impulse"), DialImpulse01);
	Ring->SetVectorParameterValue(TEXT("FillColor"), GetBarLevelColour(DialLook.Segment));
	Ring->SetVectorParameterValue(TEXT("BackColor"), DialLook.bHasBack ? GetBarLevelColour(DialLook.Segment - 1) : FLinearColor::Transparent);
	Ring->SetScalarParameterValue(TEXT("HasBack"), DialLook.bHasBack ? 1.f : 0.f);
	Ring->SetScalarParameterValue(TEXT("Rainbow"), DialLook.bRainbow ? 1.f : 0.f);
	Ring->SetScalarParameterValue(TEXT("RainbowScrollSpeed"), Motion.RainbowScrollSpeed);
	Ring->SetScalarParameterValue(TEXT("RainbowRepeat"), Motion.RainbowRepeat);
	Ring->SetScalarParameterValue(TEXT("RainbowSaturation"), Motion.RainbowSaturation);
	Ring->SetScalarParameterValue(TEXT("ImpulsePhase"), DialImpulsePhase);
	Ring->SetScalarParameterValue(TEXT("ImpulseCount"), Motion.DialImpulseCount);
	Ring->SetScalarParameterValue(TEXT("HeadFade"), Motion.DialHeadFade);
	Ring->SetScalarParameterValue(TEXT("ImpulseTailLength"), Motion.DialImpulseTailLength);
	Ring->SetScalarParameterValue(TEXT("ImpulseStarSize"), Motion.DialImpulseStarSize);
}

FLinearColor USKKBSpeedMeterWidget::GetBarLevelColour(int32 Level) const
{
	if (BarLevelColours.IsEmpty())
	{
		return FLinearColor::White;
	}
	return BarLevelColours[FMath::Clamp(Level, 0, BarLevelColours.Num() - 1)];
}

void USKKBSpeedMeterWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ApplyMotionLook(SKKBSpeedMeterMotion::Step(MotionState, BoostEnergy01, bBurning, InDeltaTime, Motion, BarLevelThresholds));
	ApplyDriftFill(InDeltaTime);
	ApplyDialSpeed(InDeltaTime);
}

float USKKBSpeedMeterWidget::GetFillImageWidth(const UImage& Image) const
{
	const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Image.Slot);
	return CanvasSlot ? CanvasSlot->GetSize().X : Image.GetBrush().GetImageSize().X;
}

void USKKBSpeedMeterWidget::ApplyMotionLook(const FSKKBSpeedMeterMotionOutput& Output)
{
	const FLinearColor LevelColour = GetBarLevelColour(Output.Level);

	Clip_BarFill->SetWidthOverride(WidthAt(Output.DisplayedEnergy01));

	FLinearColor GlowColour = Output.bRainbow ? FLinearColor::White : LevelColour;
	GlowColour.A = Output.Glow01 * Motion.GlowMaxOpacity;
	Img_Glow->SetColorAndOpacity(GlowColour);
	Txt_Speed->SetRenderScale(FVector2D(Output.TextScale));

	UMaterialInstanceDynamic* Fill = Img_BarFill->GetDynamicMaterial();
	if (!Fill)
	{
		Img_BarFill->SetColorAndOpacity(LevelColour);
		return;
	}

	const float ImageWidth = GetFillImageWidth(*Img_BarFill);
	Img_BarFill->SetColorAndOpacity(FLinearColor::White);
	Fill->SetVectorParameterValue(TEXT("FillColor"), LevelColour);
	Fill->SetScalarParameterValue(TEXT("Rainbow"), Output.bRainbow ? 1.f : 0.f);
	Fill->SetScalarParameterValue(TEXT("Flash"), Output.Flash01);
	Fill->SetScalarParameterValue(TEXT("HeadGlow"), Output.HeadGlow01);
	Fill->SetScalarParameterValue(TEXT("HeadPosition"), ImageWidth > 0.f ? WidthAt(Output.DisplayedEnergy01) / ImageWidth : 0.f);
	Fill->SetScalarParameterValue(TEXT("RainbowScrollSpeed"), Motion.RainbowScrollSpeed);
	Fill->SetScalarParameterValue(TEXT("RainbowRepeat"), Motion.RainbowRepeat);
	Fill->SetScalarParameterValue(TEXT("HeadGlowWidth"), Motion.HeadGlowWidth);
	Fill->SetScalarParameterValue(TEXT("RainbowSaturation"), Motion.RainbowSaturation);
}

float USKKBSpeedMeterWidget::WidthAt(float Value01) const
{
	return FMath::Lerp(FillMinWidth, FillMaxWidth, Value01);
}

void USKKBSpeedMeterWidget::UpdateDriftFlash(float DeltaSeconds)
{
	if (PreviousDrift01 < 0.f)
	{
		PreviousDrift01 = Drift01;
	}
	SecondsSinceDriftRise = Drift01 > PreviousDrift01 ? 0.f : SecondsSinceDriftRise + DeltaSeconds;
	PreviousDrift01 = Drift01;

	const bool bFlashing = Drift01 > 0.f && !DriftLook.bRainbow && SecondsSinceDriftRise <= Motion.DriftChargingHoldSeconds;
	DriftFlashClock = bFlashing ? DriftFlashClock + DeltaSeconds : 0.f;
	DriftFlash01 = bFlashing ? SKKBSpeedMeterMotion::Pulse01(DriftFlashClock, Motion.DriftFlashHz, Motion) * Motion.DriftFlashStrength : 0.f;
}

void USKKBSpeedMeterWidget::ApplyDriftFill(float DeltaSeconds)
{
	DisplayedDrift01 = SKKBSpeedMeterMotion::Approach(DisplayedDrift01, Drift01, DeltaSeconds, Motion.FillInterpSpeed);
	DriftLook = SKKBSpeedMeterMotion::DriftLook(DisplayedDrift01);
	UpdateDriftFlash(DeltaSeconds);

	const FLinearColor FillColour = GetBarLevelColour(DriftLook.Segment);
	UMaterialInstanceDynamic* Strip = Img_DriftFill->GetDynamicMaterial();
	if (!Strip)
	{
		Img_DriftFill->SetColorAndOpacity(FillColour);
		Clip_DriftFill->SetWidthOverride(WidthAt(DriftLook.SegmentFill01));
		return;
	}

	const float ImageWidth = GetFillImageWidth(*Img_DriftFill);
	// The whole image, not WidthAt(1): the head star reaches past the strip's end.
	Clip_DriftFill->SetWidthOverride(ImageWidth);
	Img_DriftFill->SetColorAndOpacity(FLinearColor::White);
	Strip->SetVectorParameterValue(TEXT("FillColor"), FillColour);
	Strip->SetVectorParameterValue(TEXT("BackColor"), DriftLook.bHasBack ? GetBarLevelColour(DriftLook.Segment - 1) : FLinearColor::Transparent);
	Strip->SetScalarParameterValue(TEXT("HasBack"), DriftLook.bHasBack ? 1.f : 0.f);
	Strip->SetScalarParameterValue(TEXT("HeadPosition"), ImageWidth > 0.f ? WidthAt(DriftLook.SegmentFill01) / ImageWidth : 0.f);
	Strip->SetScalarParameterValue(TEXT("Flash"), DriftFlash01);
	Strip->SetScalarParameterValue(TEXT("HeadFade"), Motion.DriftHeadFade);
	Strip->SetScalarParameterValue(TEXT("StarSize"), DisplayedDrift01 > 0.f && !DriftLook.bRainbow ? Motion.DriftStarSize : 0.f);
	Strip->SetScalarParameterValue(TEXT("Rainbow"), DriftLook.bRainbow ? 1.f : 0.f);
	Strip->SetScalarParameterValue(TEXT("RainbowScrollSpeed"), Motion.RainbowScrollSpeed);
	Strip->SetScalarParameterValue(TEXT("RainbowRepeat"), Motion.RainbowRepeat);
	Strip->SetScalarParameterValue(TEXT("RainbowSaturation"), Motion.RainbowSaturation);
}

void USKKBSpeedMeterWidget::ApplyTheme()
{
	const auto Tint = [this](UImage* Image, FName Token)
	{
		if (Image)
		{
			Image->SetColorAndOpacity(UThemePaletteLibrary::GetThemeColor(this, Token));
		}
	};
	Tint(Img_DialFrame, DialFrameColourToken);
	Tint(Img_Shadow, DialFrameColourToken);
	Tint(Img_DialRing, DialRingColourToken);
	Tint(Img_DialFace, DialFaceColourToken);
	Tint(Img_BarTrack, BarTrackColourToken);
	Tint(Img_DriftTrack, BarTrackColourToken);
	Tint(Img_BarFrame, BarFrameColourToken);

	const FSlateColor Ink = UThemePaletteLibrary::GetThemeSlateColor(this, InkColourToken);
	if (Txt_Speed)
	{
		Txt_Speed->SetColorAndOpacity(Ink);
	}
	if (Txt_Unit)
	{
		Txt_Unit->SetColorAndOpacity(Ink);
	}

	FSKKBSpeedMeterMotionState PreviewState;
	ApplyMotionLook(SKKBSpeedMeterMotion::Step(PreviewState, BoostEnergy01, false, 0.f, Motion, BarLevelThresholds));
	if (Img_DialSpeed)
	{
		ApplyDialSpeed(0.f);
	}
}

void USKKBSpeedMeterWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	DisplayedDrift01 = -1.f;
	PreviousDrift01 = -1.f;
	SecondsSinceDriftRise = TNumericLimits<float>::Max();
	DriftFlashClock = 0.f;
	ApplyTheme();
	ApplyDriftFill(0.f);
}

void USKKBSpeedMeterWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBSpeedMeterWidget::HandlePaletteChanged);
	}
}

void USKKBSpeedMeterWidget::NativeDestruct()
{
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.RemoveDynamic(this, &USKKBSpeedMeterWidget::HandlePaletteChanged);
	}
	Super::NativeDestruct();
}

void USKKBSpeedMeterWidget::HandlePaletteChanged()
{
	ApplyTheme();
}

TArray<FName> USKKBSpeedMeterWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

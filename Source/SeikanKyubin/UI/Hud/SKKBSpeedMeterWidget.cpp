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

float USKKBSpeedMeterWidget::GetDialSpeed01() const
{
	return DialMaxSpeedMs > 0.f ? FMath::Clamp(SpeedMs / DialMaxSpeedMs, 0.f, 1.f) : 0.f;
}

void USKKBSpeedMeterWidget::ApplyDialSpeed(float DeltaSeconds)
{
	UMaterialInstanceDynamic* Ring = Img_DialSpeed->GetDynamicMaterial();
	if (!Ring)
	{
		return;
	}
	const float OverSpeed01 = SKKBSpeedMeterMotion::OverSpeed01(SpeedMs, DialMaxSpeedMs, DialOverSpeedMs);
	const float ScrollSpeed = FMath::Lerp(Motion.DialImpulseScrollSpeed, Motion.DialImpulseScrollSpeedOver, OverSpeed01);
	DialImpulsePhase = FMath::Frac(DialImpulsePhase + ScrollSpeed * DeltaSeconds);

	const float OverSpeedColour01 = SKKBSpeedMeterMotion::Impulse01(SpeedMs, DialMaxSpeedMs + DialImpulseRampMs, DialImpulseRampMs);
	const FLinearColor FillColour = FMath::Lerp(GetBarLevelColour(0), GetBarLevelColour(BarLevelColours.Num() - 1), OverSpeedColour01);

	Ring->SetScalarParameterValue(TEXT("Speed01"), GetDialSpeed01());
	Ring->SetScalarParameterValue(TEXT("Impulse"), SKKBSpeedMeterMotion::Impulse01(SpeedMs, DialMaxSpeedMs, DialImpulseRampMs));
	Ring->SetVectorParameterValue(TEXT("FillColor"), FillColour);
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

float USKKBSpeedMeterWidget::GetBarFillImageWidth() const
{
	const UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Img_BarFill->Slot);
	return CanvasSlot ? CanvasSlot->GetSize().X : Img_BarFill->GetBrush().GetImageSize().X;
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

	const float ImageWidth = GetBarFillImageWidth();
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

void USKKBSpeedMeterWidget::ApplyDriftFill(float DeltaSeconds)
{
	DisplayedDrift01 = SKKBSpeedMeterMotion::Approach(DisplayedDrift01, Drift01, DeltaSeconds, Motion.FillInterpSpeed);
	Clip_DriftFill->SetWidthOverride(WidthAt(DisplayedDrift01));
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
	Tint(Img_DriftFill, DriftFillColourToken);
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

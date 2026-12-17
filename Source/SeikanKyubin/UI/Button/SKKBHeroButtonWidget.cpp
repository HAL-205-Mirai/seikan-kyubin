#include "UI/Button/SKKBHeroButtonWidget.h"

#include "Components/Image.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Plate/SKKBPlateStyle.h"
#include "UI/Style/SKKBText.h"

void USKKBHeroButtonWidget::SetFill(float Progress)
{
	if (UMaterialInstanceDynamic* Ring = Img_FillRing ? Img_FillRing->GetDynamicMaterial() : nullptr)
	{
		Ring->SetScalarParameterValue(TEXT("Progress"), Progress);
	}
}

void USKKBHeroButtonWidget::ApplyTheme()
{
	if (UMaterialInstanceDynamic* Ring = Img_FillRing ? Img_FillRing->GetDynamicMaterial() : nullptr)
	{
		Ring->SetVectorParameterValue(TEXT("TrackColor"), RingTrackColor);
		Ring->SetVectorParameterValue(TEXT("BarColor"), UThemePaletteLibrary::GetThemeColor(this, RingColorToken));
		Ring->SetScalarParameterValue(TEXT("Thickness"), RingThickness);
	}
	if (Img_Chevrons)
	{
		Img_Chevrons->SetColorAndOpacity(UThemePaletteLibrary::GetThemeColor(this, ChevronColorToken));
	}
}

void USKKBHeroButtonWidget::NativePreConstruct()
{
	if (USKKBText* LabelText = Cast<USKKBText>(Txt_Label))
	{
		LabelText->Role = LabelRole;
		LabelText->SynchronizeProperties();
	}
	if (!bShowAccents)
	{
		if (Img_Chevrons)
		{
			Img_Chevrons->SetVisibility(ESlateVisibility::Collapsed);
		}
		if (Box)
		{
			Box->Look.Underline.bEnabled = false;
			Box->SnapToState(Box->GetState());
		}
	}
	Super::NativePreConstruct();
	ApplyTheme();
}

TArray<FName> USKKBHeroButtonWidget::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBHeroButtonWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBHeroButtonWidget::HandlePaletteChanged);
	}
}

void USKKBHeroButtonWidget::NativeDestruct()
{
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.RemoveDynamic(this, &USKKBHeroButtonWidget::HandlePaletteChanged);
	}
	Super::NativeDestruct();
}

void USKKBHeroButtonWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ESKKBUIState State = GetUIState();
	const float Target = State == ESKKBUIState::Focus || State == ESKKBUIState::Active ? ChevronNudgeDistance : 0.f;
	ChevronOffset = FMath::FInterpTo(ChevronOffset, Target, InDeltaTime, ChevronNudgeSpeed);
	if (Img_Chevrons)
	{
		Img_Chevrons->SetRenderTranslation(FVector2D(ChevronOffset, 0.));
	}
}

void USKKBHeroButtonWidget::HandlePaletteChanged()
{
	ApplyTheme();
}

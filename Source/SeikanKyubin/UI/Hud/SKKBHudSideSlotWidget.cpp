#include "UI/Hud/SKKBHudSideSlotWidget.h"

#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"

void USKKBHudSideSlotWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	IconBox->SetWidthOverride(IconSize);
	IconBox->SetHeightOverride(IconSize);
}

void USKKBHudSideSlotWidget::Show(UTexture2D* Icon, TOptional<int32> Level, float DisabledShare)
{
	if (Img_Icon->GetBrush().GetResourceObject() != Icon)
	{
		Img_Icon->SetBrushResourceObject(Icon);
	}
	DisabledOverlay->SetRenderOpacity(DisabledAlpha * FMath::Clamp(DisabledShare, 0.f, 1.f));
	if (Txt_Level && Level != ShownLevel)
	{
		ShownLevel = Level;
		Txt_Level->SetVisibility(Level ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (Level)
		{
			Txt_Level->SetText(FText::AsNumber(*Level));
			PlaceLevel();
		}
	}
}

void USKKBHudSideSlotWidget::PlaceLevel()
{
	UOverlaySlot* LevelSlot = Cast<UOverlaySlot>(Txt_Level->Slot);
	if (!LevelSlot || !FSlateApplication::IsInitialized())
	{
		return;
	}
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateFontInfo& Font = Txt_Level->GetFont();
	const double Width = Measure->Measure(Txt_Level->GetText().ToString(), Font).X;
	// GetBaseline is the descent below the baseline, as a negative offset from the line's bottom.
	const double Ascent = Measure->GetMaxCharacterHeight(Font) + Measure->GetBaseline(Font);
	const FVector2D Anchor = LevelPosition * IconSize;
	LevelSlot->SetPadding(FMargin(FMath::RoundToDouble(Anchor.X - Width * 0.5), FMath::RoundToDouble(Anchor.Y - Ascent), 0.0, 0.0));
}

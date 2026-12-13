#include "UI/Hud/SKKBHudPlanetTagCardWidget.h"

#include "Cargo/CargoReceiverComponent.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Materials/MaterialInterface.h"
#include "Progression/SKKBProgressionComponent.h"
#include "Rendering/DrawElements.h"
#include "Stellar/Planet.h"
#include "Styling/CoreStyle.h"

void USKKBHudPlanetTagCardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BoxBrush = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
	RainbowBrush = BoxBrush;
	RainbowBrush.SetResourceObject(RainbowMaterial);
}

void USKKBHudPlanetTagCardWidget::Show(const APlanet& Planet, const FText& Name)
{
	const UCargoReceiverComponent* Receiver = Planet.GetCargoReceiver();
	PaintedColour = Receiver->Colour;
	PaintedSatisfaction = Receiver->Satisfaction;
	PaintedTarget = Receiver->SatisfactionTarget;
	const bool bSatisfied = PaintedTarget > 0 && PaintedSatisfaction >= PaintedTarget;

	Img_Cube->SetBrushFromTexture(CubeIcons.FindRef(PaintedColour));
	Txt_Name->SetText(Name);
	Txt_Satisfaction->SetText(FText::Format(INVTEXT("{0}/{1}"), FText::AsNumber(PaintedSatisfaction), FText::AsNumber(PaintedTarget)));
	Txt_Satisfaction->SetVisibility(bSatisfied ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SatisfiedPill->SetVisibility(bSatisfied ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(this);
	const FPlanetReward Reward = Progression ? Progression->GetPlanetReward(&Planet) : FPlanetReward();
	const UShipUpgradeDefinition* Upgrades = Progression ? Progression->GetUpgrades() : nullptr;
	switch (Reward.Content)
	{
	case EPlanetRewardContent::Upgrade:
		Img_RewardIcon->SetBrushFromTexture(Upgrades ? Upgrades->GetHudLook(Reward.Upgrade).Icon.Get() : nullptr);
		Txt_RewardName->SetText(Upgrades ? Upgrades->GetHudLook(Reward.Upgrade).DisplayName : FText::GetEmpty());
		Txt_RewardType->SetText(bSatisfied ? UpgradeDoneLabel : UpgradeLabel);
		break;
	case EPlanetRewardContent::Unlock:
		Img_RewardIcon->SetBrushFromTexture(Reward.Cargo->HudIcon);
		Txt_RewardName->SetText(Reward.Cargo->DisplayName);
		Txt_RewardType->SetText(bSatisfied ? UnlockDoneLabel : UnlockLabel);
		break;
	default:
		break;
	}
	Txt_RewardType->SetColorAndOpacity(FSlateColor(bSatisfied ? DoneColour : LabelColour));
	RewardRow->SetVisibility(Reward.Content == EPlanetRewardContent::None ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

int32 USKKBHudPlanetTagCardWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const float PaintOpacity = InWidgetStyle.GetColorAndOpacityTint().A;
	const auto Faded = [PaintOpacity](FLinearColor Colour)
	{
		Colour.A *= PaintOpacity;
		return Colour;
	};

	const FGeometry CellsGeometry = Cells->GetPaintSpaceGeometry();
	const FVector2D BarSize = CellsGeometry.GetLocalSize();
	if (PaintedTarget <= 0 || BarSize.X <= 0.0)
	{
		return LayerId;
	}
	const bool bSatisfied = PaintedSatisfaction >= PaintedTarget;
	const FLinearColor FillColour = CellColours.FindRef(PaintedColour);
	const double Line = CellLineThickness;
	const auto DrawBox = [&](double X, double Width, const FSlateBrush& Brush, const FLinearColor& Colour, double Inset)
	{
		const FVector2D Size(Width - Inset * 2.0, BarSize.Y - Inset * 2.0);
		if (Size.X > 0.0 && Size.Y > 0.0)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, CellsGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2D(X + Inset, Inset))),
				&Brush, ESlateDrawEffect::None, Faded(Colour));
		}
	};
	const auto DrawFill = [&](double X, double Width)
	{
		if (!bSatisfied || !RainbowMaterial)
		{
			DrawBox(X, Width, BoxBrush, FillColour, Line);
			return;
		}
		FSlateBrush Rainbow = RainbowBrush;
		Rainbow.SetUVRegion(FBox2f(FVector2f((X + Line) / BarSize.X, 0.f), FVector2f((X + Width - Line) / BarSize.X, 1.f)));
		DrawBox(X, Width, Rainbow, FLinearColor::White, Line);
	};

	if (PaintedTarget > MaxCells)
	{
		DrawBox(0.0, BarSize.X, BoxBrush, CellLineColour, 0.0);
		DrawBox(0.0, BarSize.X, BoxBrush, CellTrackColour, Line);
		const double Filled = FMath::Min(1.0, double(PaintedSatisfaction) / PaintedTarget) * BarSize.X;
		DrawFill(0.0, Filled);
		return LayerId;
	}
	const double Step = (BarSize.X + CellGap) / PaintedTarget;
	for (int32 Index = 0; Index < PaintedTarget; ++Index)
	{
		const double X0 = FMath::RoundToDouble(Index * Step);
		const double X1 = FMath::RoundToDouble(Index * Step + Step - CellGap);
		DrawBox(X0, X1 - X0, BoxBrush, CellLineColour, 0.0);
		if (Index < PaintedSatisfaction)
		{
			DrawFill(X0, X1 - X0);
		}
		else
		{
			DrawBox(X0, X1 - X0, BoxBrush, CellTrackColour, Line);
		}
	}
	return LayerId;
}


#include "UI/HudComboWidget.h"

#include "UI/FlightHUDWidget.h"
#include "UI/HudColors.h"
#include "UI/HudPainter.h"
#include "UI/HudScoreWidget.h"
#include "UI/HudState.h"

namespace
{
	constexpr float TimerLeft = 428.75f;
	constexpr float TimerWidth = 92.f;
	constexpr float TimerTop = 436.f;
	constexpr float TimerBottom = 438.f;
}

UHudComboWidget::UHudComboWidget()
{
	DesignOrigin = FVector2f(375.f, 410.f);
	NaturalSize = FVector2f(200.f, 90.f);
	ComboFont = MakeHudFont(10.5f, 20, true);
	EventFont = MakeHudFont(6.f, 50, true);
	SettleFont = MakeHudFont(10.5f, 20, true);

	const FHudColors Palette;
	ComboColor = Palette.Ink;
	MultAtCapColor = Palette.Hot;
	TimerTrackColor = Palette.BarDesired;
	TimerFillColor = Palette.Ink;
	EventColor = Palette.Ink;
	GhostColor = Palette.Ink;
	GhostInterruptColor = Palette.Interrupt;
}

void UHudComboWidget::PaintElement(const UFlightHUDWidget& Hud, FHudPainter& Painter, uint32 Layer, const FGeometry& Geometry, const FPlacement& Place) const
{
	const FHudFrameInput& Frame = Hud.GetFrame();
	const FHudComboState& Combo = Hud.GetCombo();

	// The rows outlive the combo row, so only a frame with nothing at all to draw returns here.
	const bool bDrawRow = Frame.bComboActive && !Combo.bGhost;
	if (!bDrawRow && !Combo.IsGhostShown() && Combo.Events.IsEmpty() && Combo.PendingEvents.IsEmpty())
	{
		return;
	}
	if (bDrawRow)
	{
		// One centred run of pool, separator and mult; the mult grows from its own centre.
		const FSlateFontInfo Font = ResolveFont(Hud, ComboFont, ComboFontRole);
		const FString PoolText = FHudFormat::Score(Combo.DisplayPool());
		const FString SeparatorText = TEXT(" × ");
		const FString MultText = FHudFormat::Mult(Frame.Mult);

		const float PoolWidth = Painter.Measure(PoolText, Font).X;
		const float SeparatorWidth = Painter.Measure(SeparatorText, Font).X;
		const FVector2f MultSize = Painter.Measure(MultText, Font);
		const FVector2f Row = Place(FHudComboState::RowX, FHudComboState::RowY);
		const float Left = Row.X - (PoolWidth + SeparatorWidth + MultSize.X) * 0.5f;
		const float Top = Row.Y - MultSize.Y * 0.5f;

		Painter.Text(Layer, PoolText, Font, FVector2f(Left, Top), ComboColor);
		Painter.Text(Layer, SeparatorText, Font, FVector2f(Left + PoolWidth, Top), ComboColor);

		const bool bAtCap = Frame.Mult >= Frame.MultMax - KINDA_SMALL_NUMBER;
		const float MultScale = Combo.PunchScale();
		const FVector2f MultCenter(Left + PoolWidth + SeparatorWidth + MultSize.X * 0.5f, Row.Y);
		Painter.Text(Layer, MultText, Font, MultCenter - MultSize * MultScale * 0.5f, bAtCap ? MultAtCapColor : ComboColor, MultScale);

		Painter.Rect(Layer, Place(TimerLeft, TimerTop), Place(TimerLeft + TimerWidth, TimerBottom), TimerTrackColor);
		const float Filled = Frame.ComboWindowSeconds > 0.f
			? FMath::Clamp(Frame.ComboTimeLeft / Frame.ComboWindowSeconds, 0.f, 1.f)
			: 0.f;
		if (Filled > 0.f)
		{
			const float Alpha = Combo.TimerAlpha(Frame.ComboTimeLeft);
			Painter.Rect(Layer, Place(TimerLeft, TimerTop), Place(TimerLeft + TimerWidth * Filled, TimerBottom), TimerFillColor.CopyWithNewOpacity(TimerFillColor.A * Alpha));
		}
	}

	const FSlateFontInfo Event = ResolveFont(Hud, EventFont, EventFontRole);
	for (const FHudComboEvent& Line : Combo.Events)
	{
		// Y follows the slot; the entry offset rides on top of it, so a new row slides in over the chase.
		const float LineY = Line.Y + Combo.EventOffset(Line);
		const FLinearColor Color = EventColor.CopyWithNewOpacity(EventColor.A * Combo.EventOpacity(Line));
		Painter.TextCenter(Layer, Line.Text, Event, Place(FHudComboState::RowX, LineY), Color, Combo.EventScale(Line));
	}

	if (Combo.IsGhostShown())
	{
		const FSlateFontInfo Font = ResolveFont(Hud, SettleFont, SettleFontRole);
		const FString GhostText = FHudFormat::Ghost(Combo.GhostValue());
		const FVector2f Start = Place(FHudComboState::RowX, FHudComboState::RowY);

		// The ghost lands with its right edge on the score's, wherever the score widget has been placed.
		FVector2f Landing = Start;
		if (const UHudScoreWidget* const Score = Hud.GetScoreWidget(); Score && Score->HasGhostLanding())
		{
			Landing = FVector2f(Geometry.AbsoluteToLocal(FVector2D(*Score->GetGhostLandingAbsolute())));
			Landing.X -= Painter.Measure(GhostText, Font).X * 0.5f;
		}

		const FVector2f Center = FMath::Lerp(Start, Landing, Combo.GhostFly()) + FVector2f(Combo.GhostShake(), 0.f);
		const FLinearColor& Base = Combo.bGhostInterrupt ? GhostInterruptColor : GhostColor;
		const FLinearColor Color = Base.CopyWithNewOpacity(Base.A * Combo.GhostOpacity());
		Painter.TextCenter(Layer, GhostText, Font, Center, Color);
	}
}

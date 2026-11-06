// TODO(remove): PIE visual mock until the game data source exists.
#include "UI/HudMockDataSource.h"

#include "Blueprint/UserWidget.h"

namespace
{
	constexpr float ComboCycle = 8.f;
	constexpr float SettleAt = 5.f;
	constexpr float ComboWindow = 3.f;
	constexpr float AimFrom = 5.5f;

	/** Ring positions are viewport pixels, the space ProjectWorldToScreen returns; the HUD root must fill the viewport. */
	void AddMockRings(FHudFrameInput& Out, const UUserWidget* Hud, float AcquiringAge)
	{
		// The HUD widget the source lives inside: its size is the owning player's viewport, not the whole window.
		const FVector2f Size = Hud ? FVector2f(Hud->GetCachedGeometry().GetAbsoluteSize()) : FVector2f::ZeroVector;
		const float S = FMath::Min(Size.X / FHudMetrics::DesignW, Size.Y / FHudMetrics::DesignH);
		if (S <= 0.f)
		{
			return;
		}
		const FVector2f Center = Size * 0.5f;
		Out.Rings.Add(FHudAimRing{ Center + FVector2f(-150.f, -40.f) * S, 46.f * S, 1.2f });
		Out.Rings.Add(FHudAimRing{ Center + FVector2f(170.f, 50.f) * S, 28.f * S, AcquiringAge });
	}

	struct FMockEvent
	{
		float Time = 0.f;
		FHudEventLine Line;
	};

	const FMockEvent MockEvents[] =
	{
		{ 0.5f, { TEXT("SHARP TURN"), 100.f, EHudEventKind::NearMiss, 1 } },
		// A burst in one frame: the HUD shows it one row at a time.
		{ 1.5f, { TEXT("DELIVERY"), 400.f, EHudEventKind::Delivery, 1 } },
		{ 1.5f, { TEXT("NEAR MISS"), 150.f, EHudEventKind::NearMiss, 1 } },
		{ 1.5f, { TEXT("DELIVERY"), 400.f, EHudEventKind::Delivery, 2 } },
		{ 1.5f, { TEXT("SHARP TURN"), 100.f, EHudEventKind::NearMiss, 1 } },
		{ 1.5f, { TEXT("DELIVERY"), 400.f, EHudEventKind::Delivery, 3 } },
		{ 3.0f, { TEXT("BOOST NEAR MISS"), 300.f, EHudEventKind::NearMiss, 1 } },
	};
}

void UHudMockDataSource::Gather(FHudFrameInput& Out, float DeltaTime)
{
	Time += DeltaTime;
	const float CycleTime = FMath::Fmod(Time, ComboCycle);
	const bool bNewCycle = CycleTime < LastCycleTime;

	Out.HeadingDeg = FMath::Fmod(26.f + 15.f * FMath::Sin(Time * 0.2f) + 360.f, 360.f);
	Out.Speed = 50.f + 30.f * FMath::Sin(Time * 0.5f);
	Out.ShipWorldZM = 40.f * FMath::Sin(Time * 0.3f);
	Out.DistanceToSystemCentreM = 180.f + Out.ShipWorldZM;
	Out.Energy01 = 0.55f + 0.4f * FMath::Sin(Time * 0.25f);
	Out.CargoCount = 3;
	Out.CargoMax = 5;
	Out.Status = TEXT("MOCK TELEMETRY / PIE 目視確認用");

	if (bNewCycle)
	{
		Pool = 0;
	}
	for (const FMockEvent& Event : MockEvents)
	{
		if ((LastCycleTime < Event.Time || bNewCycle) && CycleTime >= Event.Time)
		{
			Out.NewEvents.Add(Event.Line);
			Pool += int32(Event.Line.Base);
			LastEventTime = Event.Time;
		}
	}

	const float Mult = 1.f + 1.3f * FMath::Clamp(CycleTime / SettleAt, 0.f, 1.f);
	if (CycleTime < SettleAt && Pool > 0)
	{
		Out.bComboActive = true;
		Out.Pool = Pool;
		Out.Mult = Mult;
		Out.ComboTimeLeft = FMath::Max(0.f, ComboWindow - (CycleTime - LastEventTime));
	}
	if (LastCycleTime < SettleAt && CycleTime >= SettleAt && Pool > 0)
	{
		const float Settled = FMath::FloorToFloat(Pool * Mult);
		Score += Settled;
		Pool = 0;
		Out.bSettle = true;
		Out.Settle = { Settled, false };
	}
	Out.Score = Score;

	if (CycleTime >= AimFrom)
	{
		Out.Mode = EHudMode::Aiming;
		AddMockRings(Out, Cast<UUserWidget>(GetOuter()), CycleTime - AimFrom);
	}

	LastCycleTime = CycleTime;
}

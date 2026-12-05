#include "UI/Hud/SKKBHudWidget.h"

#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "Score/SKKBScoreComponent.h"
#include "UI/FlightHUDWidget.h"
#include "UI/PlayerUISubsystem.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Hud/SKKBSpeedMeterViewModel.h"
#include "UI/Hud/SKKBSpeedMeterWidget.h"

void USKKBHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SpeedMeterViewModel = NewObject<USKKBSpeedMeterViewModel>(this);
	if (UMVVMView* View = SpeedMeter ? UMVVMSubsystem::GetViewFromUserWidget(SpeedMeter) : nullptr)
	{
		View->SetViewModel(TEXT("SpeedMeter"), SpeedMeterViewModel);
	}
}

void USKKBHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// Temporary link: the round intro and round end still live in the old HUD.
	if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
	{
		if (const UPlayerUISubsystem* UISubsystem = LocalPlayer->GetSubsystem<UPlayerUISubsystem>())
		{
			if (const UFlightHUDWidget* FlightHud = UISubsystem->GetFlightHud())
			{
				SetRenderOpacity(FlightHud->GetHudReveal());
			}
		}
	}
	const ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwningPlayerPawn());
	if (!Ship || !SpeedMeterViewModel)
	{
		return;
	}
	SpeedMeterViewModel->SetSpeedMs(Ship->GetTelemetry().SpeedMs);
	SpeedMeterViewModel->SetBurning(Ship->GetTelemetry().bAfterburner);
	if (const USKKBScoreComponent* Score = Ship->GetScoreComponent())
	{
		SpeedMeterViewModel->SetBoostEnergy01(Score->GetSnapshot().Energy01);
	}
}

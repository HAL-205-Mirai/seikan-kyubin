#include "UI/Hud/SKKBHudWidget.h"

#include "Audio/SKKBHudSfx.h"
#include "Engine/Texture2D.h"
#include "Flight/Game/SKKBGameState.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"
#include "GameRound/GameRoundClockComponent.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "Score/SKKBScoreComponent.h"
#include "UI/FlightHUDWidget.h"
#include "UI/PlayerUISubsystem.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Hud/SKKBHudComboFrame.h"
#include "UI/Hud/SKKBHudComboWidget.h"
#include "UI/Hud/SKKBHudDestinationArrowWidget.h"
#include "UI/Hud/SKKBHudMissionBarWidget.h"
#include "UI/Hud/SKKBHudOrderTicketWidget.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/SeedRule.h"
#include "Delivery/Round/OrderBoardComponent.h"
#include "Delivery/Round/OrderRuleComponent.h"
#include "UI/Hud/SKKBHudScoreViewModel.h"
#include "UI/Hud/SKKBHudScoreWidget.h"
#include "UI/Hud/SKKBHudShiftCardWidget.h"
#include "UI/Hud/SKKBHudTimeViewModel.h"
#include "UI/Hud/SKKBHudToastWidget.h"
#include "UI/Hud/SKKBHudWaypointLayerWidget.h"
#include "UI/Hud/SKKBSpeedMeterViewModel.h"
#include "UI/Hud/SKKBSpeedMeterWidget.h"
#include "ViewFlowTiltBox.h"

float SKKBHudTilt::PerspectiveForFov(float FovDegrees)
{
	constexpr float ReferenceBoxHalfWidth = 280.f;
	constexpr float MinFovDegrees = 10.f;
	constexpr float MaxFovDegrees = 170.f;
	const float ClampedFovDegrees = FMath::Clamp(FovDegrees, MinFovDegrees, MaxFovDegrees);
	return ReferenceBoxHalfWidth / FMath::Tan(FMath::DegreesToRadians(ClampedFovDegrees * 0.5f));
}

USKKBHudWidget::USKKBHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FRichCurve* FovBySpeed = MeterTiltFovBySpeed.GetRichCurve();
	FovBySpeed->AddKey(0.f, 100.f);
	FovBySpeed->AddKey(60.f, 100.f);
	FovBySpeed->AddKey(100.f, 110.f);
	FovBySpeed->AddKey(120.f, 115.f);
	SpecialOrderStartToast.bIconOwnColours = true;
	SpecialOrderStartToast.Message = FText::FromString(TEXT("指定された惑星へ向かい、特殊な貨物を届けよう！"));
}

float USKKBHudWidget::GetMeterTiltFovAtSpeed(float SpeedMs) const
{
	return MeterTiltFovBySpeed.GetRichCurveConst()->Eval(SpeedMs);
}

void USKKBHudWidget::RefreshMeterTilt(float SpeedMs) const
{
	if (MeterTilt)
	{
		MeterTilt->Perspective = SKKBHudTilt::PerspectiveForFov(GetMeterTiltFovAtSpeed(SpeedMs));
		MeterTilt->RefreshTilt();
	}
}

int32 USKKBHudWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// The designer does not tick a user widget; without this the tilt preview shows the material's default parameters.
	if (IsDesignTime() && SpeedMeter)
	{
		RefreshMeterTilt(SpeedMeter->SpeedMs);
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

void USKKBHudWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SpeedMeterViewModel = NewObject<USKKBSpeedMeterViewModel>(this);
	if (UMVVMView* View = SpeedMeter ? UMVVMSubsystem::GetViewFromUserWidget(SpeedMeter) : nullptr)
	{
		View->SetViewModel(TEXT("SpeedMeter"), SpeedMeterViewModel);
	}
	ScoreViewModel = NewObject<USKKBHudScoreViewModel>(this);
	if (UMVVMView* View = Score ? UMVVMSubsystem::GetViewFromUserWidget(Score) : nullptr)
	{
		View->SetViewModel(TEXT("Score"), ScoreViewModel);
	}
	TimeViewModel = NewObject<USKKBHudTimeViewModel>(this);
	if (UMVVMView* View = Time ? UMVVMSubsystem::GetViewFromUserWidget(Time) : nullptr)
	{
		View->SetViewModel(TEXT("Time"), TimeViewModel);
	}
	if (WaypointLayer)
	{
		TArray<UWidget*> Avoided;
		for (UWidget* Panel : { static_cast<UWidget*>(Score), static_cast<UWidget*>(Time), static_cast<UWidget*>(Combo),
			static_cast<UWidget*>(OrderTicket), static_cast<UWidget*>(MissionBar), static_cast<UWidget*>(SpeedMeter), static_cast<UWidget*>(DestinationArrow) })
		{
			if (Panel)
			{
				Avoided.Add(Panel);
			}
		}
		WaypointLayer->SetAvoidedWidgets(Avoided);
	}
	if (Toast)
	{
		Toast->OnDismiss.AddUniqueDynamic(this, &USKKBHudWidget::HandleToastDismissed);
	}
}

void USKKBHudWidget::HandleToastDismissed(const FSKKBHudToastMessage& Message)
{
	const bool bRuleStartToast = !RuleStartToastText.IsEmpty() && Message.Message.EqualTo(RuleStartToastText);
	if (bRuleStartToast || Message.Message.EqualTo(SpecialOrderStartToast.Message))
	{
		bRuleHintArmed = true;
		if (MissionBar)
		{
			MissionBar->FlashHints();
		}
	}
}

void USKKBHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// UMG ticks widgets while the game is paused; the HUD's clock must not.
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}
	// Temporary link: the round intro and round end still live in the old HUD.
	if (const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer())
	{
		if (const UPlayerUISubsystem* UISubsystem = LocalPlayer->GetSubsystem<UPlayerUISubsystem>())
		{
			if (const UFlightHUDWidget* FlightHud = UISubsystem->GetFlightHud())
			{
				ApplyReveal(FlightHud->GetHudReveal());
			}
		}
	}
	FeedShiftCards();
	if (DestinationArrow)
	{
		DestinationArrow->Refresh(InDeltaTime);
	}
	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwningPlayerPawn());
	RefreshMeterTilt(Ship ? Ship->GetTelemetry().SpeedMs : 0.f);
	if (const ASKKBGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ASKKBGameState>() : nullptr)
	{
		if (const UGameRoundClockComponent* Clock = GameState->GetGameRoundClock(); Clock && TimeViewModel)
		{
			TimeViewModel->SetTimeLeftS(Clock->GetTimeLeftS());
		}
	}
	if (!Ship || !SpeedMeterViewModel)
	{
		return;
	}
	SpeedMeterViewModel->SetSpeedMs(Ship->GetTelemetry().SpeedMs);
	SpeedMeterViewModel->SetBurning(Ship->GetTelemetry().bAfterburner);
	SpeedMeterViewModel->SetDrift01(Ship->GetTelemetry().DriftCharge);
	if (USKKBScoreComponent* ScoreComponent = Ship->GetScoreComponent())
	{
		LastScoreDrain = ScoreComponent->TakeNotices();
		SpeedMeterViewModel->SetBoostEnergy01(LastScoreDrain.Snapshot.Energy01);
		if (Combo)
		{
			if (Score)
			{
				Combo->SetGhostTarget(Score->GetValueRightAnchorAbsolute());
			}
			Combo->ApplyFrame(FSKKBHudComboFrame::FromDrain(LastScoreDrain), InDeltaTime);
			if (Combo->HasSettleGhostJustLanded())
			{
				SKKBHudSfx::Play(this, EHudSound::SettleGhostLand);
			}
		}
		const bool bGhostFlying = Combo && Combo->IsGhostFlying();
		ScoreViewModel->SetScore(SKKBHudScore::ShownTarget(LastScoreDrain.Snapshot.TotalScore, ScoreViewModel->GetScore(), bGhostFlying));
		FeedCarriedOrder(*Ship, InDeltaTime);
	}
}

bool USKKBHudWidget::PushToast(const FSKKBHudToastMessage& Message)
{
	return Toast && Toast->Push(Message);
}

void USKKBHudWidget::ApplyReveal(float Reveal)
{
	// The speed meter is the tilt box's content: a retainer applies an inherited opacity twice (SRetainerWidget), so the fade goes on the content.
	if (MissionBar)
	{
		MissionBar->HudReveal = Reveal;
	}
	for (UWidget* Panel : { static_cast<UWidget*>(Score), static_cast<UWidget*>(Time), static_cast<UWidget*>(Combo),
		static_cast<UWidget*>(OrderTicket), static_cast<UWidget*>(WaypointLayer), static_cast<UWidget*>(DestinationArrow), static_cast<UWidget*>(SpeedMeter),
		static_cast<UWidget*>(Toast) })
	{
		if (Panel)
		{
			Panel->SetRenderOpacity(Reveal);
		}
	}
}

void USKKBHudWidget::FeedShiftCards()
{
	const ASKKBGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ASKKBGameState>() : nullptr;
	const UGameRoundClockComponent* Clock = GameState ? GameState->GetGameRoundClock() : nullptr;
	if (ShiftStart)
	{
		ShiftStart->Apply(Clock ? Clock->GetIntroAgeS() : TOptional<float>(), Clock ? Clock->GetRoundDurationS() : 0.f);
		RequestTitleSounds(*ShiftStart, EHudSound::RoundIntroTitleSlamStart, EHudSound::RoundIntroTitleSlamLand);
	}
	if (ShiftEnd)
	{
		TOptional<float> EndAgeS;
		if (Clock && Clock->GetEndAgeS().IsSet())
		{
			EndAgeS = Clock->GetEndAgeS().GetValue() - ShiftEndDelayS;
		}
		ShiftEnd->Apply(EndAgeS, Clock ? Clock->GetRoundDurationS() : 0.f);
		RequestTitleSounds(*ShiftEnd, EHudSound::RoundEndTitleSlamStart, EHudSound::RoundEndTitleSlamLand);
	}
}

void USKKBHudWidget::RequestTitleSounds(const USKKBHudShiftCardWidget& Card, EHudSound StartSound, EHudSound LandSound) const
{
	if (Card.HasTitleJustStarted())
	{
		SKKBHudSfx::Play(this, StartSound);
	}
	if (Card.HasTitleJustLanded())
	{
		SKKBHudSfx::Play(this, LandSound);
	}
}

void USKKBHudWidget::FeedCarriedOrder(const ASKKBShipPawn& Ship, float DeltaSeconds)
{
	if (!OrderTicket && !MissionBar)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const ASKKBGameState* GameState = World ? World->GetGameState<ASKKBGameState>() : nullptr;
	const UOrderRuleComponent* OrderRules = GameState ? GameState->GetOrderRules() : nullptr;
	const UDeliveryOrder* Carried = OrderRules ? OrderRules->FindCarriedOrder(Ship) : nullptr;
	if (Carried)
	{
		const bool bSpecial = Carried->GetRule() || Carried->GetObjective() != EOrderObjective::None;
		if (bSpecial && Carried != LastCarriedOrder)
		{
			ResetRuleToastState();
			FText StartText = SpecialOrderStartToast.Message;
			if (const UCargoRule* Rule = Carried->GetRule())
			{
				bRuleCouldDeliver = Rule->CanDeliver();
				if (!Rule->Hud.StartToastText.IsEmpty())
				{
					FFormatOrderedArguments Arguments;
					if (const USeedRule* Seed = Cast<USeedRule>(Rule))
					{
						Arguments.Add(FText::AsNumber(Seed->RequiredCargoCount));
					}
					RuleStartToastText = FText::Format(Rule->Hud.StartToastText, Arguments);
					StartText = RuleStartToastText;
				}
			}
			PushToast(MakeSpecialOrderToast(*Carried, StartText));
		}
		LastCarriedOrder = Carried;
		FeedRuleToasts(*Carried, DeltaSeconds);
	}
	else
	{
		ResetRuleToastState();
	}
	if (OrderTicket)
	{
		const UOrderBoardComponent* OrderBoard = GameState ? GameState->GetOrderBoard() : nullptr;
		OrderTicket->ApplyFrame(OrderTracker.Update(World, Carried, OrderBoard ? TConstArrayView<TObjectPtr<UDeliveryOrder>>(OrderBoard->GetOrders()) : TConstArrayView<TObjectPtr<UDeliveryOrder>>(), LastScoreDrain), DeltaSeconds);
		if (!OrderTracker.IsTracking())
		{
			LastCarriedOrder = nullptr;
		}
	}
	if (MissionBar)
	{
		const float MeterMaxSpeedMs = SpeedMeter ? SpeedMeter->GetDialMaxSpeedMs() : 0.f;
		MissionBar->ApplyFrame(SKKBHudMission::Build(Carried, MissionBar->TimeLimitWarningFraction, MeterMaxSpeedMs), DeltaSeconds);
	}
}

FSKKBHudToastMessage USKKBHudWidget::MakeSpecialOrderToast(const UDeliveryOrder& Order, const FText& Text) const
{
	FSKKBHudToastMessage Message = SpecialOrderStartToast;
	Message.Message = Text;
	if (const UCargoTypeDefinition* Cargo = Order.GetCargoType())
	{
		Message.Icon = Cargo->HudIcon;
	}
	return Message;
}

void USKKBHudWidget::ResetRuleToastState()
{
	RuleHintTimer.Reset();
	RuleStartToastText = FText::GetEmpty();
	bRuleHintArmed = false;
	bRuleCouldDeliver = true;
}

void USKKBHudWidget::FeedRuleToasts(const UDeliveryOrder& Carried, float DeltaSeconds)
{
	const UCargoRule* Rule = Carried.GetRule();
	if (!Rule)
	{
		return;
	}
	const bool bCanDeliver = Rule->CanDeliver();
	if (bCanDeliver && !bRuleCouldDeliver && !Rule->Hud.ReadyToastText.IsEmpty())
	{
		FSKKBHudToastMessage Ready = MakeSpecialOrderToast(Carried, Rule->Hud.ReadyToastText);
		Ready.bShowNow = true;
		PushToast(Ready);
	}
	bRuleCouldDeliver = bCanDeliver;

	const USeedRule* Seed = Cast<USeedRule>(Rule);
	const ESKKBHudRuleHintAction Action = RuleHintTimer.Advance(DeltaSeconds, bRuleHintArmed, Rule->Hud.HintRepeatSeconds, bCanDeliver, Seed ? Seed->GetDeliveredCount() : 0);
	if (Action == ESKKBHudRuleHintAction::FlashAndToast && !Rule->Hud.HintToastText.IsEmpty())
	{
		PushToast(MakeSpecialOrderToast(Carried, Rule->Hud.HintToastText));
	}
	if (Action != ESKKBHudRuleHintAction::None && MissionBar)
	{
		MissionBar->FlashHints(2);
	}
}

#if !UE_BUILD_SHIPPING
namespace
{
	void PushToastCommand(const TArray<FString>& Args, UWorld* World, FOutputDevice& Out)
	{
		FSKKBHudToastMessage Message;
		TArray<FString> Words = Args;
		while (!Words.IsEmpty() && (Words[0] == TEXT("-icon") || Words[0] == TEXT("-nochevrons")))
		{
			if (Words[0] == TEXT("-icon"))
			{
				Message.Icon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Hud/T_Hud_Rule_TimeLimit.T_Hud_Rule_TimeLimit"));
			}
			else
			{
				Message.bShowChevrons = false;
			}
			Words.RemoveAt(0);
		}
		Message.Message = FText::FromString(FString::Join(Words, TEXT(" ")));
		for (TObjectIterator<USKKBHudWidget> It; It; ++It)
		{
			if (It->GetWorld() == World)
			{
				Out.Logf(TEXT("skkb.Toast: %s"), It->PushToast(Message) ? TEXT("queued") : TEXT("ignored"));
				return;
			}
		}
		Out.Logf(TEXT("skkb.Toast: no HUD in this world"));
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice ToastConsoleCommand(
		TEXT("skkb.Toast"),
		TEXT("skkb.Toast [-icon] [-nochevrons] <text>: pushes one toast with the default show time to the HUD."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&PushToastCommand));
}
#endif

#include "UI/Hud/SKKBHudWidget.h"
#include "Audio/SKKBSfx.h"

#include "Audio/SKKBHudSfx.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/RetainerBox.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Hud/SKKBHudSideSlotWidget.h"
#include "Engine/Texture2D.h"
#include "Flight/Game/SKKBGameState.h"
#include "FlightControlMath.h"
#include "HAL/IConsoleManager.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/UObjectIterator.h"
#include "GameRound/GameRoundClockComponent.h"
#include "GameRound/SKKBGameRoundSettings.h"
#include "MVVMSubsystem.h"
#include "View/MVVMView.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Hud/SKKBHudComboFrame.h"
#include "UI/Hud/SKKBHudComboWidget.h"
#include "UI/Hud/SKKBHudControlHintsWidget.h"
#include "UI/Hud/SKKBHudDestinationArrowWidget.h"
#include "UI/Hud/SKKBHudMissionBarWidget.h"
#include "UI/Hud/SKKBHudOrderTicketWidget.h"
#include "UI/Hud/SKKBHudPlanetTagWidget.h"
#include "UI/Hud/SKKBHudCargoRowWidget.h"
#include "UI/Hud/SKKBHudUpgradeRowWidget.h"
#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Progression/SKKBProgressionComponent.h"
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
#include "UI/Style/SKKBRichText.h"
#include "ViewFlowTiltBox.h"

float SKKBHudTilt::PerspectiveForFov(float FovDegrees)
{
	constexpr float ReferenceBoxHalfWidth = 280.f;
	constexpr float MinFovDegrees = 10.f;
	constexpr float MaxFovDegrees = 170.f;
	const float ClampedFovDegrees = FMath::Clamp(FovDegrees, MinFovDegrees, MaxFovDegrees);
	return ReferenceBoxHalfWidth / FMath::Tan(FMath::DegreesToRadians(ClampedFovDegrees * 0.5f));
}

FSKKBHudToastMessage SKKBHudRewardToast::ForUpgrade(const FText& Format, const FText& Name, const FLinearColor& NameColour, UTexture2D* Icon, int32 NewLevel)
{
	FSKKBHudToastMessage Message;
	Message.Message = FText::FormatNamed(Format, TEXT("Name"), SKKBRichText::Coloured(Name, NameColour), TEXT("Level"), FText::AsNumber(NewLevel));
	Message.Icon = Icon;
	Message.bIconOwnColours = true;
	Message.bShowChevrons = false;
	return Message;
}

FSKKBHudToastMessage SKKBHudRewardToast::ForUnlock(const FText& Format, const FText& Name, const FLinearColor& NameColour, UTexture2D* Icon)
{
	FSKKBHudToastMessage Message;
	Message.Message = FText::FormatNamed(Format, TEXT("Name"), SKKBRichText::Coloured(Name, NameColour));
	Message.Icon = Icon;
	Message.bIconOwnColours = true;
	Message.bShowChevrons = false;
	return Message;
}

USKKBHudWidget::USKKBHudWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FRichCurve* FovBySpeed = MeterTiltFovBySpeed.GetRichCurve();
	FovBySpeed->AddKey(0.f, 100.f);
	FovBySpeed->AddKey(60.f, 100.f);
	FovBySpeed->AddKey(100.f, 110.f);
	FovBySpeed->AddKey(120.f, 115.f);
	BoundaryWarningText = NSLOCTEXT("SKKBHud", "BoundaryWarning", "星系から外れています。");
	static ConstructorHelpers::FObjectFinder<UTexture2D> WarningIcon(TEXT("/Game/UI/Hud/T_Hud_Mission_WarnSign.T_Hud_Mission_WarnSign"));
	BoundaryWarningIcon = WarningIcon.Object;
	SpecialOrderStartToast.bIconOwnColours = true;
	SpecialOrderStartToast.Message = FText::FromString(TEXT("指定された惑星へ向かい、特殊な貨物を届けよう！"));
	UpgradeToastFormat = FText::FromString(TEXT("{Name}が強化された！Lv.{Level}になった！"));
	UnlockToastFormat = FText::FromString(TEXT("{Name}が解放された！"));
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
	if (OrderTicket && SpeedMeter)
	{
		OrderTicket->SetRainbowFrom(SpeedMeter->Motion);
	}
	TArray<UWidget*> Avoided;
	for (UWidget* Panel : { static_cast<UWidget*>(Score), static_cast<UWidget*>(Time), static_cast<UWidget*>(Combo),
		static_cast<UWidget*>(OrderTicket), static_cast<UWidget*>(MissionBar), static_cast<UWidget*>(SpeedMeter), static_cast<UWidget*>(DestinationArrow), static_cast<UWidget*>(ControlHints) })
	{
		if (Panel)
		{
			Avoided.Add(Panel);
		}
	}
	if (WaypointLayer)
	{
		WaypointLayer->SetAvoidedWidgets(Avoided);
	}
	if (PlanetTag)
	{
		for (UWidget* Row : { static_cast<UWidget*>(UpgradeRow), static_cast<UWidget*>(CargoRow) })
		{
			if (Row)
			{
				Avoided.Add(Row);
			}
		}
		PlanetTag->SetAvoidedWidgets(Avoided);
	}
	if (Toast)
	{
		Toast->OnDismiss.AddUniqueDynamic(this, &USKKBHudWidget::HandleToastDismissed);
	}
	BindProgression();
}

void USKKBHudWidget::NativeDestruct()
{
	UnbindProgression();
	Super::NativeDestruct();
}

void USKKBHudWidget::BindProgression()
{
	USKKBProgressionComponent* Progression = USKKBProgressionComponent::Get(this);
	if (!Progression || BoundProgression == Progression)
	{
		return;
	}
	UnbindProgression();
	BoundProgression = Progression;
	UpgradeRaisedHandle = Progression->OnUpgradeRaised.AddUObject(this, &USKKBHudWidget::HandleUpgradeRaised);
	CargoUnlockedHandle = Progression->OnCargoUnlocked.AddUObject(this, &USKKBHudWidget::HandleCargoUnlocked);
}

void USKKBHudWidget::UnbindProgression()
{
	if (USKKBProgressionComponent* Progression = BoundProgression.Get())
	{
		Progression->OnUpgradeRaised.Remove(UpgradeRaisedHandle);
		Progression->OnCargoUnlocked.Remove(CargoUnlockedHandle);
	}
	BoundProgression.Reset();
	UpgradeRaisedHandle.Reset();
	CargoUnlockedHandle.Reset();
}

void USKKBHudWidget::HandleUpgradeRaised(EShipUpgrade Upgrade, int32 NewLevel)
{
	const UShipUpgradeDefinition* Upgrades = BoundProgression.IsValid() ? BoundProgression->GetUpgrades() : nullptr;
	if (!Upgrades)
	{
		return;
	}
	const FShipUpgradeHudLook& Look = Upgrades->GetHudLook(Upgrade);
	FSKKBHudToastMessage Message = SKKBHudRewardToast::ForUpgrade(UpgradeToastFormat, Look.DisplayName, UpgradeToastNameColour, Look.Icon, NewLevel);
	Message.bPlaySound = !USKKBSfxProfile::Get().Reward.Upgrade.CanPlayOneShot();
	PushToast(Message);
}

void USKKBHudWidget::HandleCargoUnlocked(const UCargoTypeDefinition& Cargo)
{
	FSKKBHudToastMessage Message = SKKBHudRewardToast::ForUnlock(UnlockToastFormat, Cargo.DisplayName, Cargo.HudColour, Cargo.HudIcon);
	Message.bPlaySound = !USKKBSfxProfile::Get().Reward.Unlock.CanPlayOneShot();
	PushToast(Message);
}

void USKKBHudWidget::HandleToastDismissed(const FSKKBHudToastMessage& Message)
{
	if (Message.OrderKind == ESKKBOrderToastKind::Start && RuleToasts.NoteToastDismissed(Message.Message) && MissionBar)
	{
		MissionBar->FlashHints();
	}
}

void USKKBHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	BindProgression();
	// UMG ticks widgets while the game is paused; the HUD's clock must not.
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}
	const ASKKBGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ASKKBGameState>() : nullptr;
	ApplyReveal(GetRoundReveal(GameState));
	FeedShiftCards();
	if (DestinationArrow)
	{
		DestinationArrow->Refresh(InDeltaTime);
	}
	ASKKBShipPawn* Ship = Cast<ASKKBShipPawn>(GetOwningPlayerPawn());
	const UOrderRuleComponent* Rules = GameState ? GameState->GetOrderRules() : nullptr;
	const UDeliveryOrder* Carried = Ship && Rules ? Rules->FindCarriedOrder(*Ship) : nullptr;
	if (Toast)
	{
		Toast->DiscardInvalidOrderToasts(Carried);
		Toast->SetBoundaryWarningActive(Ship && Ship->ShouldPresentBoundaryWarning(), BoundaryWarningText, BoundaryWarningIcon);
	}
	RefreshMeterTilt(Ship ? Ship->GetTelemetry().SpeedMs : 0.f);
	FlyRewardMote(MyGeometry, Ship);
	if (GameState)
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
	const FFlightControlParams& Control = Ship->GetControlParams();
	SpeedMeterViewModel->SetSpeedCaps(Control.TopSpeed, static_cast<float>(FlightControlMath::SpeedLimit(true, Control)));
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
		FeedCarriedOrder(Carried, InDeltaTime);
	}
}

bool USKKBHudWidget::PushToast(const FSKKBHudToastMessage& Message)
{
	return Toast && Toast->Push(Message);
}

void USKKBHudWidget::SetFlowReveal_Implementation(float Progress, bool bInteractive)
{
	SetRenderOpacity(Progress);
	SetVisibility(Progress > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void USKKBHudWidget::SetFlowIrisActive_Implementation(bool bActive)
{
	if (IrisRetainer)
	{
		IrisRetainer->SetRetainRendering(bActive);
	}
}

float USKKBHudWidget::GetRoundReveal(const ASKKBGameState* GameState) const
{
	const UGameRoundClockComponent* Clock = GameState ? GameState->GetGameRoundClock() : nullptr;
	if (!Clock)
	{
		return 1.f;
	}
	FSKKBHudRoundPhase Phase;
	Phase.bWaiting = Clock->IsWaitingForRound();
	Phase.IntroAgeS = Clock->GetIntroAgeS();
	Phase.IntroDurationS = Clock->GetIntroDurationS();
	Phase.EndAgeS = Clock->GetEndAgeS();
	Phase.bEndingViewFollows = GameState->IsViewFlowRunning();
	return SKKBHudReveal::At(Phase, Reveal);
}

void USKKBHudWidget::ApplyReveal(float Opacity)
{
	// The speed meter is the tilt box's content: a retainer applies an inherited opacity twice (SRetainerWidget), so the fade goes on the content.
	if (MissionBar)
	{
		MissionBar->HudReveal = Opacity;
	}
	for (UWidget* Panel : { static_cast<UWidget*>(Score), static_cast<UWidget*>(Time), static_cast<UWidget*>(Combo),
		static_cast<UWidget*>(OrderTicket), static_cast<UWidget*>(WaypointLayer), static_cast<UWidget*>(DestinationArrow), static_cast<UWidget*>(PlanetTag), static_cast<UWidget*>(SpeedMeter),
		static_cast<UWidget*>(Toast), static_cast<UWidget*>(UpgradeRow), static_cast<UWidget*>(CargoRow) })
	{
		if (Panel)
		{
			Panel->SetRenderOpacity(Opacity);
		}
	}
	if (ControlHints)
	{
		ControlHints->SetReveal(Opacity);
	}
}

void USKKBHudWidget::FlyRewardMote(const FGeometry& MyGeometry, const ASKKBShipPawn* Ship) const
{
	if (!Img_RewardMote)
	{
		return;
	}
	FSKKBHudWaitingSlot Waiting = UpgradeRow ? UpgradeRow->GetWaitingSlot() : FSKKBHudWaitingSlot();
	if (!Waiting.Slot && CargoRow)
	{
		Waiting = CargoRow->GetWaitingSlot();
	}
	USKKBHudSideSlotWidget* Target = Waiting.Slot;
	const float FlashDelayS = Waiting.FlashDelayS;
	if (!Target || FlashDelayS <= 0.f || FlashDelayS > RewardMote.FlightS)
	{
		Img_RewardMote->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FVector2D ScreenSize = MyGeometry.GetLocalSize();
	FVector2D Start = ScreenSize * 0.5;
	FVector2D ShipOnScreen;
	if (Ship && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), Ship->GetActorLocation(), ShipOnScreen, true))
	{
		Start = ShipOnScreen;
	}
	const FVector2D End = MyGeometry.AbsoluteToLocal(Target->GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f)));
	const float ArcPx = RewardMote.ArcHeight * ScreenSize.Y;
	const auto PointWithDelay = [&](const float DelayS)
	{
		const float Progress = FMath::Clamp(1.f - DelayS / RewardMote.FlightS, 0.f, 1.f);
		return SKKBHudRewardMote::PointAt(Start, End, ArcPx, SKKBHudRewardMote::EaseInOutCubic(Progress));
	};
	const FVector2D Head = PointWithDelay(FlashDelayS);
	const FVector2D Streak = Head - PointWithDelay(FlashDelayS + RewardMote.TailS);
	const FVector2D Direction = Streak.IsNearlyZero() ? FVector2D(1.0, 0.0) : Streak.GetSafeNormal();
	const double LengthPx = Streak.Size() + RewardMote.HeadPx;
	if (UCanvasPanelSlot* MoteSlot = Cast<UCanvasPanelSlot>(Img_RewardMote->Slot))
	{
		MoteSlot->SetPosition(Head + Direction * (RewardMote.HeadPx * 0.5));
		MoteSlot->SetSize(FVector2D(LengthPx, RewardMote.HeadPx));
	}
	if (UMaterialInstanceDynamic* MoteMaterial = Img_RewardMote->GetDynamicMaterial())
	{
		MoteMaterial->SetScalarParameterValue(TEXT("Aspect"), LengthPx / RewardMote.HeadPx);
	}
	Img_RewardMote->SetRenderTransformPivot(FVector2D(1.0, 0.5));
	Img_RewardMote->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)));
	Img_RewardMote->SetVisibility(ESlateVisibility::HitTestInvisible);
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
		if (ShiftEnd->HasCardJustLanded())
		{
			SKKBHudSfx::Play(this, EHudSound::RoundEndCardLand);
		}
		if (ShiftEnd->HasStampJustLanded())
		{
			SKKBHudSfx::Play(this, EHudSound::RoundEndStampLand);
		}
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

void USKKBHudWidget::FeedCarriedOrder(const UDeliveryOrder* Carried, float DeltaSeconds)
{
	if (!OrderTicket && !MissionBar)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const ASKKBGameState* GameState = World ? World->GetGameState<ASKKBGameState>() : nullptr;
	const FSKKBHudRuleToastFrame RuleFrame = RuleToasts.Advance(Carried, SpecialOrderStartToast.Message, DeltaSeconds);
	if (Carried)
	{
		PushRuleToasts(*Carried, RuleFrame);
		LastCarriedOrder = Carried;
	}
	if (RuleFrame.bFlashHints && MissionBar)
	{
		MissionBar->FlashHints(2);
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

FSKKBHudToastMessage USKKBHudWidget::MakeSpecialOrderToast(const UDeliveryOrder& Order, const FText& Text, ESKKBOrderToastKind Kind) const
{
	FSKKBHudToastMessage Message = SpecialOrderStartToast;
	Message.SourceOrder = &Order;
	Message.OrderKind = Kind;
	Message.Message = Text;
	if (const UCargoTypeDefinition* Cargo = Order.GetCargoType())
	{
		Message.Icon = Cargo->HudIcon;
	}
	return Message;
}

void USKKBHudWidget::PushRuleToasts(const UDeliveryOrder& Carried, const FSKKBHudRuleToastFrame& Frame)
{
	if (Frame.StartToast)
	{
		RuleToasts.NoteStartToastPushed(PushToast(MakeSpecialOrderToast(Carried, *Frame.StartToast, ESKKBOrderToastKind::Start)));
	}
	if (Frame.ReadyToast)
	{
		FSKKBHudToastMessage Ready = MakeSpecialOrderToast(Carried, *Frame.ReadyToast, ESKKBOrderToastKind::Ready);
		Ready.bShowNow = true;
		const UCargoTypeDefinition* CargoType = Carried.GetCargoType();
		Ready.bPlaySound = !USKKBSfxProfile::Get().HasSeedFullGrownCue(CargoType ? CargoType->TypeId : FGameplayTag());
		PushToast(Ready);
	}
	if (Frame.HintToast)
	{
		PushToast(MakeSpecialOrderToast(Carried, *Frame.HintToast, ESKKBOrderToastKind::Hint));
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

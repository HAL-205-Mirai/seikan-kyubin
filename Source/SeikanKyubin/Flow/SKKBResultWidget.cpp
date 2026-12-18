#include "Flow/SKKBResultWidget.h"
#include "UI/Sound/SKKBUISoundProfile.h"

#include "Components/Button.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameState.h"
#include "Flow/SKKBResultCardWidget.h"
#include "GameRound/GameRoundClockComponent.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Score/SKKBScoreComponent.h"
#include "Ship/SKKBShipPawn.h"
#include "UI/Button/SKKBButtonWidget.h"

void USKKBResultWidget::SetFlowReveal_Implementation(float Progress, bool bInteractive)
{
	const float PreviousProgress = GetFlowReveal();
	const bool bRevealStarts = PreviousProgress <= 0.f && Progress > 0.f;
	const bool bRevealEnds = PreviousProgress > 0.f && Progress <= 0.f;
	Super::SetFlowReveal_Implementation(Progress, bInteractive);
	if (bRevealEnds)
	{
		// The panel is kept and reused next round: the listener must not outlive the round it was bound for.
		UnbindPendingRecord();
	}
	if (!Card)
	{
		return;
	}
	if (bRevealStarts)
	{
		bStampPlayed = false;
		bStampReady = false;
		Card->StampTime();
		const UWorld* World = GetWorld();
		const ASKKBGameState* GameState = World ? World->GetGameState<ASKKBGameState>() : nullptr;
		const UGameRoundClockComponent* Clock = GameState ? GameState->GetGameRoundClock() : nullptr;
		Card->StampRoundDuration(Clock ? Clock->GetRoundDurationS() : 0.f);
		if (const ASKKBShipPawn* Ship = ASKKBShipPawn::GetPlayerShip(this))
		{
			Card->StampScore(Ship->GetScoreComponent()->GetSnapshot().TotalScore);
		}
		ShowPlayRecord();
	}
	else if (Progress > 0.f)
	{
		RefreshPendingRecord();
	}
	TryPlayStamp();
}

void USKKBResultWidget::StampRecord(const FSKKBPlayRecord& Record)
{
	Card->StampPlayRecord(Record);
	bStampReady = Record.Status == ESKKBPlayRecordStatus::Online || Record.Status == ESKKBPlayRecordStatus::Offline;
	TryPlayStamp();
}

void USKKBResultWidget::TryPlayStamp()
{
	if (!bStampPlayed && bStampReady && GetFlowReveal() >= 1.f)
	{
		bStampPlayed = true;
		SKKBUISound::Play(this, ESKKBUISound::RecordStamp);
	}
}

UWidget* USKKBResultWidget::GetFlowDefaultFocus_Implementation()
{
	return Btn_Action->GetHit();
}

TArray<UWidget*> USKKBResultWidget::GetRevealContents() const
{
	return { HeaderContent, StickerContent, ActionContent, CardContent };
}

void USKKBResultWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Btn_Action->OnClicked.AddUniqueDynamic(this, &USKKBResultWidget::HandleActionClicked);
}

void USKKBResultWidget::NativeDestruct()
{
	UnbindPendingRecord();
	Super::NativeDestruct();
}

USKKBRecordSubsystem* USKKBResultWidget::FindRecordSubsystem() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<USKKBRecordSubsystem>() : nullptr;
}

void USKKBResultWidget::HandlePlayRecorded(const FSKKBPlayRecord& Record)
{
	if (Card)
	{
		StampRecord(Record);
	}
	UnbindPendingRecord();
}

void USKKBResultWidget::ShowPlayRecord()
{
	UnbindPendingRecord();
	USKKBRecordSubsystem* Subsystem = FindRecordSubsystem();
	StampRecord(Subsystem ? Subsystem->GetLastPlayRecord() : FSKKBPlayRecord());
	if (Subsystem && Subsystem->IsPlayRecordPending())
	{
		Subsystem->OnPlayRecorded.AddUniqueDynamic(this, &USKKBResultWidget::HandlePlayRecorded);
		PendingRecordSubsystem = Subsystem;
		bPendingRecordBound = true;
	}
}

void USKKBResultWidget::RefreshPendingRecord()
{
	if (!bPendingRecordBound || !Card)
	{
		return;
	}
	USKKBRecordSubsystem* Subsystem = PendingRecordSubsystem.Get();
	if (Subsystem && Subsystem->IsPlayRecordPending())
	{
		return;
	}
	// The record left Pending without a broadcast (it was cleared), or its subsystem is gone: without this the card
	// would stay at the pending text.
	StampRecord(Subsystem ? Subsystem->GetLastPlayRecord() : FSKKBPlayRecord());
	UnbindPendingRecord();
}

void USKKBResultWidget::UnbindPendingRecord()
{
	if (USKKBRecordSubsystem* Subsystem = PendingRecordSubsystem.Get())
	{
		Subsystem->OnPlayRecorded.RemoveDynamic(this, &USKKBResultWidget::HandlePlayRecorded);
	}
	PendingRecordSubsystem.Reset();
	bPendingRecordBound = false;
}

void USKKBResultWidget::HandleActionClicked()
{
	GoToFlowView(ActionView);
}

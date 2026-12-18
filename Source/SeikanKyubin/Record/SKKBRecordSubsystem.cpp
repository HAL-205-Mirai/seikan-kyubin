#include "Record/SKKBRecordSubsystem.h"

#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Record/SKKBRecordCodes.h"
#include "Record/SKKBRecordQueue.h"
#include "Record/SKKBRecordSecrets.h"
#include "Record/SKKBRecordSettings.h"

FSKKBRecordStartup USKKBRecordSubsystem::MakeStartup(bool bIsEditor, int32 EditorCVar, const FString& SecretsPath,
	const USKKBRecordSettings& Settings, const TCHAR* CommandLine)
{
	FSKKBRecordStartup RecordStartup;
	if (bIsEditor && EditorCVar != 1)
	{
		RecordStartup.DisabledReason = TEXT("disabled in the editor (skkb.Record.Editor 0)");
		return RecordStartup;
	}
	auto& RecordConfig = RecordStartup.Config;
	if (!SKKBRecordSecrets::Load(SecretsPath, RecordConfig.Secrets, RecordStartup.DisabledReason))
	{
		return RecordStartup;
	}
	RecordConfig.Endpoint = SKKBRecordSecrets::ResolveEndpoint(Settings, RecordConfig.Secrets.Environment);
	RecordConfig.ProbeIntervalS = Settings.ProbeIntervalS;
	RecordConfig.ProbeTimeoutS = Settings.ProbeTimeoutS;
	RecordConfig.SubmitAttemptTimeoutS = Settings.SubmitAttemptTimeoutS;
	RecordConfig.SubmitRetries = Settings.SubmitRetries;
	RecordConfig.SubmitRetryDelayS = Settings.SubmitRetryDelayS;
	RecordConfig.SubmitDeadlineS = Settings.SubmitDeadlineS;
	RecordConfig.QueueRoot = FSKKBRecordQueue::DefaultRoot();
	FString RecordProblem;
	RecordConfig.MachinePrefix = SKKBRecordCodes::ResolveMachinePrefix(CommandLine, Settings.MachinePrefix, RecordProblem);
	if (!RecordProblem.IsEmpty())
	{
		UE_LOG(LogSKKBRecord, Error, TEXT("%s"), *RecordProblem);
	}
	RecordStartup.bEnabled = true;
	return RecordStartup;
}

void USKKBRecordSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const auto* RecordCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("skkb.Record.Editor"));
	const auto RecordStartup = MakeStartup(GIsEditor, RecordCVar ? RecordCVar->GetInt() : 0,
		SKKBRecordSecrets::DefaultPath(), *GetDefault<USKKBRecordSettings>(), FCommandLine::Get());
	Start(RecordStartup, []() -> TSharedRef<ISKKBRecordTransport> { return MakeShared<FSKKBHttpRecordTransport>(); });
}

void USKKBRecordSubsystem::Start(const FSKKBRecordStartup& Startup, TFunction<TSharedRef<ISKKBRecordTransport>()> MakeTransport)
{
	// One start per subsystem object; a second one would leak the first ticker and client.
	check(!Client && !RecordTicker.IsValid());
	DisabledReason = Startup.DisabledReason;
	if (!Startup.bEnabled)
	{
		if (GIsEditor)
		{
			UE_LOG(LogSKKBRecord, Display, TEXT("Record server: %s"), *DisabledReason);
		}
		else
		{
			UE_LOG(LogSKKBRecord, Error, TEXT("Record server: %s"), *DisabledReason);
		}
		return;
	}

	Endpoint = Startup.Config.Endpoint;
	RecordMachinePrefix = Startup.Config.MachinePrefix;
	RecordQueueDir = Startup.Config.QueueRoot.IsEmpty() ? FString() :
		FPaths::Combine(Startup.Config.QueueRoot, LexToString(Endpoint.Environment));
	UE_LOG(LogSKKBRecord, Display, TEXT("Record server: env=%s url=%s prefix=%c queue=%s"),
		LexToString(Endpoint.Environment), *Endpoint.BaseUrl, RecordMachinePrefix, *RecordQueueDir);
	Transport = MakeTransport();
	Client = MakeUnique<FSKKBRecordClient>(Startup.Config, Transport.ToSharedRef());
	Client->OnRecorded = [this](const FSKKBPlayRecord& Record) { OnPlayRecorded.Broadcast(Record); };
	Client->OnStateChanged = [this](ESKKBOnlineState RecordState) { OnOnlineStateChanged.Broadcast(RecordState); };
	RecordTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		Client->Tick();
		return true;
	}), 0.1f);
}

void USKKBRecordSubsystem::Deinitialize()
{
	FTSTicker::RemoveTicker(RecordTicker);
	Client.Reset();
	Transport.Reset();
	Super::Deinitialize();
}

void USKKBRecordSubsystem::SubmitScore(int32 Score, int32 MaxCombo, int32 DurationS)
{
	if (Client)
	{
		Client->Submit(Score, MaxCombo, DurationS);
		return;
	}
	DisabledRecord = {};
	DisabledRecord.Status = ESKKBPlayRecordStatus::Disabled;
	DisabledRecord.Score = Score;
	DisabledRecord.MaxCombo = MaxCombo;
	OnPlayRecorded.Broadcast(DisabledRecord);
}

void USKKBRecordSubsystem::BeginPendingRecord()
{
	if (Client)
	{
		Client->BeginPending();
	}
}

void USKKBRecordSubsystem::ClearLastPlayRecord()
{
	if (Client)
	{
		Client->ClearLastRecord();
	}
	DisabledRecord = {};
}

FSKKBPlayRecord USKKBRecordSubsystem::GetLastPlayRecord() const
{
	return Client ? Client->GetLastRecord() : DisabledRecord;
}

bool USKKBRecordSubsystem::IsPlayRecordPending() const
{
	return Client && Client->IsPending();
}

ESKKBOnlineState USKKBRecordSubsystem::GetOnlineState() const
{
	return Client ? Client->GetOnlineState() : ESKKBOnlineState::Disabled;
}

bool USKKBRecordSubsystem::IsOnline() const
{
	return GetOnlineState() == ESKKBOnlineState::Online;
}

int32 USKKBRecordSubsystem::GetQueuedCount() const
{
	return Client ? Client->GetQueuedCount() : 0;
}

void USKKBRecordSubsystem::Flush()
{
	if (Client)
	{
		Client->Flush();
	}
}

void USKKBRecordSubsystem::SetForceOffline(bool bRecordForce)
{
	if (Client)
	{
		Client->SetForceOffline(bRecordForce);
	}
}

bool USKKBRecordSubsystem::GetClockSkewSeconds(float& OutSeconds) const
{
	if (!Client)
	{
		return false;
	}
	const auto RecordSkew = Client->GetClockSkewSeconds();
	if (!RecordSkew)
	{
		return false;
	}
	OutSeconds = static_cast<float>(*RecordSkew);
	return true;
}

void USKKBRecordSubsystem::GetRankings(int32 Offset, int32 Count, FSKKBOnRankingsLoaded OnLoaded)
{
	GetRankingsNative(Offset, Count, [OnLoaded](bool bRecordSuccess, const TArray<FSKKBRankingEntry>& RecordEntries)
	{
		OnLoaded.ExecuteIfBound(bRecordSuccess, RecordEntries);
	});
}

void USKKBRecordSubsystem::GetRankingsNative(int32 Offset, int32 Count,
	TFunction<void(bool, const TArray<FSKKBRankingEntry>&)> OnDone)
{
	if (Client)
	{
		Client->GetRankings(Offset, Count, MoveTemp(OnDone));
	}
	else
	{
		OnDone(false, {});
	}
}

FString USKKBRecordSubsystem::DescribeStatus() const
{
	const auto RecordPlay = GetLastPlayRecord();
	TOptional<double> RecordSkew;
	if (Client)
	{
		RecordSkew = Client->GetClockSkewSeconds();
	}
	const FString RecordSkewText = RecordSkew ? FString::Printf(TEXT("%.1f s"), *RecordSkew) : TEXT("unknown");
	const FString RecordHead = IsEnabled()
		? FString(TEXT("Record server: enabled"))
		: FString::Printf(TEXT("Record server: disabled %s"), *DisabledReason);
	return FString::Printf(TEXT("%s\nenv=%s url=%s\nonline=%s skew=%s\nprefix=%c queued=%d queue=%s\nlast=%s score=%d maxCombo=%d code=%s rank=%d total=%d card=%s"),
		*RecordHead,
		IsEnabled() ? LexToString(Endpoint.Environment) : TEXT("unknown"), *Endpoint.BaseUrl,
		*StaticEnum<ESKKBOnlineState>()->GetNameStringByValue(static_cast<int64>(GetOnlineState())), *RecordSkewText,
		RecordMachinePrefix, GetQueuedCount(), *RecordQueueDir,
		*StaticEnum<ESKKBPlayRecordStatus>()->GetNameStringByValue(static_cast<int64>(RecordPlay.Status)),
		RecordPlay.Score, RecordPlay.MaxCombo, *RecordPlay.PlayCode, RecordPlay.Rank, RecordPlay.Total, *RecordPlay.CardUrl);
}

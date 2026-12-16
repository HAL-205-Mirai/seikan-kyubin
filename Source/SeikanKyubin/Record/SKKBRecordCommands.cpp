#include "Record/SKKBRecordSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	TAutoConsoleVariable<int32> SKKBRecordEditorCVar(
		TEXT("skkb.Record.Editor"), 0,
		TEXT("1 enables the record server in the editor. Takes effect at the start of the next PIE session."));

#if !UE_BUILD_SHIPPING
	USKKBRecordSubsystem* SKKBRecordForWorld(UWorld* RecordWorld, FOutputDevice& RecordOut)
	{
		auto* RecordGI = RecordWorld ? RecordWorld->GetGameInstance() : nullptr;
		auto* RecordSub = RecordGI ? RecordGI->GetSubsystem<USKKBRecordSubsystem>() : nullptr;
		if (!RecordSub)
		{
			RecordOut.Log(TEXT("No record subsystem in this world. Start PIE or a game first."));
		}
		return RecordSub;
	}

	void SKKBRecordStatus(const TArray<FString>&, UWorld* RecordWorld, FOutputDevice& RecordOut)
	{
		if (auto* RecordSub = SKKBRecordForWorld(RecordWorld, RecordOut))
		{
			RecordOut.Log(RecordSub->DescribeStatus());
		}
	}

	void SKKBRecordSubmit(const TArray<FString>& RecordArgs, UWorld* RecordWorld, FOutputDevice& RecordOut)
	{
		auto* RecordSub = SKKBRecordForWorld(RecordWorld, RecordOut);
		if (!RecordSub)
		{
			return;
		}
		int32 RecordScore, RecordCombo;
		if (RecordArgs.Num() != 2 || !LexTryParseString(RecordScore, *RecordArgs[0])
			|| !LexTryParseString(RecordCombo, *RecordArgs[1]) || RecordScore < 0 || RecordCombo < 0)
		{
			RecordOut.Log(TEXT("Usage: skkb.Record.Submit <score> <maxCombo>"));
			return;
		}
		RecordSub->SubmitScore(RecordScore, RecordCombo);
	}

	void SKKBRecordFlush(const TArray<FString>&, UWorld* RecordWorld, FOutputDevice& RecordOut)
	{
		if (auto* RecordSub = SKKBRecordForWorld(RecordWorld, RecordOut))
		{
			RecordSub->Flush();
		}
	}

	void SKKBRecordForceOffline(const TArray<FString>& RecordArgs, UWorld* RecordWorld, FOutputDevice& RecordOut)
	{
		if (RecordArgs.Num() != 1 || (RecordArgs[0] != TEXT("0") && RecordArgs[0] != TEXT("1")))
		{
			RecordOut.Log(TEXT("Usage: skkb.Record.ForceOffline 0|1"));
			return;
		}
		if (auto* RecordSub = SKKBRecordForWorld(RecordWorld, RecordOut))
		{
			RecordSub->SetForceOffline(RecordArgs[0] == TEXT("1"));
		}
	}

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SKKBRecordFlushCommand(
		TEXT("skkb.Record.Flush"), TEXT("Try uploading queued plays now."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SKKBRecordFlush));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SKKBRecordForceOfflineCommand(
		TEXT("skkb.Record.ForceOffline"), TEXT("skkb.Record.ForceOffline 0|1 releases or forces offline mode."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SKKBRecordForceOffline));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SKKBRecordStatusCommand(
		TEXT("skkb.Record.Status"), TEXT("Show the record server configuration and last play."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SKKBRecordStatus));

	FAutoConsoleCommandWithWorldArgsAndOutputDevice SKKBRecordSubmitCommand(
		TEXT("skkb.Record.Submit"), TEXT("skkb.Record.Submit <score> <maxCombo> submits one play."),
		FConsoleCommandWithWorldArgsAndOutputDeviceDelegate::CreateStatic(&SKKBRecordSubmit));
#endif
}

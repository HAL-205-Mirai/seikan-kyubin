#pragma once

#include "Containers/Ticker.h"
#include "Record/SKKBRecordClient.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SKKBRecordSubsystem.generated.h"

class USKKBRecordSettings;

struct FSKKBRecordStartup
{
	bool bEnabled = false;
	FString DisabledReason;
	FSKKBRecordClient::FConfig Config;
};

DECLARE_DYNAMIC_DELEGATE_TwoParams(FSKKBOnRankingsLoaded, bool, bSuccess, const TArray<FSKKBRankingEntry>&, Entries);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSKKBOnPlayRecorded, const FSKKBPlayRecord&, Record);

UCLASS()
class SEIKANKYUBIN_API USKKBRecordSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static FSKKBRecordStartup MakeStartup(bool bIsEditor, int32 EditorCVar, const FString& SecretsPath,
		const USKKBRecordSettings& Settings, const TCHAR* CommandLine);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

#if WITH_DEV_AUTOMATION_TESTS
	void StartForTest(const FSKKBRecordStartup& Startup, TFunction<TSharedRef<ISKKBRecordTransport>()> MakeTransport)
	{
		Start(Startup, MoveTemp(MakeTransport));
	}
#endif

	UFUNCTION(BlueprintCallable, Category="Record")
	void SubmitScore(int32 Score, int32 MaxCombo);

	UFUNCTION(BlueprintCallable, Category="Record")
	void BeginPendingRecord();

	UFUNCTION(BlueprintCallable, Category="Record")
	void ClearLastPlayRecord();

	UFUNCTION(BlueprintCallable, Category="Record")
	void GetRankings(int32 Offset, int32 Count, FSKKBOnRankingsLoaded OnLoaded);

	UFUNCTION(BlueprintPure, Category="Record")
	FSKKBPlayRecord GetLastPlayRecord() const;

	UFUNCTION(BlueprintPure, Category="Record")
	bool IsPlayRecordPending() const;

	UPROPERTY(BlueprintAssignable, Category="Record")
	FSKKBOnPlayRecorded OnPlayRecorded;

	void GetRankingsNative(int32 Offset, int32 Count, TFunction<void(bool, const TArray<FSKKBRankingEntry>&)> OnDone);
	FString DescribeStatus() const;
	bool IsEnabled() const { return Client.IsValid(); }

private:
	void Start(const FSKKBRecordStartup& Startup, TFunction<TSharedRef<ISKKBRecordTransport>()> MakeTransport);

	FTSTicker::FDelegateHandle RecordTicker;
	TSharedPtr<ISKKBRecordTransport> Transport;
	TUniquePtr<FSKKBRecordClient> Client;
	FSKKBRecordEndpoint Endpoint;
	FString DisabledReason;
	FSKKBPlayRecord DisabledRecord;
};

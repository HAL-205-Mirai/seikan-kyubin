#include "Record/SKKBRecordSettings.h"

USKKBRecordSettings::USKKBRecordSettings()
{
	CategoryName = TEXT("Game");

	DevBaseUrl = TEXT("https://ranking-dev.seikan-kyubin.top");
	ProdBaseUrl = TEXT("https://ranking.seikan-kyubin.top");
	DevCardUrlTemplate = TEXT("https://play-dev.seikan-kyubin.top/{PLAY_CODE}");
	ProdCardUrlTemplate = TEXT("https://play.seikan-kyubin.top/{PLAY_CODE}");
	MachinePrefix = TEXT("X");
	ProbeIntervalS = 30.f;
	ProbeTimeoutS = 5.f;
	SubmitAttemptTimeoutS = 10.f;
	SubmitRetries = 2;
	SubmitRetryDelayS = 1.f;
	SubmitDeadlineS = 15.f;
	RoundViewName = TEXT("gameplay");
}

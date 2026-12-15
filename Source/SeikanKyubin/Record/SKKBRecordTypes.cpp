#include "Record/SKKBRecordTypes.h"

DEFINE_LOG_CATEGORY(LogSKKBRecord);

const TCHAR* LexToString(ESKKBRecordEnvironment Environment)
{
	return Environment == ESKKBRecordEnvironment::Prod ? TEXT("prod") : TEXT("dev");
}

const TCHAR* LexToString(ESKKBPlayState State)
{
	switch (State)
	{
	case ESKKBPlayState::Queued:
		return TEXT("queued");
	case ESKKBPlayState::Done:
		return TEXT("done");
	case ESKKBPlayState::Submitting:
	default:
		return TEXT("submitting");
	}
}

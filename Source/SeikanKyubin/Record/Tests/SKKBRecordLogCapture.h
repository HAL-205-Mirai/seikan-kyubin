#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/CriticalSection.h"
#include "Logging/StructuredLog.h"
#include "Misc/FeedbackContext.h"
#include "Misc/ScopeLock.h"

class FSKKBRecordLogCapture;

/**
 * The one process-lifetime object that stands in for GWarn while a capture is alive. Test-only.
 *
 * A logging thread can have snapshotted GWarn before the capture is destroyed; it then still calls this tap, which
 * forwards the line to Previous (the automation framework's message filter, which outlives the test) exactly as
 * before. While a capture is set it also hands LogSKKBRecord Error/Warning/Display lines to it with their real
 * verbosity: the filter lowers a line that matches an expected message to Verbose before it reaches the real GWarn
 * and GLog (AutomationTest.cpp:1207-1209, 277-297), so a device on GLog cannot tell the original level. FMsg routes
 * Error, Warning, Display and SetColor to GWarn with the original verbosity (LogMacros.cpp:28-43,78-97).
 */
class FSKKBRecordLogTap : public FFeedbackContext
{
public:
	virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override;
	virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category, double Time) override;
	virtual void SerializeRecord(const UE::FLogRecord& Record) override;

private:
	friend class FSKKBRecordLogCapture;

	/**
	 * Previous and ActiveCapture are guarded by Mutex. A capture clears ActiveCapture under the lock before it dies,
	 * so a line that arrives afterwards is only forwarded.
	 */
	FFeedbackContext* Previous = nullptr;
	FSKKBRecordLogCapture* ActiveCapture = nullptr;
	FCriticalSection Mutex;

	/** Records V in the active capture, if any, and returns whom to forward to. Called under Mutex. */
	FFeedbackContext* RecordAndTakePrevious(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category);
};

/**
 * Records LogSKKBRecord lines, with their real verbosity, while alive. Test-only.
 *
 * The constructor points GWarn at the process-lifetime tap; the destructor clears the tap and restores the previous
 * GWarn after a non-fatal ownership check. Only one capture may be alive at a time. Keep it inside one It, and do not
 * destroy it while another thread may still be inside its own logging call.
 */
class FSKKBRecordLogCapture
{
public:
	FSKKBRecordLogCapture();
	~FSKKBRecordLogCapture();

	/** Lines of exactly this verbosity whose text contains Fragment (case-sensitive). */
	int32 Count(ELogVerbosity::Type Verbosity, const TCHAR* Fragment) const;

private:
	friend class FSKKBRecordLogTap;

	static const FName& GetRecordCategory();
	void RecordLine(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category);

	mutable FCriticalSection Mutex;
	TArray<TPair<ELogVerbosity::Type, FString>> Lines;
};

/** The tap is a function-local static, so it outlives every capture and every logging thread. */
inline FSKKBRecordLogTap& GetSKKBRecordLogTap()
{
	static FSKKBRecordLogTap RecordTap;
	return RecordTap;
}

inline void FSKKBRecordLogTap::Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category)
{
	FFeedbackContext* const RecordPrevious = RecordAndTakePrevious(V, Verbosity, Category);
	if (RecordPrevious != nullptr)
	{
		RecordPrevious->Serialize(V, Verbosity, Category);
	}
}

inline void FSKKBRecordLogTap::Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category,
	double Time)
{
	FFeedbackContext* const RecordPrevious = RecordAndTakePrevious(V, Verbosity, Category);
	if (RecordPrevious != nullptr)
	{
		RecordPrevious->Serialize(V, Verbosity, Category, Time);
	}
}

inline void FSKKBRecordLogTap::SerializeRecord(const UE::FLogRecord& Record)
{
	FFeedbackContext* RecordPrevious = nullptr;
	{
		FScopeLock RecordLock(&Mutex);
		if (ActiveCapture != nullptr && Record.GetCategory() == FSKKBRecordLogCapture::GetRecordCategory())
		{
			TStringBuilder<512> RecordText;
			Record.FormatMessageTo(RecordText);
			ActiveCapture->RecordLine(*RecordText, Record.GetVerbosity(), Record.GetCategory());
		}
		RecordPrevious = Previous;
	}
	if (RecordPrevious != nullptr)
	{
		RecordPrevious->SerializeRecord(Record);
	}
}

inline FFeedbackContext* FSKKBRecordLogTap::RecordAndTakePrevious(const TCHAR* V,
	ELogVerbosity::Type Verbosity, const FName& Category)
{
	FScopeLock RecordLock(&Mutex);
	if (ActiveCapture != nullptr)
	{
		ActiveCapture->RecordLine(V, Verbosity, Category);
	}
	return Previous;
}

inline FSKKBRecordLogCapture::FSKKBRecordLogCapture()
{
	FSKKBRecordLogTap& RecordTap = GetSKKBRecordLogTap();
	FScopeLock RecordLock(&RecordTap.Mutex);
	check(RecordTap.ActiveCapture == nullptr);
	RecordTap.Previous = GWarn;
	RecordTap.ActiveCapture = this;
	GWarn = &RecordTap;
}

inline FSKKBRecordLogCapture::~FSKKBRecordLogCapture()
{
	FSKKBRecordLogTap& RecordTap = GetSKKBRecordLogTap();
	FScopeLock RecordLock(&RecordTap.Mutex);
	ensureMsgf(GWarn == &RecordTap, TEXT("GWarn no longer points at FSKKBRecordLogTap; restoring the previous one anyway"));
	RecordTap.ActiveCapture = nullptr;
	GWarn = RecordTap.Previous;
}

inline int32 FSKKBRecordLogCapture::Count(ELogVerbosity::Type Verbosity, const TCHAR* Fragment) const
{
	FScopeLock RecordLock(&Mutex);
	int32 RecordCount = 0;
	for (const TPair<ELogVerbosity::Type, FString>& RecordLineEntry : Lines)
	{
		if (RecordLineEntry.Key == Verbosity && RecordLineEntry.Value.Contains(Fragment, ESearchCase::CaseSensitive))
		{
			++RecordCount;
		}
	}
	return RecordCount;
}

inline const FName& FSKKBRecordLogCapture::GetRecordCategory()
{
	static const FName RecordCategory(TEXT("LogSKKBRecord"));
	return RecordCategory;
}

inline void FSKKBRecordLogCapture::RecordLine(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category)
{
	if (Category != GetRecordCategory())
	{
		return;
	}
	FScopeLock RecordLock(&Mutex);
	Lines.Add(TPair<ELogVerbosity::Type, FString>(Verbosity, FString(V)));
}

#endif

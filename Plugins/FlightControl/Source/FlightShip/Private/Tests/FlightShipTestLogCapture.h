#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "HAL/CriticalSection.h"
#include "Logging/LogVerbosity.h"
#include "Misc/Guid.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeLock.h"
#include "UObject/NameTypes.h"

/**
 * Captures the lines one log category writes while this object is alive, so a spec can assert that a Log-verbosity
 * line was, or was not, written. The automation expected-message API cannot see such lines in UE 5.7: UE_LOG goes
 * through structured logging, and FAutomationTestMessageFilter only matches expected messages for Warning and Error
 * records (AutomationTest.cpp), so AddExpectedMessage at Log verbosity records no occurrence.
 *
 * The device removes itself from GLog in its destructor, so an early return or a failed TestX never leaves it
 * attached. Both its constructor and Lines() deliver the threaded log first, because the redirector may hand records
 * to devices later and a record queued by an earlier test must not land in this capture.
 */
namespace FlightShipTest
{
	/**
	 * A reason name no earlier call, test or run used. ClearFOVOverride and UnblockInput log a reason that was not set
	 * once per reason per process, so a spec that expects the line needs a reason nobody cleared before it in the same
	 * editor session.
	 */
	inline FName UniqueReason(const TCHAR* Prefix)
	{
		return FName(*FString::Printf(TEXT("%s_%s"), Prefix, *FGuid::NewGuid().ToString()));
	}

	class FLogCapture : public FOutputDevice
	{
	public:
		struct FLine
		{
			ELogVerbosity::Type Verbosity = ELogVerbosity::NoLogging;
			FString Text;
		};

		explicit FLogCapture(const FName InCategory)
			: Category(InCategory)
		{
			// Deliver what an earlier test queued before this device exists, so it cannot land in this capture.
			GLog->FlushThreadedLogs();
			GLog->AddOutputDevice(this);
		}

		virtual ~FLogCapture() override
		{
			GLog->RemoveOutputDevice(this);
		}

		FLogCapture(const FLogCapture&) = delete;
		FLogCapture& operator=(const FLogCapture&) = delete;

		/** Every line captured so far, after delivering what the log still holds. */
		TArray<FLine> Lines()
		{
			GLog->FlushThreadedLogs();
			FScopeLock Lock(&LinesGuard);
			return Captured;
		}

		/** The captured lines at Verbosity whose text contains Fragment. */
		TArray<FLine> LinesContaining(const ELogVerbosity::Type Verbosity, const FString& Fragment)
		{
			TArray<FLine> Matched;
			for (const FLine& Line : Lines())
			{
				if (Line.Verbosity == Verbosity && Line.Text.Contains(Fragment))
				{
					Matched.Add(Line);
				}
			}
			return Matched;
		}

	protected:
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& CategoryName) override
		{
			// The redirector may call this from another thread; the lock keeps the array safe. Other categories are
			// ignored, so a test sees only the lines of the category it asked for.
			if (CategoryName == Category)
			{
				FScopeLock Lock(&LinesGuard);
				Captured.Add({Verbosity, FString(V)});
			}
		}

	private:
		FName Category;
		FCriticalSection LinesGuard;
		TArray<FLine> Captured;
	};
}

#endif // WITH_DEV_AUTOMATION_TESTS

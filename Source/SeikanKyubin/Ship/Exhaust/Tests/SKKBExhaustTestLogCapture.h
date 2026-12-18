#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/Array.h"
#include "Containers/UnrealString.h"
#include "HAL/CriticalSection.h"
#include "Logging/LogVerbosity.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeLock.h"
#include "UObject/NameTypes.h"

/**
 * Captures the lines one log category writes while this object is alive, so a spec can count them. The game module
 * cannot include the flight plugin's Private test headers, so this is its own copy of the same device
 * (Plugins/FlightControl/Source/FlightShip/Private/Tests/FlightShipTestLogCapture.h): the automation expected-message
 * API cannot see Log-verbosity lines in UE 5.7, and a Warning line written twice must be countable here.
 *
 * The device removes itself from GLog in its destructor, so an early return or a failed TestX never leaves it
 * attached. Both its constructor and Lines() deliver the threaded log first, because the redirector may hand records
 * to devices later and a record queued by an earlier test must not land in this capture.
 */
namespace SKKBExhaustTest
{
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
			// The redirector may call this from another thread; the lock keeps the array safe.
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

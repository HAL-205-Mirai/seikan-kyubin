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
 * Captures the lines one log category writes while this object is alive, so the exhaust spec can count lines and
 * prove that nothing else was logged; NAME_None captures every category, so a "nothing logged" assert cannot miss an
 * engine or Niagara line in another category. The automation expected-message API matches Warning and Error records
 * (FAutomationTestMessageFilter, AutomationTest.cpp), but in UE 5.7 a declared Warning reaches the log devices
 * downgraded to Verbose: the capture counts such a line at Verbose, and a Warning it sees is an undeclared one. The
 * flight plugin's own tests use the same pattern
 * (Plugins/FlightControl/Source/FlightShip/Private/Tests/FlightShipTestLogCapture.h).
 *
 * This is the game module's own copy, uniquely named: a game-module test never includes a plugin Private/ header.
 * The device removes itself from GLog in its destructor, so an early return or a failed TestX never leaves it
 * attached. Both its constructor and Lines() deliver the threaded log first, because the redirector may hand records
 * to devices later and a record queued by an earlier test must not land in this capture.
 */
namespace SKKBExhaustTest
{
	class FSKKBExhaustTestLogCapture : public FOutputDevice
	{
	public:
		struct FLine
		{
			ELogVerbosity::Type Verbosity = ELogVerbosity::NoLogging;
			FString Text;
		};

		/** Captures Category; NAME_None captures every category. */
		explicit FSKKBExhaustTestLogCapture(const FName InCategory = NAME_None)
			: Category(InCategory)
		{
			// Deliver what an earlier test queued before this device exists, so it cannot land in this capture.
			GLog->FlushThreadedLogs();
			GLog->AddOutputDevice(this);
		}

		virtual ~FSKKBExhaustTestLogCapture() override
		{
			GLog->RemoveOutputDevice(this);
		}

		FSKKBExhaustTestLogCapture(const FSKKBExhaustTestLogCapture&) = delete;
		FSKKBExhaustTestLogCapture& operator=(const FSKKBExhaustTestLogCapture&) = delete;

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
			// The redirector may call this from another thread; the lock keeps the array safe. A named category is
			// filtered, so a test sees only the lines it asked for; NAME_None keeps every category.
			if (Category.IsNone() || CategoryName == Category)
			{
				FScopeLock Lock(&LinesGuard);
				Captured.Add({ Verbosity, FString(V) });
			}
		}

	private:
		FName Category;
		FCriticalSection LinesGuard;
		TArray<FLine> Captured;
	};
}

#endif // WITH_DEV_AUTOMATION_TESTS

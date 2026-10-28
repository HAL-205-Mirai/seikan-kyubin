#pragma once

#include "CoreMinimal.h"
#include "Flight/Control/Jet/JetControlParams.h"
#include "Flight/Control/ShipFlightParams.h"
#include "Flight/Telemetry/ShipTelemetry.h"

/** One line of the on-screen flight readout: an engine debug message, keyed so it updates in place. */
struct FReadoutLine
{
	int32 Key = 0;
	FColor Color = FColor::White;
	FString Text;
};

/** The on-screen flight readout (engine debug messages, top left). */
namespace FlightReadout
{
	/** Every key the readout may use, so lines not shown this frame can be removed. */
	FCS_OUTERWILDS_API TConstArrayView<int32> Keys();

	/** Ten-character bar: '|' per tenth of Fraction (clamped to 0..1), '.' for the rest. */
	FCS_OUTERWILDS_API FString Bar(float Fraction);

	/** Lines to show this frame, top to bottom. ASCII only: the on-screen debug font has no CJK glyphs. */
	FCS_OUTERWILDS_API TArray<FReadoutLine> Build(const FShipTelemetry& T, const FShipFlightParams& P, const FJetControlParams& J);

	/** Build with the default Jet tuning (the Outer Wilds lines do not use it). */
	FCS_OUTERWILDS_API TArray<FReadoutLine> Build(const FShipTelemetry& T, const FShipFlightParams& P);
}

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "SKKBPadState.generated.h"

/** The gamepad keys the UI shows. */
UENUM(BlueprintType)
enum class ESKKBPadKey : uint8
{
	LS,
	RS,
	RT,
	B,
	A,
	/** Appended last: the values above are saved in assets. */
	LB,
	RB
};

/** What the pad does right now, fed by key and axis reports. Plain data, no UObject. */
struct SEIKANKYUBIN_API FSKKBPadState
{
	void ReportButton(const FKey& Key, bool bDown);
	void ReportAxis(const FKey& Key, float Value);

	/** Screen space: right and down are positive, length at most 1. Zero for a key that is not a stick. */
	FVector2D GetStick(ESKKBPadKey PadKey) const;

	/** The button is held, the stick is outside the ship's dead zone, or the trigger is past its dead zone. */
	bool IsActive(ESKKBPadKey PadKey) const;

	void Reset();

private:
	static constexpr int32 KeyCount = 7;

	bool bHeld[KeyCount] = {};
	FVector2D LeftRaw = FVector2D::ZeroVector;
	FVector2D RightRaw = FVector2D::ZeroVector;
	float TriggerAxis = 0.f;
};

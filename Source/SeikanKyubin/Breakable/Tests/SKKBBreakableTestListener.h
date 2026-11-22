#pragma once

#include "CoreMinimal.h"
#include "Breakable/SKKBBreakableComponent.h"
#include "SKKBBreakableTestListener.generated.h"

/**
 * Binds to a breakable's OnBroken and records every call with its payload: the component spec's listener. One object
 * per test, created with the breakable's owner as its outer so the engine keeps it alive.
 */
UCLASS()
class USKKBBreakableTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HandleBroken(USKKBBreakableComponent* Breakable, const FSKKBBreakContext& Context)
	{
		++BrokenCount;
		LastBreakable = Breakable;
		LastContext = Context;
	}

	/** Clears everything recorded so far. */
	void Clear()
	{
		BrokenCount = 0;
		LastBreakable = nullptr;
		LastContext = FSKKBBreakContext();
	}

	int32 BrokenCount = 0;
	USKKBBreakableComponent* LastBreakable = nullptr;
	FSKKBBreakContext LastContext;
};

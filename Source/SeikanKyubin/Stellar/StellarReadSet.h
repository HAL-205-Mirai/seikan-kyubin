#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

#if WITH_EDITOR
/** Editor-only: what a consumer of derived data read, and whether a changed object invalidates it. */
namespace StellarReadSet
{
	using FReadObjects = TArray<TWeakObjectPtr<const UObject>>;

	/** Adds Object unless it is null or already there. */
	SEIKANKYUBIN_API void AddIfValid(FReadObjects& ReadObjects, const UObject* Object);

	/**
	 * True when Changed is Read, lies inside Read, or lies in a class default object whose class is exactly Read.
	 * A Blueprint compile recreates the class default object, so a class is recorded instead of it.
	 */
	SEIKANKYUBIN_API bool IsAffectedBy(const UObject* Changed, const UObject* Read);

	SEIKANKYUBIN_API bool IsAffectedByAny(const UObject* Changed, const FReadObjects& ReadObjects);
}
#endif

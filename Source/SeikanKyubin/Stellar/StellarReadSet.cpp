#include "Stellar/StellarReadSet.h"

#if WITH_EDITOR

void StellarReadSet::AddIfValid(FReadObjects& ReadObjects, const UObject* Object)
{
	if (Object)
	{
		ReadObjects.AddUnique(Object);
	}
}

bool StellarReadSet::IsAffectedBy(const UObject* Changed, const UObject* Read)
{
	if (!Changed || !Read)
	{
		return false;
	}
	if (Changed == Read || Changed->IsIn(Read))
	{
		return true;
	}
	for (const UObject* Outer = Changed; Outer; Outer = Outer->GetOuter())
	{
		if (Outer->HasAnyFlags(RF_ClassDefaultObject))
		{
			return Outer->GetClass() == Read;
		}
	}
	return false;
}

bool StellarReadSet::IsAffectedByAny(const UObject* Changed, const FReadObjects& ReadObjects)
{
	return ReadObjects.ContainsByPredicate([Changed](const TWeakObjectPtr<const UObject>& Read) { return IsAffectedBy(Changed, Read.Get()); });
}

#endif

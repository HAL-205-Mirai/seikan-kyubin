#pragma once

#include "CoreMinimal.h"

namespace StellarIds
{
	SEIKANKYUBIN_API FName NextFreeId(const TCHAR* Prefix, const TSet<FName>& Existing);

	template <typename ElementType>
	void AssignMissing(TArray<ElementType>& Elements, FName ElementType::* IdMember, const TCHAR* Prefix)
	{
		TSet<FName> ReservedIds;
		for (const ElementType& Element : Elements)
		{
			ReservedIds.Add(Element.*IdMember);
		}

		// Reserve later entries too, so filling a gap never renames an existing identity.
		TSet<FName> SeenIds;
		for (ElementType& Element : Elements)
		{
			FName& Id = Element.*IdMember;
			if (Id.IsNone() || SeenIds.Contains(Id))
			{
				Id = NextFreeId(Prefix, ReservedIds);
				ReservedIds.Add(Id);
			}
			SeenIds.Add(Id);
		}
	}
}

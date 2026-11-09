#pragma once

#include "CoreMinimal.h"

namespace StellarIds
{
	SEIKANKYUBIN_API FName NextFreeId(const TCHAR* Prefix, const TSet<FName>& Existing);
}

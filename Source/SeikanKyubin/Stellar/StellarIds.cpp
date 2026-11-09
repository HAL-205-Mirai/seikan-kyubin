#include "Stellar/StellarIds.h"

FName StellarIds::NextFreeId(const TCHAR* Prefix, const TSet<FName>& Existing)
{
	for (int32 Index = 0; ; ++Index)
	{
		const FName Candidate(*FString::Printf(TEXT("%s-%d"), Prefix, Index));
		if (!Existing.Contains(Candidate))
		{
			return Candidate;
		}
	}
}

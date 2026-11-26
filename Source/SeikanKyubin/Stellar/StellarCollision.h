#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

namespace StellarCollision
{
	inline constexpr ECollisionChannel Channel = ECC_GameTraceChannel3;
	inline const FName ProfileName(TEXT("SKKBStellarBody"));
}

#include "Cargo/CargoSunLight.h"

#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "Stellar/Star.h"

void CargoSunLight::ApplySun(UPrimitiveComponent& Target, const FVector& LitLocation)
{
	FVector WeightedPosition = FVector::ZeroVector;
	double TotalWeight = 0.0;
	// ponytail: walks every star per call; a world-level star list if cargo components grow into the hundreds.
	for (TActorIterator<AStar> Star(Target.GetWorld()); Star; ++Star)
	{
		const double Weight = FLinearColor(Star->GetIlluminanceAt(LitLocation)).GetLuminance();
		WeightedPosition += Star->GetActorLocation() * Weight;
		TotalWeight += Weight;
	}
	const bool bHasSun = TotalWeight > UE_SMALL_NUMBER;
	Target.SetCustomPrimitiveDataVector3(PositionIndex, bHasSun ? WeightedPosition / TotalWeight : FVector::ZeroVector);
	Target.SetCustomPrimitiveDataFloat(HasSunIndex, bHasSun ? 1.f : 0.f);
}

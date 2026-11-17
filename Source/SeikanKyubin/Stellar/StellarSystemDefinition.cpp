#include "Stellar/StellarSystemDefinition.h"

#include "Misc/DataValidation.h"
#include "Stellar/Planet.h"
#include "Stellar/StellarIds.h"
#include "Stellar/StellarOrbitMath.h"
#include "UObject/UnrealType.h"

void UStellarSystemDefinition::AssignMissingIds()
{
	StellarIds::AssignMissing(Stars, &FStarDefinition::StarId, TEXT("star"));
	StellarIds::AssignMissing(Orbits, &FOrbitDefinition::OrbitId, TEXT("orbit"));
	StellarIds::AssignMissing(Planets, &FPlanetDefinition::PlanetId, TEXT("planet"));

	if (!Orbits.IsEmpty())
	{
		for (FPlanetDefinition& Planet : Planets)
		{
			if (Planet.OrbitId.IsNone())
			{
				Planet.OrbitId = Orbits[0].OrbitId;
			}
		}
	}
}

void UStellarSystemDefinition::RefreshDerivedPeriods()
{
	// Same clamp as the runtime, so a negative TimeScale reads as Stopped.
	const double EffectiveTimeScale = FMath::Max(TimeScale, 0.f);
	for (FPlanetDefinition& Planet : Planets)
	{
		Planet.OrbitPeriod = StellarOrbitMath::FormatPeriod(StellarOrbitMath::PeriodSeconds(Planet.OrbitalSpeedDegS, EffectiveTimeScale));
		Planet.SpinPeriod = StellarOrbitMath::FormatPeriod(StellarOrbitMath::PeriodSeconds(Planet.SpinSpeedDegS, EffectiveTimeScale));
	}
}

void UStellarSystemDefinition::PostLoad()
{
	Super::PostLoad();
	RefreshDerivedPeriods();
}

TArray<FPropertyTextFName> UStellarSystemDefinition::GetOrbitIdOptions() const
{
	TArray<FPropertyTextFName> Options;
	Options.Reserve(Orbits.Num());
	for (const FOrbitDefinition& Orbit : Orbits)
	{
		FPropertyTextFName& Option = Options.AddDefaulted_GetRef();
		Option.ValueString = Orbit.OrbitId;
		const FString Label = Orbit.Shape == EStellarOrbitShape::Ellipse
			? FString::Printf(TEXT("%s (Ellipse %g \u00d7 %g)"), *Orbit.OrbitId.ToString(), Orbit.SemiMajorAxis, Orbit.SemiMinorAxis)
			: FString::Printf(TEXT("%s (Circle %g)"), *Orbit.OrbitId.ToString(), Orbit.SemiMajorAxis);
		Option.DisplayName = FText::FromString(Label);
	}
	return Options;
}

TArray<FPropertyTextFName> UStellarSystemDefinition::GetVisualIdOptions() const
{
	TArray<const UPlanetVisualDefinition*> VisualDefinitions;
	for (const FPlanetDefinition& Planet : Planets)
	{
		const UClass* PlanetClass = Planet.PlanetClass.LoadSynchronous();
		const APlanet* Defaults = PlanetClass ? PlanetClass->GetDefaultObject<APlanet>() : nullptr;
		if (Defaults && Defaults->VisualDefinition)
		{
			VisualDefinitions.AddUnique(Defaults->VisualDefinition);
		}
	}
	TArray<FPropertyTextFName> Options;
	for (const UPlanetVisualDefinition* VisualDefinition : VisualDefinitions)
	{
		Options.Append(VisualDefinition->GetVisualIdOptions());
	}
	return Options;
}

#if WITH_EDITOR
void UStellarSystemDefinition::PostEditChangeChainProperty(FPropertyChangedChainEvent& Event)
{
	if (!(Event.ChangeType & EPropertyChangeType::Interactive))
	{
		AssignMissingIds();
		FStellarValidationResult Validation = StellarValidation::Validate(*this);
		Issues = MoveTemp(Validation.Issues);
		PotentialCollisions = MoveTemp(Validation.PotentialCollisions);
	}
	RefreshDerivedPeriods();
	Super::PostEditChangeChainProperty(Event);
}

EDataValidationResult UStellarSystemDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	const FStellarValidationResult Validation = StellarValidation::Validate(*this);
	for (const FStellarValidationIssue& Issue : Validation.Issues)
	{
		if (Issue.Severity == EStellarIssueSeverity::Error)
		{
			Context.AddError(FText::FromString(Issue.Message));
			Result = EDataValidationResult::Invalid;
		}
		else
		{
			Context.AddWarning(FText::FromString(Issue.Message));
		}
	}
	const auto PathName = [](const FName OrbitId) { return OrbitId.IsNone() ? FString(TEXT("star path")) : OrbitId.ToString(); };
	for (const FStellarPotentialCollision& Collision : Validation.PotentialCollisions)
	{
		Context.AddWarning(FText::FromString(FString::Printf(
			TEXT("[Body %s] may collide with %s (paths %s, %s): they can come within %.0f cm, threshold %.0f cm."),
			*Collision.BodyA.ToString(), *Collision.BodyB.ToString(), *PathName(Collision.OrbitIdA),
			*PathName(Collision.OrbitIdB), Collision.MinimumDistanceCm, Collision.CollisionThresholdCm)));
	}
	return Result;
}
#endif

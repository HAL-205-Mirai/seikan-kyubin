#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"

/**
 * The Niagara user-parameter helpers the speed-effects and tunnel-effects specs share. `Param` reads the value a
 * component's user parameter has been given, and `Exposes` checks that the system the code writes to names the
 * parameter at all: a name a system lacks does nothing, so a spec checks the names. The tunnel spec's flow-direction
 * vectors come back as FVector3f and are wrapped in FVector where it compares them with world vectors.
 */
namespace SKKBNiagaraTest
{
	/** The value a user parameter of Type has been given; Fallback when it has none. */
	template <typename T>
	inline T Param(const UNiagaraComponent* Component, const FNiagaraTypeDefinition& Type, const FName Name,
		const T& Fallback)
	{
		const uint8* Data = Component
			? Component->GetOverrideParameters().GetParameterData(FNiagaraVariable(Type, Name))
			: nullptr;
		return Data ? *reinterpret_cast<const T*>(Data) : Fallback;
	}

	inline int32 IntParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<int32>(Component, FNiagaraTypeDefinition::GetIntDef(), Name, -1);
	}

	inline float FloatParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<float>(Component, FNiagaraTypeDefinition::GetFloatDef(), Name, -1.f);
	}

	inline FVector3f VectorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FVector3f>(Component, FNiagaraTypeDefinition::GetVec3Def(), Name, FVector3f(-1.f));
	}

	inline FLinearColor ColorParam(const UNiagaraComponent* Component, const FName Name)
	{
		return Param<FLinearColor>(Component, FNiagaraTypeDefinition::GetColorDef(), Name,
			FLinearColor(-1.f, -1.f, -1.f, -1.f));
	}

	/** Does System expose a user parameter of this type and name? */
	inline bool Exposes(const UNiagaraSystem* System, const FNiagaraTypeDefinition& Type, const FName Name)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Name)) != INDEX_NONE;
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "StellarSystemSubsystem.generated.h"

/** Rebuilds the editor world's systems when a definition or visual definition they use is edited. */
UCLASS()
class SEIKANKYUBIN_API UStellarSystemSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
#if WITH_EDITOR
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	FDelegateHandle PropertyChangedHandle;
#endif
};

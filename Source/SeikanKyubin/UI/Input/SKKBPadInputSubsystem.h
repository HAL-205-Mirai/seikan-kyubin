#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "UI/Input/SKKBPadState.h"
#include "SKKBPadInputSubsystem.generated.h"

class IInputProcessor;

/** Keeps the live gamepad state on every screen, because Slate sees the pad whatever the game's input setup. */
UCLASS()
class SEIKANKYUBIN_API USKKBPadInputSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	const FSKKBPadState& GetState() const { return State; }

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void HandleApplicationActivationChanged(bool bIsActive);

	friend class FSKKBPadInputProcessor;

	FSKKBPadState State;
	TSharedPtr<IInputProcessor> InputProcessor;
	FDelegateHandle ActivationHandle;
};

#include "UI/Input/SKKBPadInputSubsystem.h"

#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "UObject/WeakObjectPtr.h"

/** Copies the pad's key and axis events into the subsystem's state and never consumes one. */
class FSKKBPadInputProcessor : public IInputProcessor
{
public:
	explicit FSKKBPadInputProcessor(USKKBPadInputSubsystem& InOwner)
		: Owner(&InOwner)
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
	}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (USKKBPadInputSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->State.ReportButton(InKeyEvent.GetKey(), true);
		}
		return false;
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (USKKBPadInputSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->State.ReportButton(InKeyEvent.GetKey(), false);
		}
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		if (USKKBPadInputSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->State.ReportAxis(InAnalogInputEvent.GetKey(), InAnalogInputEvent.GetAnalogValue());
		}
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("SKKBPadInput"); }

private:
	TWeakObjectPtr<USKKBPadInputSubsystem> Owner;
};

void USKKBPadInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// A headless server has no Slate application and no pad to read.
	if (!FSlateApplication::IsInitialized() || InputProcessor.IsValid())
	{
		return;
	}
	TSharedPtr<FSKKBPadInputProcessor> Processor = MakeShared<FSKKBPadInputProcessor>(*this);
	// PreGame runs before the Game bucket that ViewFlow's processor sits in, whichever registers first.
	if (FSlateApplication::Get().RegisterInputPreProcessor(Processor, EInputPreProcessorType::PreGame))
	{
		InputProcessor = Processor;
		ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(
			this, &USKKBPadInputSubsystem::HandleApplicationActivationChanged);
	}
}

void USKKBPadInputSubsystem::Deinitialize()
{
	if (FSlateApplication::IsInitialized())
	{
		if (InputProcessor.IsValid())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(InputProcessor);
		}
		FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
	}
	InputProcessor.Reset();
	ActivationHandle.Reset();
	Super::Deinitialize();
}

void USKKBPadInputSubsystem::HandleApplicationActivationChanged(bool bIsActive)
{
	if (!bIsActive)
	{
		State.Reset();
	}
}

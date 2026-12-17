#include "UI/Sound/SKKBUISoundProfile.h"

#include "Kismet/GameplayStatics.h"
#include "UI/Palette/ThemePaletteSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogSKKBUISound, Log, All);

USoundBase* FSKKBUISounds::Get(ESKKBUISound Event) const
{
	switch (Event)
	{
	case ESKKBUISound::FocusMove: return FocusMove;
	case ESKKBUISound::Confirm: return Confirm;
	case ESKKBUISound::Start: return Start;
	case ESKKBUISound::Back: return Back;
	case ESKKBUISound::ClickDisabled: return ClickDisabled;
	case ESKKBUISound::ClickInvalid: return ClickInvalid;
	case ESKKBUISound::ViewTransition: return ViewTransition;
	case ESKKBUISound::RecordStamp: return RecordStamp;
	case ESKKBUISound::PageTransition: return PageTransition;
	case ESKKBUISound::ScrollStep: return ScrollStep;
	case ESKKBUISound::ScrollBoundary: return ScrollBoundary;
	case ESKKBUISound::TabChange: return TabChange;
	case ESKKBUISound::ValueStep: return ValueStep;
	default: return nullptr;
	}
}

const USKKBUISoundProfile& USKKBUISoundProfile::Get()
{
	const USKKBUISoundProfile* Profile = GetDefault<UThemePaletteSettings>()->UISoundProfile.LoadSynchronous();
	return Profile ? *Profile : *GetDefault<USKKBUISoundProfile>();
}

FSKKBUISoundRequested& SKKBUISound::OnRequested()
{
	static FSKKBUISoundRequested Requested;
	return Requested;
}

void SKKBUISound::Play(const UObject* WorldContext, ESKKBUISound Event)
{
	OnRequested().Broadcast(Event);

	USoundBase* Sound = USKKBUISoundProfile::Get().Sounds.Get(Event);
	UE_LOG(LogSKKBUISound, Verbose, TEXT("%s: %s"), *UEnum::GetValueAsString(Event), *GetNameSafe(Sound));
	if (Sound && Event >= ESKKBUISound::PageTransition && Sound->IsLooping())
	{
		return;
	}
	if (Sound && WorldContext)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Sound);
	}
}

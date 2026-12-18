#include "UI/Sound/SKKBUISoundProfile.h"

#include "Kismet/GameplayStatics.h"
#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif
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

USoundBase* FSKKBUISounds::GetPlayable(ESKKBUISound Event) const
{
	USoundBase* Sound = Get(Event);
	return Sound && Sound->IsLooping() ? nullptr : Sound;
}

#if WITH_EDITOR
EDataValidationResult USKKBUISoundProfile::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	const UEnum* Events = StaticEnum<ESKKBUISound>();
	for (int32 Index = 0; Index < Events->NumEnums() - 1; ++Index)
	{
		const USoundBase* Sound = Sounds.Get(static_cast<ESKKBUISound>(Events->GetValueByIndex(Index)));
		if (Sound && Sound->IsLooping())
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("%s: a looping sound is in a UI slot; UI sounds are one-shots"),
				*Events->GetNameStringByIndex(Index))));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif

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

	USoundBase* Sound = USKKBUISoundProfile::Get().Sounds.GetPlayable(Event);
	UE_LOG(LogSKKBUISound, Verbose, TEXT("%s: %s"), *UEnum::GetValueAsString(Event), *GetNameSafe(Sound));
	if (Sound && WorldContext)
	{
		UGameplayStatics::PlaySound2D(WorldContext, Sound);
	}
}

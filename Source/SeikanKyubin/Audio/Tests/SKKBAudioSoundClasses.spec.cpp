#include "Misc/AutomationTest.h"
#include "Audio/SKKBBgmProfile.h"
#include "Audio/SKKBSfxProfile.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundWave.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UObject/UnrealType.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	void CollectFromValue(const FProperty* Property, const void* Value, TArray<const USoundBase*>& OutSounds);

	void CollectFromStruct(const UStruct* Struct, const void* Data, TArray<const USoundBase*>& OutSounds)
	{
		for (TFieldIterator<FProperty> It(Struct); It; ++It)
		{
			CollectFromValue(*It, It->ContainerPtrToValuePtr<void>(Data), OutSounds);
		}
	}

	/** Every sound in the slots of a profile: plain slots, nested structs and map values. */
	void CollectFromValue(const FProperty* Property, const void* Value, TArray<const USoundBase*>& OutSounds)
	{
		if (const FObjectProperty* ObjectProperty = CastField<FObjectProperty>(Property))
		{
			if (ObjectProperty->PropertyClass && ObjectProperty->PropertyClass->IsChildOf(USoundBase::StaticClass()))
			{
				if (const USoundBase* Sound = Cast<USoundBase>(ObjectProperty->GetObjectPropertyValue(Value)))
				{
					OutSounds.Add(Sound);
				}
			}
		}
		else if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
		{
			CollectFromStruct(StructProperty->Struct, Value, OutSounds);
		}
		else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
		{
			FScriptMapHelper Map(MapProperty, Value);
			for (FScriptMapHelper::FIterator It = Map.CreateIterator(); It; ++It)
			{
				CollectFromValue(MapProperty->ValueProp, Map.GetValuePtr(It), OutSounds);
			}
		}
	}

	template <typename ProfileType>
	TArray<const USoundBase*> SoundsOf(const ProfileType& Profile)
	{
		TArray<const USoundBase*> Sounds;
		CollectFromStruct(ProfileType::StaticClass(), &Profile, Sounds);
		return Sounds;
	}
}

BEGIN_DEFINE_SPEC(FSKKBAudioSoundClassesSpec, "SKKB.Audio.SoundClasses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	void ExpectClass(const TArray<const USoundBase*>& Sounds, const USoundClass* Expected, const TCHAR* Owner)
	{
		for (const USoundBase* Sound : Sounds)
		{
			TestTrue(*FString::Printf(TEXT("%s: %s has the sound class"), Owner, *GetNameSafe(Sound)), Sound->GetSoundClass() == Expected);
		}
	}

	void ExpectPlayWhenSilent(const TArray<const USoundBase*>& Sounds, bool bAllWaves, const TCHAR* Owner)
	{
		for (const USoundBase* Sound : Sounds)
		{
			const USoundWave* Wave = Cast<USoundWave>(Sound);
			if (Wave && (bAllWaves || Wave->bLooping))
			{
				TestTrue(*FString::Printf(TEXT("%s: %s plays when silent"), Owner, *GetNameSafe(Wave)), Wave->VirtualizationMode == EVirtualizationMode::PlayWhenSilent);
			}
		}
	}

END_DEFINE_SPEC(FSKKBAudioSoundClassesSpec)

void FSKKBAudioSoundClassesSpec::Define()
{
	It("gives every music sound the BGM class and every effect and UI sound the SFX class", [this]()
	{
		const USKKBBgmProfile& Bgm = USKKBBgmProfile::Get();
		const USKKBSfxProfile& Sfx = USKKBSfxProfile::Get();
		TestNotNull(TEXT("the BGM profile's sound class"), Bgm.SoundClass.Get());
		TestNotNull(TEXT("the SFX profile's sound class"), Sfx.SoundClass.Get());
		ExpectClass(SoundsOf(Bgm), Bgm.SoundClass, TEXT("BGM profile"));
		ExpectClass(SoundsOf(Sfx), Sfx.SoundClass, TEXT("SFX profile"));
		ExpectClass(SoundsOf(USKKBUISoundProfile::Get()), Sfx.SoundClass, TEXT("UI sound profile"));
	});

	It("lets a looping wave and every music wave play when silent, so a loop at volume 0 comes back", [this]()
	{
		ExpectPlayWhenSilent(SoundsOf(USKKBBgmProfile::Get()), true, TEXT("BGM profile"));
		ExpectPlayWhenSilent(SoundsOf(USKKBSfxProfile::Get()), false, TEXT("SFX profile"));
		ExpectPlayWhenSilent(SoundsOf(USKKBUISoundProfile::Get()), false, TEXT("UI sound profile"));
	});
}

#endif

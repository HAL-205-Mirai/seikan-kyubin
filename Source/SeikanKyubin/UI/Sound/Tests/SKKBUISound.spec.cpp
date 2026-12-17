#include "Misc/AutomationTest.h"

#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "UI/Sound/SKKBUISoundProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBUISoundSpec, "SKKB.UISound",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBUISoundSpec)

void FSKKBUISoundSpec::Define()
{
	Describe("slots", [this]()
	{
		It("has one slot for every event", [this]()
		{
			TestEqual(TEXT("event count"), StaticEnum<ESKKBUISound>()->NumEnums() - 1, 8);
		});

		It("maps every event to its own field", [this]()
		{
			FSKKBUISounds Sounds;
			USoundBase* FocusMove = NewObject<USoundWave>();
			USoundBase* Confirm = NewObject<USoundWave>();
			USoundBase* Start = NewObject<USoundWave>();
			USoundBase* Back = NewObject<USoundWave>();
			USoundBase* ClickDisabled = NewObject<USoundWave>();
			USoundBase* ClickInvalid = NewObject<USoundWave>();
			USoundBase* ViewTransition = NewObject<USoundWave>();
			Sounds.FocusMove = FocusMove;
			Sounds.Confirm = Confirm;
			Sounds.Start = Start;
			Sounds.Back = Back;
			Sounds.ClickDisabled = ClickDisabled;
			Sounds.ClickInvalid = ClickInvalid;
			Sounds.ViewTransition = ViewTransition;
			USoundBase* RecordStamp = NewObject<USoundWave>();
			Sounds.RecordStamp = RecordStamp;
			TestTrue(TEXT("record stamp"), Sounds.Get(ESKKBUISound::RecordStamp) == RecordStamp);

			TestTrue(TEXT("focus move"), Sounds.Get(ESKKBUISound::FocusMove) == FocusMove);
			TestTrue(TEXT("confirm"), Sounds.Get(ESKKBUISound::Confirm) == Confirm);
			TestTrue(TEXT("start"), Sounds.Get(ESKKBUISound::Start) == Start);
			TestTrue(TEXT("back"), Sounds.Get(ESKKBUISound::Back) == Back);
			TestTrue(TEXT("click disabled"), Sounds.Get(ESKKBUISound::ClickDisabled) == ClickDisabled);
			TestTrue(TEXT("click invalid"), Sounds.Get(ESKKBUISound::ClickInvalid) == ClickInvalid);
			TestTrue(TEXT("view transition"), Sounds.Get(ESKKBUISound::ViewTransition) == ViewTransition);
		});

		It("is empty for every event by default", [this]()
		{
			const FSKKBUISounds Sounds;
			for (int32 Index = 0; Index < StaticEnum<ESKKBUISound>()->NumEnums() - 1; ++Index)
			{
				TestNull(*FString::Printf(TEXT("event %d"), Index), Sounds.Get(static_cast<ESKKBUISound>(Index)));
			}
		});
	});

	Describe("play", [this]()
	{
		It("announces the request once, without a world and without a sound", [this]()
		{
			TArray<ESKKBUISound> Requested;
			const FDelegateHandle Handle = SKKBUISound::OnRequested().AddLambda([&Requested](ESKKBUISound Event)
			{
				Requested.Add(Event);
			});
			SKKBUISound::Play(nullptr, ESKKBUISound::Back);
			SKKBUISound::OnRequested().Remove(Handle);

			TestEqual(TEXT("request count"), Requested.Num(), 1);
			if (Requested.Num() == 1)
			{
				TestTrue(TEXT("event"), Requested[0] == ESKKBUISound::Back);
			}
		});
	});
}

#endif

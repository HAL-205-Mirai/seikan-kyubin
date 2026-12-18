#include "Misc/AutomationTest.h"

#include "Audio/SKKBSfxProfile.h"
#include "Misc/DataValidation.h"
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
			TestEqual(TEXT("event count"), StaticEnum<ESKKBUISound>()->NumEnums() - 1, 13);
			TestEqual(TEXT("legacy ordinal"), static_cast<int32>(ESKKBUISound::RecordStamp), 7);
			const USKKBSfxProfile* Profile = GetDefault<USKKBSfxProfile>();
			TestTrue(TEXT("DriftChargeStart"), Profile->Ship.DriftChargeStart.Sound == nullptr);
			TestTrue(TEXT("DriftChargeLoop"), Profile->Ship.DriftChargeLoop.Sound == nullptr);
			TestTrue(TEXT("DriftChargeLevelUp"), Profile->Ship.DriftChargeLevelUp.Sound == nullptr);
			TestTrue(TEXT("DriftChargeMax"), Profile->Ship.DriftChargeMax.Sound == nullptr);
			TestTrue(TEXT("DriftChargeEnd"), Profile->Ship.DriftChargeEnd.Sound == nullptr);
			TestTrue(TEXT("FoodSpill"), Profile->Cargo.FoodSpill.Sound == nullptr);
			TestTrue(TEXT("FoodLeakLoop"), Profile->Cargo.FoodLeakLoop.Sound == nullptr);
			TestTrue(TEXT("FrozenFrostLoop"), Profile->Cargo.FrozenFrostLoop.Sound == nullptr);
			TestTrue(TEXT("ExpressExpired"), Profile->Cargo.ExpressExpired.Sound == nullptr);
			TestTrue(TEXT("BubbleForm"), Profile->GateShot.BubbleForm.Sound == nullptr);
			TestTrue(TEXT("BubblePop"), Profile->GateShot.BubblePop.Sound == nullptr);
			TestTrue(TEXT("Capture"), Profile->GateShot.Capture.Sound == nullptr);
			TestTrue(TEXT("Impact"), Profile->GateShot.Impact.Sound == nullptr);
		});

		It("plays no looping wave in any slot", [this]()
		{
			FSKKBUISounds Sounds;
			USoundWave* Looping = NewObject<USoundWave>();
			Looping->bLooping = true;
			Sounds.Confirm = Looping;
			Sounds.RecordStamp = Looping;
			Sounds.TabChange = Looping;
			TestNull(TEXT("legacy slot"), Sounds.GetPlayable(ESKKBUISound::Confirm));
			TestNull(TEXT("record stamp"), Sounds.GetPlayable(ESKKBUISound::RecordStamp));
			TestNull(TEXT("new slot"), Sounds.GetPlayable(ESKKBUISound::TabChange));
			USoundWave* OneShot = NewObject<USoundWave>();
			Sounds.Confirm = OneShot;
			TestTrue(TEXT("one-shot"), Sounds.GetPlayable(ESKKBUISound::Confirm) == OneShot);
		});

#if WITH_EDITOR
		It("names a looping wave in any slot as invalid data", [this]()
		{
			USKKBUISoundProfile* Profile = NewObject<USKKBUISoundProfile>(GetTransientPackage());
			FDataValidationContext Empty;
			TestEqual(TEXT("empty"), static_cast<int32>(Profile->IsDataValid(Empty)), static_cast<int32>(EDataValidationResult::Valid));
			USoundWave* Looping = NewObject<USoundWave>();
			Looping->bLooping = true;
			Profile->Sounds.Confirm = Looping;
			FDataValidationContext Context;
			TestEqual(TEXT("invalid"), static_cast<int32>(Profile->IsDataValid(Context)), static_cast<int32>(EDataValidationResult::Invalid));
			FString Messages;
			for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
			{
				Messages += Issue.Message.ToString();
			}
			TestTrue(TEXT("slot named"), Messages.Contains(TEXT("Confirm")));
		});
#endif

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
			Sounds.PageTransition = NewObject<USoundWave>();
			TestTrue(TEXT("PageTransition"), Sounds.Get(ESKKBUISound::PageTransition) == Sounds.PageTransition);
			Sounds.ScrollStep = NewObject<USoundWave>();
			TestTrue(TEXT("ScrollStep"), Sounds.Get(ESKKBUISound::ScrollStep) == Sounds.ScrollStep);
			Sounds.ScrollBoundary = NewObject<USoundWave>();
			TestTrue(TEXT("ScrollBoundary"), Sounds.Get(ESKKBUISound::ScrollBoundary) == Sounds.ScrollBoundary);
			Sounds.TabChange = NewObject<USoundWave>();
			TestTrue(TEXT("TabChange"), Sounds.Get(ESKKBUISound::TabChange) == Sounds.TabChange);
			Sounds.ValueStep = NewObject<USoundWave>();
			TestTrue(TEXT("ValueStep"), Sounds.Get(ESKKBUISound::ValueStep) == Sounds.ValueStep);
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

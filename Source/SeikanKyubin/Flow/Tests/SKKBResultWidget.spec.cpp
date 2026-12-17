#include "Misc/AutomationTest.h"

#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"
#include "Flow/Tests/SKKBResultWidgetTestDouble.h"
#include "HAL/FileManager.h"
#include "Record/SKKBRecordSubsystem.h"
#include "Record/Tests/SKKBRecordFakeTransport.h"
#include "UI/Button/SKKBButtonWidget.h"
#include "UI/Motion/Tests/SKKBMotionProfileTestGuard.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Palette/ThemePaletteSettings.h"
#include "UI/Sound/SKKBUISoundProfile.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace SKKBResultWidgetTest
{
	USKKBResultWidgetTestDouble* MakeResult()
	{
		USKKBResultWidgetTestDouble* Result = NewObject<USKKBResultWidgetTestDouble>(GetTransientPackage());
		Result->Assemble();
		return Result;
	}

	UTextBlock* TimeText(USKKBResultWidgetTestDouble& Result)
	{
		return static_cast<USKKBResultCardWidgetTestDouble*>(Result.Card.Get())->Txt_TimeValue;
	}

	/** The pending text of the card: U+2026 written as an escape, as in the source. */
	FString PendingText()
	{
		return TEXT("SENDING\u2026");
	}

	/** The server's answer to a score POST that makes Code the play code. */
	FSKKBHttpResult OnlineAnswer(const TCHAR* Code)
	{
		return FSKKBRecordFakeTransport::Json(201, FString::Printf(TEXT(R"({"player_id":"%s","rank":2,"total":3})"), Code));
	}

	void SetReveal(USKKBResultWidgetTestDouble* Result, float Progress)
	{
		IViewFlowRevealable::Execute_SetFlowReveal(Result, Progress, false);
	}
}

BEGIN_DEFINE_SPEC(FSKKBResultWidgetSpec, "SKKB.Result",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	TUniquePtr<FSKKBMotionProfileTestGuard> MotionGuard;

	// The test-owned record subsystem: a fake transport, no probes, no retries, and a queue directory only when a test
	// needs a venue code (an offline fallback).
	TStrongObjectPtr<UGameInstance> RecordGameInstance;
	TObjectPtr<USKKBRecordSubsystem> RecordSubsystem = nullptr;
	TSharedPtr<FSKKBRecordFakeTransport> RecordHttp;
	FString RecordQueueDir;

	void StartRecord(bool bWithQueue)
	{
		RecordGameInstance.Reset(NewObject<UGameInstance>());
		RecordSubsystem = NewObject<USKKBRecordSubsystem>(RecordGameInstance.Get());
		RecordHttp = MakeShared<FSKKBRecordFakeTransport>();

		FSKKBRecordStartup Startup;
		Startup.bEnabled = true;
		Startup.Config.Endpoint.Environment = ESKKBRecordEnvironment::Dev;
		Startup.Config.Endpoint.BaseUrl = TEXT("https://dev.invalid");
		Startup.Config.Endpoint.CardUrlTemplate = TEXT("https://cards.invalid/m/{PLAY_CODE}?src=venue");
		Startup.Config.Secrets.ClientId = TEXT("dummy-id");
		Startup.Config.Secrets.ClientSecret = TEXT("dummy-secret");
		Startup.Config.ProbeIntervalS = 0.f;
		Startup.Config.SubmitRetries = 0;
		Startup.Config.MachinePrefix = TEXT('Y');
		if (bWithQueue)
		{
			RecordQueueDir = FPaths::Combine(FPaths::AutomationTransientDir(), FGuid::NewGuid().ToString());
			IFileManager::Get().MakeDirectory(*RecordQueueDir, true);
			Startup.Config.QueueRoot = RecordQueueDir;
		}
		const TSharedPtr<FSKKBRecordFakeTransport> Http = RecordHttp;
		RecordSubsystem->StartForTest(Startup, [Http]() -> TSharedRef<ISKKBRecordTransport> { return Http.ToSharedRef(); });
	}

	void StopRecord()
	{
		if (RecordSubsystem)
		{
			RecordSubsystem->Deinitialize();
		}
		RecordSubsystem = nullptr;
		RecordHttp.Reset();
		RecordGameInstance.Reset();
		if (!RecordQueueDir.IsEmpty())
		{
			IFileManager::Get().DeleteDirectory(*RecordQueueDir, false, true);
			RecordQueueDir.Reset();
		}
	}

	/** A result view that reads the test subsystem. */
	USKKBResultWidgetTestDouble* MakeResultWithRecord()
	{
		USKKBResultWidgetTestDouble* Result = SKKBResultWidgetTest::MakeResult();
		Result->RecordForTest = RecordSubsystem;
		return Result;
	}

	/** Completes request Index of the fake server as an online answer with this play code. */
	void CompleteOnline(int32 Index, const TCHAR* Code)
	{
		RecordHttp->Complete(Index, SKKBResultWidgetTest::OnlineAnswer(Code));
	}

	void ExpectCardCode(USKKBResultWidgetTestDouble& Result, const FString& Expected)
	{
		TestEqualSensitive(TEXT("code text"), Result.CardDouble()->Txt_CodeValue->GetText().ToString(), Expected);
	}

	/** The card shows a QR of the subsystem's last record's own card URL, as visible as the designer made the image. */
	void ExpectCardQrOfLastRecord(USKKBResultWidgetTestDouble& Result)
	{
		const FSKKBPlayRecord Last = RecordSubsystem->GetLastPlayRecord();
		ExpectCardQrOfUrl(Result, Last.CardUrl);
	}

	/** The card shows a QR of exactly this URL, as visible as the designer made the image. The URL is written out in the test. */
	void ExpectCardQrOfUrl(USKKBResultWidgetTestDouble& Result, const FString& Url)
	{
		TArray<FColor> Expected;
		TArray<FColor> Actual;
		if (TestTrue(TEXT("the url encodes"), USKKBResultCardWidgetTestDouble::ExpectedQrPixels(Url, Expected))
			&& TestTrue(TEXT("pixels can be read back"), Result.CardDouble()->ReadQrPixels(Actual)))
		{
			TestTrue(TEXT("the QR is that url's"), Actual == Expected);
		}
		TestEqual(TEXT("qr visibility is the designer's"), int32(Result.CardDouble()->Img_Qr->GetVisibility()), int32(USKKBResultCardWidgetTestDouble::QrDesignVisibility()));
	}

	void ExpectCardQrHidden(USKKBResultWidgetTestDouble& Result)
	{
		TestEqual(TEXT("qr is hidden"), int32(Result.CardDouble()->Img_Qr->GetVisibility()), int32(ESlateVisibility::Hidden));
		TestNull(TEXT("qr holds no texture"), Result.CardDouble()->QrTexture());
	}
END_DEFINE_SPEC(FSKKBResultWidgetSpec)

void FSKKBResultWidgetSpec::Define()
{
	using namespace SKKBResultWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
		MotionGuard = MakeUnique<FSKKBMotionProfileTestGuard>();
	});

	AfterEach([this]()
	{
		StopRecord();
		MotionGuard.Reset();
		ProfileGuard.Reset();
	});

	It("focuses the hit button of the action by default", [this]()
	{
		USKKBResultWidgetTestDouble* Result = MakeResult();
		UWidget* Focus = IViewFlowRevealable::Execute_GetFlowDefaultFocus(Result);
		TestNotNull(TEXT("not none"), Focus);
		TestTrue(TEXT("the action's hit button"), Focus == Result->Btn_Action->GetHit());
	});

	It("sends the action to main by default", [this]()
	{
		USKKBResultWidgetTestDouble* Result = MakeResult();
		TestEqual(TEXT("action view"), Result->ActionView, FName(TEXT("main")));
	});

	It("binds the click of the action at construct", [this]()
	{
		USKKBResultWidgetTestDouble* Result = MakeResult();
		Result->RunConstruct();
		TestTrue(TEXT("bound"), Result->ActionClickIsBound());
	});

	Describe("reveal", [this]()
	{
		It("fades the header, the sticker, the action and the card together", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			const TArray<UWidget*> Contents = Result->RevealContents();
			TestEqual(TEXT("count"), Contents.Num(), 4);
			TestTrue(TEXT("header"), Contents.Contains(Result->HeaderContent));
			TestTrue(TEXT("sticker"), Contents.Contains(Result->StickerContent));
			TestTrue(TEXT("action"), Contents.Contains(Result->ActionContent));
			TestTrue(TEXT("card"), Contents.Contains(Result->CardContent));
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.5f, false);
			for (const UWidget* Content : Contents)
			{
				TestEqual(TEXT("opacity"), Content->GetRenderOpacity(), 0.875f, 1e-4f);
			}
		});

		It("stamps the card once when the reveal starts from 0", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			UTextBlock* Time = TimeText(*Result);
			Time->SetText(FText::FromString(TEXT("placeholder")));

			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.3f, false);
			TestTrue(TEXT("stamped at the start"), Time->GetText().ToString().EndsWith(TEXT(" JST")));

			Time->SetText(FText::FromString(TEXT("placeholder")));
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.6f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 1.f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.4f, false);
			TestEqual(TEXT("not stamped again"), Time->GetText().ToString(), FString(TEXT("placeholder")));
		});

		It("stamps again when the reveal returns to 0 and starts anew", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			UTextBlock* Time = TimeText(*Result);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.5f, false);
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.f, false);
			Time->SetText(FText::FromString(TEXT("placeholder")));
			IViewFlowRevealable::Execute_SetFlowReveal(Result, 0.2f, false);
			TestTrue(TEXT("stamped"), Time->GetText().ToString().EndsWith(TEXT(" JST")));
		});
	});

	Describe("play record", [this]()
	{
		It("plays one stamp on reveal or late success and none on failure", [this]()
		{
			TGuardValue<TSoftObjectPtr<USKKBUISoundProfile>> SilentProfile(
				GetMutableDefault<UThemePaletteSettings>()->UISoundProfile, TSoftObjectPtr<USKKBUISoundProfile>());
			int32 Stamps = 0;
			const auto Handle = SKKBUISound::OnRequested().AddLambda([&Stamps](ESKKBUISound Event)
			{
				Stamps += Event == ESKKBUISound::RecordStamp;
			});
			StartRecord(true);
			RecordSubsystem->SubmitScore(10, 1);
			CompleteOnline(0, TEXT("7Q3R4G"));
			auto* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			TestEqual(TEXT("still revealing"), Stamps, 0);
			SetReveal(Result, 1.f);
			SetReveal(Result, 1.f);
			TestEqual(TEXT("once on reveal"), Stamps, 1);

			SetReveal(Result, 0.f);
			RecordSubsystem->ClearLastPlayRecord();
			RecordSubsystem->SubmitScore(20, 2);
			SetReveal(Result, 1.f);
			TestEqual(TEXT("pending"), Stamps, 1);
			CompleteOnline(1, TEXT("K4M9P2"));
			TestEqual(TEXT("late success"), Stamps, 2);

			SetReveal(Result, 0.f);
			RecordSubsystem->ClearLastPlayRecord();
			RecordSubsystem->SubmitScore(30, 3);
			SetReveal(Result, 1.f);
			RecordHttp->Complete(2, FSKKBRecordFakeTransport::NoConnection());
			TestTrue(TEXT("offline"), RecordSubsystem->GetLastPlayRecord().Status == ESKKBPlayRecordStatus::Offline);
			TestEqual(TEXT("offline success"), Stamps, 3);

			SetReveal(Result, 0.f);
			RecordSubsystem->ClearLastPlayRecord();
			RecordSubsystem->BeginPendingRecord();
			SetReveal(Result, 1.f);
			AddExpectedErrorPlain(TEXT("Rejecting negative score"), EAutomationExpectedErrorFlags::Contains, 1);
			RecordSubsystem->SubmitScore(-1, 3);
			TestTrue(TEXT("rejected"), RecordSubsystem->GetLastPlayRecord().Status == ESKKBPlayRecordStatus::Failed);
			TestEqual(TEXT("failed"), Stamps, 3);
			SKKBUISound::OnRequested().Remove(Handle);
		});

		It("shows the code and the QR of a final record at the first reveal, and listens to nothing", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			CompleteOnline(0, TEXT("7Q3R4G"));
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, TEXT("7Q3R4G"));
			ExpectCardQrOfLastRecord(*Result);
			TestFalse(TEXT("no listener"), Result->IsListeningTo(RecordSubsystem));
		});

		It("shows the pending text while sending, then the code and the QR of an online answer", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, PendingText());
			ExpectCardQrHidden(*Result);
			TestTrue(TEXT("listening while pending"), Result->IsListeningTo(RecordSubsystem));

			CompleteOnline(0, TEXT("7Q3R4G"));
			ExpectCardCode(*Result, TEXT("7Q3R4G"));
			ExpectCardQrOfLastRecord(*Result);
			ExpectCardQrOfUrl(*Result, TEXT("https://cards.invalid/m/7Q3R4G?src=venue"));
			TestFalse(TEXT("listener removed on completion"), Result->IsListeningTo(RecordSubsystem));
		});

		It("hides the code and the QR when the pending record falls back to offline", [this]()
		{
			StartRecord(true);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, PendingText());

			RecordHttp->Complete(0, FSKKBRecordFakeTransport::NoConnection());
			const FSKKBPlayRecord Last = RecordSubsystem->GetLastPlayRecord();
			TestTrue(TEXT("the record is offline"), Last.Status == ESKKBPlayRecordStatus::Offline);
			TestTrue(TEXT("with a venue code"), Last.PlayCode.StartsWith(TEXT("Y")));
			ExpectCardCode(*Result, FString());
			ExpectCardQrHidden(*Result);
			TestFalse(TEXT("listener removed on completion"), Result->IsListeningTo(RecordSubsystem));
		});

		It("never shows the previous round's code or QR, and shows the next round's own", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			CompleteOnline(0, TEXT("7Q3R4G"));
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, TEXT("7Q3R4G"));
			ExpectCardQrOfLastRecord(*Result);
			TArray<FColor> PixelsA;
			TestTrue(TEXT("pixels of round A"), Result->CardDouble()->ReadQrPixels(PixelsA));

			SetReveal(Result, 0.f);
			RecordSubsystem->ClearLastPlayRecord();
			RecordSubsystem->BeginPendingRecord();
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, PendingText());
			ExpectCardQrHidden(*Result);
			TestTrue(TEXT("listening to round B"), Result->IsListeningTo(RecordSubsystem));

			RecordSubsystem->SubmitScore(20, 2);
			CompleteOnline(1, TEXT("K4M9P2"));
			ExpectCardCode(*Result, TEXT("K4M9P2"));
			ExpectCardQrOfLastRecord(*Result);
			TArray<FColor> PixelsB;
			TestTrue(TEXT("pixels of round B"), Result->CardDouble()->ReadQrPixels(PixelsB));
			TestTrue(TEXT("round B's QR is not round A's"), PixelsA != PixelsB);
			TestFalse(TEXT("listener removed on completion"), Result->IsListeningTo(RecordSubsystem));
		});

		It("shows the next round's final record at once, not the previous one", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			CompleteOnline(0, TEXT("7Q3R4G"));
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			SetReveal(Result, 0.f);

			RecordSubsystem->SubmitScore(20, 2);
			CompleteOnline(1, TEXT("K4M9P2"));
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, TEXT("K4M9P2"));
			ExpectCardQrOfLastRecord(*Result);
		});

		It("stops listening when the reveal returns to 0, and a late completion does no harm", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			TestTrue(TEXT("listening"), Result->IsListeningTo(RecordSubsystem));
			SetReveal(Result, 0.f);
			TestFalse(TEXT("listener removed"), Result->IsListeningTo(RecordSubsystem));

			CompleteOnline(0, TEXT("7Q3R4G"));
			ExpectCardCode(*Result, PendingText());

			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, TEXT("7Q3R4G"));
			ExpectCardQrOfLastRecord(*Result);
			TestFalse(TEXT("a final record needs no listener"), Result->IsListeningTo(RecordSubsystem));
		});

		It("keeps one listener when the reveal starts again while the record is still pending", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			SetReveal(Result, 0.f);
			SetReveal(Result, 0.3f);
			TestTrue(TEXT("listening"), Result->IsListeningTo(RecordSubsystem));
			CompleteOnline(0, TEXT("7Q3R4G"));
			TestFalse(TEXT("no second listener is left"), Result->IsListeningTo(RecordSubsystem));
			ExpectCardCode(*Result, TEXT("7Q3R4G"));
		});

		It("shows no code on the next frame when the record is cleared while pending, and stops listening", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, PendingText());

			RecordSubsystem->ClearLastPlayRecord();
			ExpectCardCode(*Result, PendingText());
			SetReveal(Result, 0.6f);
			ExpectCardCode(*Result, FString());
			ExpectCardQrHidden(*Result);
			TestFalse(TEXT("listener removed"), Result->IsListeningTo(RecordSubsystem));

			CompleteOnline(0, TEXT("7Q3R4G"));
			SetReveal(Result, 1.f);
			ExpectCardCode(*Result, FString());
		});

		It("shows no code at a full reveal that repeats exactly 1.0 when the record is cleared while pending", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			SetReveal(Result, 0.6f);
			SetReveal(Result, 1.f);
			SetReveal(Result, 1.f);
			ExpectCardCode(*Result, PendingText());
			ExpectCardQrHidden(*Result);
			TestTrue(TEXT("still listening to the pending record"), Result->IsListeningTo(RecordSubsystem));

			RecordSubsystem->ClearLastPlayRecord();
			ExpectCardCode(*Result, PendingText());
			SetReveal(Result, 1.f);
			ExpectCardCode(*Result, FString());
			ExpectCardQrHidden(*Result);
			TestNull(TEXT("the QR brush holds no resource"), Result->CardDouble()->Img_Qr->GetBrush().GetResourceObject());
			TestFalse(TEXT("listener removed"), Result->IsListeningTo(RecordSubsystem));
		});

		It("removes the listener at destruct, and a later completion does no harm", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			TestTrue(TEXT("listening"), Result->IsListeningTo(RecordSubsystem));
			Result->RunDestruct();
			TestFalse(TEXT("listener removed"), Result->IsListeningTo(RecordSubsystem));

			CompleteOnline(0, TEXT("7Q3R4G"));
			ExpectCardCode(*Result, PendingText());
			TestTrue(TEXT("the record itself is final"), RecordSubsystem->GetLastPlayRecord().Status == ESKKBPlayRecordStatus::Online);
		});

		It("does not stamp the record again at a steady reveal", [this]()
		{
			StartRecord(false);
			RecordSubsystem->SubmitScore(10, 1);
			CompleteOnline(0, TEXT("7Q3R4G"));
			USKKBResultWidgetTestDouble* Result = MakeResultWithRecord();
			SetReveal(Result, 0.3f);
			Result->CardDouble()->Txt_CodeValue->SetText(FText::FromString(TEXT("placeholder")));
			SetReveal(Result, 0.6f);
			SetReveal(Result, 1.f);
			SetReveal(Result, 1.f);
			SetReveal(Result, 0.4f);
			ExpectCardCode(*Result, TEXT("placeholder"));
		});

		It("shows no code and listens to nothing without a record subsystem", [this]()
		{
			USKKBResultWidgetTestDouble* Result = MakeResult();
			Result->CardDouble()->Txt_CodeValue->SetText(FText::FromString(TEXT("placeholder")));
			SetReveal(Result, 0.3f);
			ExpectCardCode(*Result, FString());
			ExpectCardQrHidden(*Result);
			SetReveal(Result, 0.6f);
			SetReveal(Result, 0.f);
			Result->RunDestruct();
			TestTrue(TEXT("no crash"), true);
		});
	});
}

#endif

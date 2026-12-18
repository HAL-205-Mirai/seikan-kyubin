#include "Misc/AutomationTest.h"

#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Flow/Tests/SKKBResultCardWidgetTestDouble.h"
#include "HAL/IConsoleManager.h"
#include "Misc/StringOutputDevice.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "UI/Palette/ThemePaletteAsset.h"
#include "UI/Style/Tests/SKKBStyleProfileTestGuard.h"

#if WITH_DEV_AUTOMATION_TESTS

#if WITH_EDITOR
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSKKBResultRankingTest, "SKKB.Result.Ranking",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSKKBResultRankingTest::RunTest(const FString& Parameters)
{
	UClass* CardClass = LoadClass<USKKBResultCardWidget>(nullptr, TEXT("/Game/Flow/UI/WBP_Result_Card.WBP_Result_Card_C"));
	if (!TestNotNull(TEXT("card class"), CardClass))
	{
		return false;
	}
	USKKBResultCardWidget* Card = NewObject<USKKBResultCardWidget>(GetTransientPackage(), CardClass);
	Card->Initialize();
	UHorizontalBox* Row = Cast<UHorizontalBox>(Card->GetWidgetFromName(TEXT("ScoreRow")));
	if (!TestNotNull(TEXT("score row"), Row))
	{
		return false;
	}
	TestEqual(TEXT("score and badge"), Row->GetChildrenCount(), 2);
	UUserWidget* Badge = Cast<UUserWidget>(Card->GetWidgetFromName(TEXT("RankingBadge")));
	UTextBlock* Label = Badge ? Cast<UTextBlock>(Badge->GetWidgetFromName(TEXT("Txt_Ranking"))) : nullptr;
	UTextBlock* Code = Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("Txt_CodeValue")));
	UImage* Qr = Cast<UImage>(Card->GetWidgetFromName(TEXT("Img_Qr")));
	if (!TestNotNull(TEXT("badge label"), Label) || !TestNotNull(TEXT("play code"), Code) || !TestNotNull(TEXT("QR"), Qr))
	{
		return false;
	}
	for (const float Seconds : { 60.f, 180.f, 300.f })
	{
		Card->StampRoundDuration(Seconds);
		Card->StampPreview(TEXT("7Q3R4G"), TEXT("https://example.org/7Q3R4G"), false);
		TestEqual(TEXT("ranking follows the round"), Label->GetText().ToString(), FString(Seconds == 180.f
			? TEXT("\u30e9\u30f3\u30ad\u30f3\u30b0\u5bfe\u8c61") : TEXT("\u30e9\u30f3\u30ad\u30f3\u30b0\u7121\u52b9")));
		TestEqual(TEXT("play code"), Code->GetText().ToString(), FString(TEXT("7Q3R4G")));
		TestNotNull(TEXT("QR texture"), Qr->GetBrush().GetResourceObject());
		Card->StampPlayRecord(FSKKBPlayRecord());
		TestNull(TEXT("previous QR cleared"), Qr->GetBrush().GetResourceObject());
	}
	return true;
}
#endif

namespace SKKBResultCardWidgetTest
{
	USKKBResultCardWidgetTestDouble* MakeCard()
	{
		USKKBResultCardWidgetTestDouble* Card = NewObject<USKKBResultCardWidgetTestDouble>(GetTransientPackage());
		Card->Assemble();
		return Card;
	}

	/** A card whose outer is the world, so a world-wide command finds it. */
	USKKBResultCardWidgetTestDouble* MakeCardIn(UWorld* World)
	{
		USKKBResultCardWidgetTestDouble* Card = NewObject<USKKBResultCardWidgetTestDouble>(World);
		Card->Assemble();
		return Card;
	}

	/** What the dev card URL template makes of a play code: 41 bytes, a version 3 QR code (29 modules, 37 pixels). */
	FString CardUrlFor(const TCHAR* Code)
	{
		return FString(TEXT("https://play-dev.seikan-kyubin.top/")) + Code;
	}

	FSKKBPlayRecord MakeRecord(ESKKBPlayRecordStatus Status, const TCHAR* Code = TEXT(""), const FString& Url = FString())
	{
		FSKKBPlayRecord Record;
		Record.Status = Status;
		Record.PlayCode = Code;
		Record.CardUrl = Url;
		return Record;
	}

	/** The text the card shows for the pending state: U+2026 written as an escape, as in the source. */
	FString PendingText()
	{
		return TEXT("SENDING\u2026");
	}
}

BEGIN_DEFINE_SPEC(FSKKBResultCardWidgetSpec, "SKKB.ResultCard",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TUniquePtr<FSKKBStyleProfileTestGuard> ProfileGuard;
	UWorld* PreviewWorld = nullptr;

	/** The card shows a QR of Url in the designer's size and visibility, and its pixels are the encoder's. */
	void ExpectQrShown(USKKBResultCardWidgetTestDouble& Card, const FString& Url)
	{
		UTexture2D* Texture = Card.QrTexture();
		if (!TestNotNull(TEXT("qr texture"), Texture))
		{
			return;
		}
		TArray<FColor> Expected;
		if (!TestTrue(TEXT("the url encodes"), USKKBResultCardWidgetTestDouble::ExpectedQrPixels(Url, Expected)))
		{
			return;
		}
		TArray<FColor> Actual;
		if (TestTrue(TEXT("pixels can be read back"), Card.ReadQrPixels(Actual)))
		{
			TestTrue(TEXT("the pixels are the url's QR code"), Actual == Expected);
		}
		const FSlateBrush& Brush = Card.Img_Qr->GetBrush();
		TestEqual(TEXT("visibility is the designer's"), int32(Card.Img_Qr->GetVisibility()), int32(USKKBResultCardWidgetTestDouble::QrDesignVisibility()));
		TestTrue(TEXT("image size is the designer's"), FVector2D(Brush.GetImageSize()).Equals(USKKBResultCardWidgetTestDouble::QrDesignSize()));
		TestEqual(TEXT("draws as an image"), int32(Brush.DrawAs), int32(ESlateBrushDrawType::Image));
		TestEqual(TEXT("no tiling"), int32(Brush.Tiling), int32(ESlateBrushTileType::NoTile));
		TestTrue(TEXT("no margin"), Brush.Margin.Left == 0.f && Brush.Margin.Top == 0.f && Brush.Margin.Right == 0.f && Brush.Margin.Bottom == 0.f);
	}

	/** The card shows no QR: the image is hidden and holds no texture. */
	void ExpectQrHidden(USKKBResultCardWidgetTestDouble& Card)
	{
		TestEqual(TEXT("qr is hidden"), int32(Card.Img_Qr->GetVisibility()), int32(ESlateVisibility::Hidden));
		TestNull(TEXT("qr holds no texture"), Card.QrTexture());
	}

	void ExpectCodeText(USKKBResultCardWidgetTestDouble& Card, const FString& Expected)
	{
		TestEqualSensitive(TEXT("code text"), Card.Txt_CodeValue->GetText().ToString(), Expected);
	}

	/** The whole code row is hidden in place, with no code and no QR left in it. */
	void ExpectCodeRowHidden(USKKBResultCardWidgetTestDouble& Card)
	{
		TestEqual(TEXT("code row is hidden"), int32(Card.CodeRow->GetVisibility()), int32(ESlateVisibility::Hidden));
		ExpectCodeText(Card, FString());
		ExpectQrHidden(Card);
	}
END_DEFINE_SPEC(FSKKBResultCardWidgetSpec)

void FSKKBResultCardWidgetSpec::Define()
{
	using namespace SKKBResultCardWidgetTest;

	BeforeEach([this]()
	{
		ProfileGuard = MakeUnique<FSKKBStyleProfileTestGuard>(NewObject<UThemePaletteAsset>(GetTransientPackage()));
	});

	AfterEach([this]()
	{
		ProfileGuard.Reset();
	});

	Describe("stamp", [this]()
	{
		It("writes the date upper case, the time with JST and the slip number", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampDateTime(FDateTime(2026, 11, 30, 4, 19, 7));
			TestEqual(TEXT("date"), Card->Txt_DateValue->GetText().ToString(), FString(TEXT("MON NOV 30 ")));
			TestEqual(TEXT("time"), Card->Txt_TimeValue->GetText().ToString(), FString(TEXT("04:19 JST")));
			TestEqual(TEXT("slip"), Card->Txt_SlipValue->GetText().ToString(), FString(TEXT("No. 1130-0419")));
		});

		It("stamps the local time without an argument", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->Txt_TimeValue->SetText(FText::FromString(TEXT("placeholder")));
			Card->StampTime();
			TestTrue(TEXT("time written"), Card->Txt_TimeValue->GetText().ToString().EndsWith(TEXT(" JST")));
		});

		It("writes the score floored, with thousands separators", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampScore(123456.7);
			TestEqual(TEXT("score"), Card->Txt_ScoreValue->GetText().ToString(), FString(TEXT("123,456")));
		});

		It("does nothing for a part the widget blueprint does not have", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->Txt_ScoreValue = nullptr;
			Card->StampScore(1.0);
			Card->Txt_DateValue = nullptr;
			Card->Txt_TimeValue = nullptr;
			Card->Txt_SlipValue = nullptr;
			Card->StampDateTime(FDateTime(2026, 11, 30, 4, 19, 7));
			Card->StampTime();
			TestTrue(TEXT("no crash"), true);
		});
	});

	Describe("theme", [this]()
	{
		It("colours the images from their tokens at pre-construct, which is all the designer runs", [this]()
		{
			const FLinearColor Pink(1.f, 0.1f, 0.5f, 1.f);
			const FLinearColor Green(0.1f, 1.f, 0.2f, 1.f);
			ProfileGuard->Profile->DefaultPalette->Swatches.Ink = Pink;
			ProfileGuard->Profile->DefaultPalette->Swatches.Pop = Green;
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->TearLineColorToken = TEXT("pop");
			Card->RunPreConstruct();
			TestTrue(TEXT("barcode"), Card->Img_Barcode->GetColorAndOpacity().Equals(Pink, 1e-4f));
			TestTrue(TEXT("qr"), Card->Img_Qr->GetColorAndOpacity().Equals(Pink, 1e-4f));
			TestTrue(TEXT("tear line"), Card->Img_TearLine->GetColorAndOpacity().Equals(Green, 1e-4f));
		});

		It("keeps the tokens ink and line by default", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			TestEqual(TEXT("code"), Card->CodeColorToken, FName(TEXT("ink")));
			TestEqual(TEXT("tear line"), Card->TearLineColorToken, FName(TEXT("line")));
		});

#if WITH_METADATA
		It("offers the palette names for both tokens", [this]()
		{
			const UClass* CardClass = USKKBResultCardWidget::StaticClass();
			for (const FName TokenProperty : { GET_MEMBER_NAME_CHECKED(USKKBResultCardWidget, CodeColorToken), GET_MEMBER_NAME_CHECKED(USKKBResultCardWidget, TearLineColorToken) })
			{
				const FString Options = CardClass->FindPropertyByName(TokenProperty)->GetMetaData(TEXT("GetOptions"));
				TestNotNull(*FString::Printf(TEXT("options function of %s"), *TokenProperty.ToString()), Options.IsEmpty() ? nullptr : CardClass->FindFunctionByName(*Options));
			}
		});
#endif

		It("does nothing without the images", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->Img_Barcode = nullptr;
			Card->Img_Qr = nullptr;
			Card->Img_TearLine = nullptr;
			Card->ApplyTheme();
			TestTrue(TEXT("no crash"), true);
		});
	});
	Describe("play record", [this]()
	{
		It("shows the code and a QR of the card URL for an online record", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), Url));
			ExpectCodeText(*Card, TEXT("7Q3R4G"));
			ExpectQrShown(*Card, Url);
			TestEqual(TEXT("code row shows"), int32(Card->CodeRow->GetVisibility()), int32(ESlateVisibility::SelfHitTestInvisible));
			if (UTexture2D* Texture = Card->QrTexture())
			{
				TestEqual(TEXT("width"), Texture->GetSizeX(), 37);
				TestEqual(TEXT("height"), Texture->GetSizeY(), 37);
			}
		});

		It("hides the code row for an offline record, with a venue code too, and shows it again for an online one", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Pending));
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Offline, TEXT("Y8E6W7"), CardUrlFor(TEXT("Y8E6W7"))));
			ExpectCodeRowHidden(*Card);

			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), Url));
			TestEqual(TEXT("code row shows"), int32(Card->CodeRow->GetVisibility()), int32(ESlateVisibility::SelfHitTestInvisible));
			ExpectCodeText(*Card, TEXT("7Q3R4G"));
			ExpectQrShown(*Card, Url);
		});

		It("shows the pending text and no QR while the record is being sent, even with a code", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Pending));
			ExpectCodeText(*Card, PendingText());
			ExpectQrHidden(*Card);

			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Pending, TEXT("7Q3R4G"), CardUrlFor(TEXT("7Q3R4G"))));
			ExpectCodeText(*Card, PendingText());
			ExpectQrHidden(*Card);
		});

		It("hides the code row for a failed, disabled or empty record", [this]()
		{
			for (const ESKKBPlayRecordStatus Status : { ESKKBPlayRecordStatus::Failed, ESKKBPlayRecordStatus::Disabled, ESKKBPlayRecordStatus::None })
			{
				USKKBResultCardWidgetTestDouble* Card = MakeCard();
				Card->Txt_CodeValue->SetText(FText::FromString(TEXT("placeholder")));
				Card->StampPlayRecord(MakeRecord(Status));
				ExpectCodeRowHidden(*Card);
			}
		});

		It("follows the card URL: two URLs of the same length make two different QR codes", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			const FString UrlA = CardUrlFor(TEXT("Y8E6W7"));
			const FString UrlB = CardUrlFor(TEXT("K4M9P2"));
			TestEqual(TEXT("same length"), UrlA.Len(), UrlB.Len());

			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("Y8E6W7"), UrlA));
			TArray<FColor> PixelsA;
			TestTrue(TEXT("pixels A"), Card->ReadQrPixels(PixelsA));
			ExpectQrShown(*Card, UrlA);

			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("K4M9P2"), UrlB));
			TArray<FColor> PixelsB;
			TestTrue(TEXT("pixels B"), Card->ReadQrPixels(PixelsB));
			ExpectQrShown(*Card, UrlB);
			TestEqual(TEXT("same size"), PixelsA.Num(), PixelsB.Num());
			TestTrue(TEXT("the codes differ"), PixelsA != PixelsB);
		});

		It("follows the record's own URL when only the URL changes: the same code, two routes of the same length", [this]()
		{
			// The backend path is not final. The card must encode the URL the record carries, never a link built from the code.
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			const FString UrlA = TEXT("https://cards.invalid/m/Y8E6W7?src=a");
			const FString UrlB = TEXT("https://cards.invalid/m/Y8E6W7?src=b");
			TestEqual(TEXT("same length"), UrlA.Len(), UrlB.Len());

			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("Y8E6W7"), UrlA));
			ExpectCodeText(*Card, TEXT("Y8E6W7"));
			ExpectQrShown(*Card, UrlA);
			TArray<FColor> PixelsA;
			TestTrue(TEXT("pixels A"), Card->ReadQrPixels(PixelsA));

			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("Y8E6W7"), UrlB));
			ExpectCodeText(*Card, TEXT("Y8E6W7"));
			ExpectQrShown(*Card, UrlB);
			TArray<FColor> PixelsB;
			TestTrue(TEXT("pixels B"), Card->ReadQrPixels(PixelsB));
			TestEqual(TEXT("same size"), PixelsA.Num(), PixelsB.Num());
			TestTrue(TEXT("the codes differ"), PixelsA != PixelsB);
		});

		It("hides the code row for an online record without a play code, even with a valid URL", [this]()
		{
			// Unlike the plain no-code case, the URL stays valid here, so only the code gate can hide the QR.
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			const FString Url = TEXT("https://cards.invalid/m/Y8E6W7?src=a");
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("Y8E6W7"), Url));
			ExpectQrShown(*Card, Url);

			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT(""), Url));
			ExpectCodeRowHidden(*Card);
		});

		It("removes a shown QR for a new record whose URL is too long, with one warning", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("Y8E6W7"), CardUrlFor(TEXT("Y8E6W7"))));
			ExpectQrShown(*Card, CardUrlFor(TEXT("Y8E6W7")));

			AddExpectedErrorPlain(TEXT("QR code"), EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture Capture;
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("K4M9P2"), CardUrlFor(TEXT("")) + FString::ChrN(3000, TEXT('a'))));
			ExpectCodeText(*Card, TEXT("K4M9P2"));
			ExpectQrHidden(*Card);
			TestEqual(TEXT("one warning"), Capture.Count(ELogVerbosity::Warning, TEXT("QR code")), 1);
			TestEqual(TEXT("no error"), Capture.Count(ELogVerbosity::Error, TEXT("QR")), 0);
		});

		It("shows the code and no QR, without a log, for an online record with an empty URL", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			FSKKBRecordLogCapture Capture;
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G")));
			ExpectCodeText(*Card, TEXT("7Q3R4G"));
			ExpectQrHidden(*Card);
			TestEqual(TEXT("no warning"), Capture.Count(ELogVerbosity::Warning, TEXT("QR")), 0);
			TestEqual(TEXT("no error"), Capture.Count(ELogVerbosity::Error, TEXT("QR")), 0);
		});

		It("uses the customised pending text", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->PendingCodeText = FText::FromString(TEXT("WAIT"));
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Pending));
			ExpectCodeText(*Card, TEXT("WAIT"));
		});

		It("gives the designer's visibility back after the QR was hidden", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Pending));
			ExpectQrHidden(*Card);
			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), Url));
			ExpectQrShown(*Card, Url);
		});

		It("remembers the designer's size and visibility at initialization", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->RunInitialized();
			Card->Img_Qr->SetVisibility(ESlateVisibility::Collapsed);
			FSlateBrush Moved = Card->Img_Qr->GetBrush();
			Moved.SetImageSize(FVector2D(7.0, 7.0));
			Card->Img_Qr->SetBrush(Moved);
			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), Url));
			ExpectQrShown(*Card, Url);
		});

		It("keeps the code colour on the QR image", [this]()
		{
			const FLinearColor Pink(1.f, 0.1f, 0.5f, 1.f);
			ProfileGuard->Profile->DefaultPalette->Swatches.Ink = Pink;
			ProfileGuard->Profile->DefaultPalette->Swatches.Pop = FLinearColor::Green;
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			Card->TearLineColorToken = TEXT("pop");
			Card->RunPreConstruct();
			Card->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), CardUrlFor(TEXT("7Q3R4G"))));
			TestNotNull(TEXT("qr shown"), Card->QrTexture());
			TestTrue(TEXT("image colour"), Card->Img_Qr->GetColorAndOpacity().Equals(Pink, 1e-4f));
			TestTrue(TEXT("brush tint stays white"), Card->Img_Qr->GetBrush().TintColor.GetSpecifiedColor().Equals(FLinearColor::White, 1e-4f));
		});

		It("does nothing for a part the widget blueprint does not have", [this]()
		{
			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			USKKBResultCardWidgetTestDouble* NoText = MakeCard();
			NoText->Txt_CodeValue = nullptr;
			NoText->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), Url));
			ExpectQrShown(*NoText, Url);

			USKKBResultCardWidgetTestDouble* NoImage = MakeCard();
			NoImage->Img_Qr = nullptr;
			NoImage->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Online, TEXT("7Q3R4G"), Url));
			ExpectCodeText(*NoImage, TEXT("7Q3R4G"));

			NoImage->Txt_CodeValue = nullptr;
			NoImage->StampPlayRecord(MakeRecord(ESKKBPlayRecordStatus::Pending));
			NoImage->StampPreview(TEXT("7Q3R4G"), Url, false);
			TestTrue(TEXT("no crash"), true);
		});
	});

	Describe("preview", [this]()
	{
		It("stamps a synthetic online record, or a pending one", [this]()
		{
			USKKBResultCardWidgetTestDouble* Card = MakeCard();
			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			Card->StampPreview(TEXT("7Q3R4G"), Url, false);
			ExpectCodeText(*Card, TEXT("7Q3R4G"));
			ExpectQrShown(*Card, Url);

			Card->StampPreview(TEXT("7Q3R4G"), Url, true);
			ExpectCodeText(*Card, PendingText());
			ExpectQrHidden(*Card);
		});
	});

	Describe("preview command", [this]()
	{
		BeforeEach([this]()
		{
			PreviewWorld = UWorld::CreateWorld(EWorldType::Game, false);
		});

		AfterEach([this]()
		{
			if (PreviewWorld)
			{
				PreviewWorld->DestroyWorld(false);
			}
			PreviewWorld = nullptr;
		});

		It("stamps every card of the given world and no other", [this]()
		{
			if (!TestNotNull(TEXT("test world"), PreviewWorld))
			{
				return;
			}
			USKKBResultCardWidgetTestDouble* First = MakeCardIn(PreviewWorld);
			USKKBResultCardWidgetTestDouble* Second = MakeCardIn(PreviewWorld);
			USKKBResultCardWidgetTestDouble* Elsewhere = MakeCard();
			Elsewhere->Txt_CodeValue->SetText(FText::FromString(TEXT("placeholder")));

			const FString Url = CardUrlFor(TEXT("7Q3R4G"));
			FStringOutputDevice Output;
			TestTrue(TEXT("the command is known"), IConsoleManager::Get().ProcessUserConsoleInput(*FString::Printf(TEXT("skkb.RecordUi.PreviewCard 7Q3R4G %s"), *Url), Output, PreviewWorld));
			for (USKKBResultCardWidgetTestDouble* Card : { First, Second })
			{
				ExpectCodeText(*Card, TEXT("7Q3R4G"));
				ExpectQrShown(*Card, Url);
			}
			ExpectCodeText(*Elsewhere, TEXT("placeholder"));

			FStringOutputDevice PendingOutput;
			TestTrue(TEXT("the pending form is known"), IConsoleManager::Get().ProcessUserConsoleInput(*FString::Printf(TEXT("skkb.RecordUi.PreviewCard 7Q3R4G %s pending"), *Url), PendingOutput, PreviewWorld));
			for (USKKBResultCardWidgetTestDouble* Card : { First, Second })
			{
				ExpectCodeText(*Card, PendingText());
				ExpectQrHidden(*Card);
			}
		});

		It("prints the usage and stamps nothing for the wrong arguments", [this]()
		{
			if (!TestNotNull(TEXT("test world"), PreviewWorld))
			{
				return;
			}
			USKKBResultCardWidgetTestDouble* Card = MakeCardIn(PreviewWorld);
			Card->Txt_CodeValue->SetText(FText::FromString(TEXT("placeholder")));
			for (const TCHAR* Command : { TEXT("skkb.RecordUi.PreviewCard"), TEXT("skkb.RecordUi.PreviewCard 7Q3R4G"),
				TEXT("skkb.RecordUi.PreviewCard 7Q3R4G https://a.b/c later"), TEXT("skkb.RecordUi.PreviewCard 7Q3R4G https://a.b/c pending extra") })
			{
				FStringOutputDevice Output;
				IConsoleManager::Get().ProcessUserConsoleInput(Command, Output, PreviewWorld);
				TestTrue(*FString::Printf(TEXT("usage for '%s'"), Command), Output.Contains(TEXT("Usage: skkb.RecordUi.PreviewCard <code> <url> [pending]")));
			}
			ExpectCodeText(*Card, TEXT("placeholder"));
		});

		It("says so when the world has no card", [this]()
		{
			if (!TestNotNull(TEXT("test world"), PreviewWorld))
			{
				return;
			}
			FStringOutputDevice Output;
			IConsoleManager::Get().ProcessUserConsoleInput(TEXT("skkb.RecordUi.PreviewCard 7Q3R4G https://a.b/c"), Output, PreviewWorld);
			TestTrue(TEXT("message"), Output.Contains(TEXT("No result card in this world")));
		});
	});
}

#endif

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/Hud/SKKBHudOrderTicketWidget.h"
#include "UI/Hud/SKKBSpeedMeterMotion.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBHudOrderTicketSpec, "SKKB.Hud.OrderTicket",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	static constexpr float StepS = 0.1f;

	static FSKKBHudOrderFrame Carrying(const TCHAR* CargoName)
	{
		FSKKBHudOrderFrame Frame;
		Frame.bHasOrder = true;
		Frame.Content = FSKKBHudOrderContent{ FText::FromString(CargoName) };
		return Frame;
	}

	static FSKKBHudOrderFrame Delivered(const TCHAR* CargoName, float Sum, EDeliveryOutcome Outcome = EDeliveryOutcome::Normal)
	{
		FSKKBHudOrderFrame Frame;
		Frame.bDelivered = true;
		Frame.Settlement = FSKKBHudOrderSettlement{ Sum, Sum, 1.f, Outcome };
		Frame.Content = FSKKBHudOrderContent{ FText::FromString(CargoName) };
		return Frame;
	}

	static void Step(USKKBHudOrderTicketWidget& Ticket, const FSKKBHudOrderFrame& Frame, int32 Count = 1)
	{
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Ticket.ApplyFrame(Frame, StepS);
		}
	}

END_DEFINE_SPEC(FSKKBHudOrderTicketSpec)

void FSKKBHudOrderTicketSpec::Define()
{
	It("defaults the empty ticket status text", [this]()
	{
		const USKKBHudOrderTicketWidget* Defaults = GetDefault<USKKBHudOrderTicketWidget>();
		TestEqual(TEXT("empty status"), Defaults->EmptyStatusText.ToString(), FString(TEXT("未積載")));
	});

#if WITH_EDITOR
	It("shows the sealed destination text while the destination is sealed, and the planet name otherwise", [this]()
	{
		UClass* TicketClass = LoadClass<USKKBHudOrderTicketWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudOrderTicket.WBP_HudOrderTicket_C"));
		if (!TestNotNull(TEXT("WBP_HudOrderTicket class"), TicketClass))
		{
			return;
		}
		USKKBHudOrderTicketWidget* Ticket = CreateWidget<USKKBHudOrderTicketWidget>(GEditor->GetEditorWorldContext().World(), TicketClass);
		const TSharedRef<SWidget> TicketSlate = Ticket->TakeWidget();

		FSKKBHudOrderFrame Frame = Carrying(TEXT("Seed"));
		Frame.Content->Destination = FText::FromString(TEXT("Planet B"));
		Frame.Content->bDestinationSealed = true;
		Step(*Ticket, Frame, 2);
		TestEqual(TEXT("sealed"), Ticket->Txt_Destination->GetText().ToString(), Ticket->SealedDestinationText.ToString());

		Frame.Content->bDestinationSealed = false;
		Step(*Ticket, Frame);
		TestEqual(TEXT("open"), Ticket->Txt_Destination->GetText().ToString(), FString(TEXT("Planet B")));
	});

	It("counts the sum's text up", [this]()
	{
		UClass* TicketClass = LoadClass<USKKBHudOrderTicketWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudOrderTicket.WBP_HudOrderTicket_C"));
		if (!TestNotNull(TEXT("WBP_HudOrderTicket class"), TicketClass))
		{
			return;
		}
		USKKBHudOrderTicketWidget* Ticket = CreateWidget<USKKBHudOrderTicketWidget>(GEditor->GetEditorWorldContext().World(), TicketClass);
		const TSharedRef<SWidget> TicketSlate = Ticket->TakeWidget();

		Step(*Ticket, Carrying(TEXT("A")));
		Step(*Ticket, Delivered(TEXT("A"), 1600.f));
		const FSKKBHudOrderTimeline Line = SKKBHudOrderMotion::Timeline(Ticket->Events, Ticket->Tuning);
		Ticket->ApplyFrame(FSKKBHudOrderFrame(), static_cast<float>(Line.CalcHoldEnd + 0.2 - Ticket->ClockS));
		TestEqual(TEXT("half the time"), Ticket->Txt_Sum->GetText().ToString(), FString(TEXT("+1,400")));
		Ticket->ApplyFrame(FSKKBHudOrderFrame(), 0.25f);
		TestEqual(TEXT("counted up"), Ticket->Txt_Sum->GetText().ToString(), FString(TEXT("+1,600")));
	});

	It("shows each outcome in the sticker's text and band and in the status segment's colour, with one status text", [this]()
	{
		UClass* TicketClass = LoadClass<USKKBHudOrderTicketWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudOrderTicket.WBP_HudOrderTicket_C"));
		if (!TestNotNull(TEXT("WBP_HudOrderTicket class"), TicketClass))
		{
			return;
		}
		USKKBHudOrderTicketWidget* Ticket = CreateWidget<USKKBHudOrderTicketWidget>(GEditor->GetEditorWorldContext().World(), TicketClass);
		const TSharedRef<SWidget> TicketSlate = Ticket->TakeWidget();
		UMaterialInstanceDynamic* Band = Ticket->Img_StickerBand ? Ticket->Img_StickerBand->GetDynamicMaterial() : nullptr;
		if (!TestNotNull(TEXT("the band's material"), Band))
		{
			return;
		}

		const auto TestOutcome = [this, Ticket, Band](EDeliveryOutcome Outcome, const TCHAR* StickerText, bool bRainbow, const FLinearColor& BandColour)
		{
			Step(*Ticket, Carrying(TEXT("A")));
			Step(*Ticket, Delivered(TEXT("A"), 100.f, Outcome));
			Step(*Ticket, FSKKBHudOrderFrame(), 5);
			TestEqual(TEXT("sticker text"), Ticket->Txt_Done->GetText().ToString(), FString(StickerText));
			TestEqual(TEXT("status"), Ticket->Txt_Status->GetText().ToString(), FString(TEXT("納品完了")));
			TestEqual(FString::Printf(TEXT("%s: rainbow"), StickerText), Band->K2_GetScalarParameterValue(TEXT("Rainbow")), bRainbow ? 1.f : 0.f);
			if (!bRainbow)
			{
				TestTrue(FString::Printf(TEXT("%s: band colour"), StickerText), Band->K2_GetVectorParameterValue(TEXT("FillColor")).Equals(BandColour, 1e-3f));
			}
			const FLinearColor SegmentColour = bRainbow ? FLinearColor::Transparent : BandColour;
			TestEqual(FString::Printf(TEXT("%s: segment rainbow"), StickerText), Ticket->Img_StatusRainbow->IsVisible(), bRainbow);
			TestTrue(FString::Printf(TEXT("%s: segment colour"), StickerText), Ticket->Border_Status->GetBrushColor().Equals(SegmentColour, 1e-3f));
			TestTrue(FString::Printf(TEXT("%s: slant colour"), StickerText), Ticket->Img_HeaderSlant->GetColorAndOpacity().Equals(SegmentColour, 1e-3f));
			TestEqual(FString::Printf(TEXT("%s: dark status text"), StickerText),
				Ticket->Txt_Status->GetColorAndOpacity().GetSpecifiedColor().Equals(Ticket->CargoTextColour, 1e-3f), bRainbow);
			Step(*Ticket, FSKKBHudOrderFrame(), 50);
			TestFalse(FString::Printf(TEXT("%s: no rainbow on the empty ticket"), StickerText), Ticket->Img_StatusRainbow->IsVisible());
		};
		TestOutcome(EDeliveryOutcome::Failed, TEXT("納品失敗"), false, UThemePaletteLibrary::GetThemeColor(Ticket, TEXT("Warn")));
		TestOutcome(EDeliveryOutcome::Perfect, TEXT("パーフェクト納品"), true, FLinearColor::White);
		TestOutcome(EDeliveryOutcome::Normal, TEXT("納品完了"), false, Ticket->DeliveredColour);
	});

	It("takes the rainbow's look from the speed meter's motion", [this]()
	{
		UClass* TicketClass = LoadClass<USKKBHudOrderTicketWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudOrderTicket.WBP_HudOrderTicket_C"));
		if (!TestNotNull(TEXT("WBP_HudOrderTicket class"), TicketClass))
		{
			return;
		}
		USKKBHudOrderTicketWidget* Ticket = CreateWidget<USKKBHudOrderTicketWidget>(GEditor->GetEditorWorldContext().World(), TicketClass);
		const TSharedRef<SWidget> TicketSlate = Ticket->TakeWidget();
		FSKKBSpeedMeterMotionParams Motion;
		Motion.RainbowScrollSpeed = 2.5f;
		Motion.RainbowRepeat = 3.f;
		Motion.RainbowSaturation = 0.25f;
		Ticket->SetRainbowFrom(Motion);
		for (UImage* Image : { Ticket->Img_StickerBand.Get(), Ticket->Img_StatusRainbow.Get() })
		{
			UMaterialInstanceDynamic* Rainbow = Image->GetDynamicMaterial();
			if (!TestNotNull(FString::Printf(TEXT("%s's material"), *Image->GetName()), Rainbow))
			{
				continue;
			}
			TestEqual(TEXT("scroll"), Rainbow->K2_GetScalarParameterValue(TEXT("RainbowScrollSpeed")), 2.5f);
			TestEqual(TEXT("repeat"), Rainbow->K2_GetScalarParameterValue(TEXT("RainbowRepeat")), 3.f);
			TestEqual(TEXT("saturation"), Rainbow->K2_GetScalarParameterValue(TEXT("RainbowSaturation")), 0.25f);
		}
	});

	It("plays a delivery that comes during the previous delivery's sequence after it, with its own sum", [this]()
	{
		UClass* TicketClass = LoadClass<USKKBHudOrderTicketWidget>(nullptr, TEXT("/Game/UI/Hud/WBP_HudOrderTicket.WBP_HudOrderTicket_C"));
		if (!TestNotNull(TEXT("WBP_HudOrderTicket class"), TicketClass))
		{
			return;
		}
		USKKBHudOrderTicketWidget* Ticket = CreateWidget<USKKBHudOrderTicketWidget>(GEditor->GetEditorWorldContext().World(), TicketClass);
		const TSharedRef<SWidget> TicketSlate = Ticket->TakeWidget();

		Step(*Ticket, Carrying(TEXT("A")), 10);
		Step(*Ticket, Delivered(TEXT("A"), 100.f));
		const TOptional<double> FirstDeliverAt = Ticket->Events.DeliverAt;
		if (!TestTrue(TEXT("A delivers"), FirstDeliverAt.IsSet()))
		{
			return;
		}
		Step(*Ticket, FSKKBHudOrderFrame());
		Step(*Ticket, Carrying(TEXT("B")), 2);
		Step(*Ticket, Delivered(TEXT("B"), 200.f, EDeliveryOutcome::Failed));
		TestEqual(TEXT("A's sticker kept"), Ticket->Txt_Done->GetText().ToString(), Ticket->DeliveredStatusText.ToString());
		TestTrue(TEXT("A's sequence still plays"), SKKBHudOrderMotion::IsDeliveryPlaying(Ticket->ClockS, Ticket->Events, Ticket->Tuning));
		TestTrue(TEXT("A's delivery time kept"), Ticket->Events.DeliverAt == FirstDeliverAt);
		TestEqual(TEXT("A's sum kept"), Ticket->Events.Sum, 100.f);
		TestEqual(TEXT("A's cargo still shown"), Ticket->Content.CargoName.ToString(), FString(TEXT("A")));

		const double SequenceEndS = SKKBHudOrderMotion::Timeline(Ticket->Events, Ticket->Tuning).End;
		while (Ticket->ClockS < SequenceEndS)
		{
			Step(*Ticket, FSKKBHudOrderFrame());
		}
		Step(*Ticket, FSKKBHudOrderFrame());
		TestTrue(TEXT("B picks up after A's end"), Ticket->Events.PickupAt.IsSet() && *Ticket->Events.PickupAt >= SequenceEndS);
		TestTrue(TEXT("B delivers"), Ticket->Events.DeliverAt.IsSet());
		TestEqual(TEXT("B's sum"), Ticket->Events.Sum, 200.f);
		TestEqual(TEXT("B's sticker"), Ticket->Txt_Done->GetText().ToString(), Ticket->FailedStickerText.ToString());
		TestEqual(TEXT("B's cargo shown"), Ticket->Content.CargoName.ToString(), FString(TEXT("B")));
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS

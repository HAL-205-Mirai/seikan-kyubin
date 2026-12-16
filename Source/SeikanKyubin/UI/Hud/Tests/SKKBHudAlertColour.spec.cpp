#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "UI/Hud/SKKBHudComboWidget.h"
#include "UI/Hud/SKKBHudMissionBarWidget.h"
#include "UI/Hud/SKKBHudOrderTicketWidget.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

BEGIN_DEFINE_SPEC(FSKKBHudAlertColourSpec, "SKKB.Hud.AlertColour",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	TSharedPtr<SWidget> Slate;

	template <typename WidgetType>
	WidgetType* MakeHudWidget(const TCHAR* ClassPath)
	{
		UClass* WidgetClass = LoadClass<WidgetType>(nullptr, ClassPath);
		if (!TestNotNull(TEXT("widget class"), WidgetClass))
		{
			return nullptr;
		}
		WidgetType* Widget = CreateWidget<WidgetType>(GEditor->GetEditorWorldContext().World(), WidgetClass);
		Slate = Widget->TakeWidget();
		return Widget;
	}

	void TestIsAlert(const TCHAR* What, const UUserWidget& Widget, const FLinearColor& Colour)
	{
		const FLinearColor Alert = UThemePaletteLibrary::GetThemeColor(&Widget, TEXT("Warn"));
		TestTrue(FString::Printf(TEXT("%s: %s is the palette's %s"), What, *Colour.ToString(), *Alert.ToString()), Colour.Equals(Alert, 1e-3f));
	}

	static FLinearColor TextColour(const UUserWidget& Widget, FName Name)
	{
		return Widget.WidgetTree->FindWidget<UTextBlock>(Name)->GetColorAndOpacity().GetSpecifiedColor();
	}

END_DEFINE_SPEC(FSKKBHudAlertColourSpec)

void FSKKBHudAlertColourSpec::Define()
{
	AfterEach([this]()
	{
		Slate.Reset();
	});

	It("colours the MISSION bar's hint flash and keeps the cargo colour on its warning fill", [this]()
	{
		USKKBHudMissionBarWidget* Bar = MakeHudWidget<USKKBHudMissionBarWidget>(TEXT("/Game/UI/Hud/WBP_HudMissionBar.WBP_HudMissionBar_C"));
		if (!Bar)
		{
			return;
		}
		FSKKBHudMissionFrame Frame;
		Frame.bVisible = true;
		Frame.bHasRule = true;
		Frame.bWarn = true;
		Frame.Condition01 = 0.2f;
		Frame.CargoColour = FLinearColor(0.1f, 0.2f, 0.3f);
		Bar->ApplyFrame(Frame, 1.f);
		const FLinearColor Fill = Bar->WidgetTree->FindWidget<UImage>(TEXT("Img_ConditionFill"))->GetColorAndOpacity();
		TestTrue(TEXT("the warning fill is the cargo colour, opaque"), Fill.Equals(Frame.CargoColour, 1e-3f));

		Bar->FlashHints(2);
		Bar->ApplyFrame(Frame, 0.01f);
		TestIsAlert(TEXT("condition text"), *Bar, TextColour(*Bar, TEXT("Txt_Dock")));
		TestIsAlert(TEXT("hint text"), *Bar, TextColour(*Bar, TEXT("Txt_Hint")));
	});

	It("colours the interrupted combo's ghost", [this]()
	{
		USKKBHudComboWidget* Combo = MakeHudWidget<USKKBHudComboWidget>(TEXT("/Game/UI/Hud/WBP_HudCombo.WBP_HudCombo_C"));
		if (!Combo)
		{
			return;
		}
		FSKKBHudComboFrame Frame;
		Frame.Settle = FHudSettle();
		Frame.Settle->Score = 100.f;
		Frame.Settle->bInterrupt = true;
		Combo->ApplyFrame(Frame, 0.01f);
		TestIsAlert(TEXT("ghost"), *Combo, TextColour(*Combo, TEXT("Txt_Ghost")));
	});

	It("colours the ORDER calc line's scale after a failed delivery, with an outline, and not after a normal one", [this]()
	{
		USKKBHudOrderTicketWidget* Ticket = MakeHudWidget<USKKBHudOrderTicketWidget>(TEXT("/Game/UI/Hud/WBP_HudOrderTicket.WBP_HudOrderTicket_C"));
		if (!Ticket)
		{
			return;
		}
		const FLinearColor NormalColour = TextColour(*Ticket, TEXT("Txt_CalcScale"));
		const auto PlayToCalcLine = [Ticket](EDeliveryOutcome Outcome)
		{
			FSKKBHudOrderFrame Carrying;
			Carrying.bHasOrder = true;
			Carrying.Content = FSKKBHudOrderContent();
			Ticket->ApplyFrame(Carrying, 10.f);
			FSKKBHudOrderFrame Delivered;
			Delivered.bDelivered = true;
			Delivered.Settlement = FSKKBHudOrderSettlement{ 400.f, 400.f, 1.f, Outcome };
			Ticket->ApplyFrame(Delivered, 0.1f);
			Ticket->ApplyFrame(FSKKBHudOrderFrame(), 2.2f);
		};
		const UTextBlock* Scale = Ticket->WidgetTree->FindWidget<UTextBlock>(TEXT("Txt_CalcScale"));

		PlayToCalcLine(EDeliveryOutcome::Failed);
		TestIsAlert(TEXT("scale"), *Ticket, TextColour(*Ticket, TEXT("Txt_CalcScale")));
		TestIsAlert(TEXT("times sign"), *Ticket, TextColour(*Ticket, TEXT("Txt_CalcTimes")));
		TestEqual(TEXT("the scale has no second times sign"), Scale->GetText().ToString(), FString(TEXT("1")));
		TestTrue(TEXT("outlined"), Scale->GetFont().OutlineSettings.OutlineSize > 0);

		PlayToCalcLine(EDeliveryOutcome::Normal);
		TestTrue(TEXT("normal colour"), TextColour(*Ticket, TEXT("Txt_CalcScale")).Equals(NormalColour));
		TestEqual(TEXT("no outline"), Scale->GetFont().OutlineSettings.OutlineSize, 0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

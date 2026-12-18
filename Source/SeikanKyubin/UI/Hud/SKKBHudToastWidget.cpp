#include "UI/Hud/SKKBHudToastWidget.h"

#include "Audio/SKKBHudSfx.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "HAL/IConsoleManager.h"
#include "UI/Box/SKKBBox.h"
#include "UI/Style/SKKBRichText.h"
#include "UI/Style/SKKBStyleProfile.h"

namespace
{
	TAutoConsoleVariable<float> CVarToastTimeScale(
		TEXT("skkb.ToastTimeScale"),
		1.f,
		TEXT("Scales the toast's clock, for capturing its motion frame by frame (0.1 = ten times slower)."),
		ECVF_Cheat);
}

void USKKBHudToastCardWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (Image_Icon && Box)
	{
		Image_Icon->SetRenderShear(FVector2D(Box->Look.GetEffectiveSlantDeg(USKKBStyleProfile::Get().Shape.SlantDeg), 0.));
	}
}

void USKKBHudToastCardWidget::ShowMessage(const FSKKBHudToastMessage& Message)
{
	if (Text_Message)
	{
		Text_Message->SetText(Message.Message);
	}
	if (Image_Icon)
	{
		if (!IconTint)
		{
			IconTint = Image_Icon->GetColorAndOpacity();
		}
		if (Message.Icon)
		{
			Image_Icon->SetBrushResourceObject(Message.Icon);
			Image_Icon->SetColorAndOpacity(Message.bIconOwnColours ? FLinearColor::White : *IconTint);
		}
		Image_Icon->SetVisibility(Message.Icon ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Image_Chevrons)
	{
		Image_Chevrons->SetVisibility(Message.bShowChevrons ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void USKKBHudToastCardWidget::ApplyFrame(const FSKKBHudToastCardFrame& Frame)
{
	if (Frame.Opacity <= 0.f)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SetRenderOpacity(Frame.Opacity);
	SetRenderTranslation(FVector2D(0., Frame.OffsetY));
}

bool USKKBHudToastWidget::Push(const FSKKBHudToastMessage& Message)
{
	return Queue.Push(Message);
}

void USKKBHudToastWidget::SetBoundaryWarningActive(bool bActive, const FText& Text, UTexture2D* Icon)
{
	if (Queue.IsBoundaryWarningActive() == bActive) return;

	Queue.SetBoundaryWarningActive(bActive);
	if (bActive)
	{
		FSKKBHudToastMessage Warning;
		Warning.Message = Text;
		Warning.Icon = Icon;
		Warning.bIconOwnColours = true;
		Warning.bPlaySound = false;
		CardA->ShowMessage(Warning);
		CardA->ApplyFrame({ 1.f, 0.f });
		CardB->ApplyFrame({});
		return;
	}

	CardA->ApplyFrame({});
	CardB->ApplyFrame({});
	for (const TOptional<FSKKBHudToastCard>* Card : { &Queue.GetCurrent(), &Queue.GetLeaving() })
	{
		if (Card->IsSet())
		{
			USKKBHudToastCardWidget* Widget = CardAt((*Card)->Slot);
			Widget->ShowMessage((*Card)->Message);
			Widget->ApplyFrame(FSKKBHudToastQueue::Sample(**Card, SlideY));
		}
	}
}

void USKKBHudToastWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (CardA && CardB)
	{
		Queue.SetBoundaryWarningActive(false);
		CardA->SetVisibility(IsDesignTime() ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		CardB->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void USKKBHudToastWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (const UWorld* World = GetWorld(); World && World->IsPaused())
	{
		return;
	}
	const FSKKBHudToastEvents Events = Queue.Advance(InDeltaTime * CVarToastTimeScale.GetValueOnGameThread());
	if (Queue.IsBoundaryWarningActive()) return;

	for (const FSKKBHudToastCard& Started : Events.Started)
	{
		CardAt(Started.Slot)->ShowMessage(Started.Message);
		if (Started.Message.bPlaySound)
		{
			SKKBHudSfx::Play(this, EHudSound::ToastShow);
		}
	}
	FSKKBHudToastCardFrame Frames[2];
	for (const TOptional<FSKKBHudToastCard>* Card : { &Queue.GetCurrent(), &Queue.GetLeaving() })
	{
		if (Card->IsSet())
		{
			Frames[(*Card)->Slot] = FSKKBHudToastQueue::Sample(**Card, SlideY);
		}
	}
	CardA->ApplyFrame(Frames[0]);
	CardB->ApplyFrame(Frames[1]);
	for (const FSKKBHudToastMessage& Message : Events.Dismissed)
	{
		OnDismiss.Broadcast(Message);
	}
}

#include "UI/Input/SKKBPadKeyWidget.h"

#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "UI/Input/SKKBPadInputSubsystem.h"

namespace
{
	FLinearColor FromSRGBHex(uint8 R, uint8 G, uint8 B)
	{
		return FLinearColor::FromSRGBColor(FColor(R, G, B));
	}

	const TCHAR* KeyName(ESKKBPadKey Key)
	{
		switch (Key)
		{
		case ESKKBPadKey::LS: return TEXT("LS");
		case ESKKBPadKey::RS: return TEXT("RS");
		case ESKKBPadKey::RT: return TEXT("RT");
		case ESKKBPadKey::B: return TEXT("B");
		case ESKKBPadKey::A: return TEXT("A");
		case ESKKBPadKey::LB: return TEXT("LB");
		case ESKKBPadKey::RB: return TEXT("RB");
		}
		return TEXT("");
	}
}

USKKBPadKeyWidget::USKKBPadKeyWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Normal.Fill = FromSRGBHex(0x86, 0xa4, 0xcb);
	Normal.Text = FromSRGBHex(0x16, 0x30, 0x6b);
	Active.Fill = FromSRGBHex(0xe3, 0xea, 0xf3);
	Active.Text = FromSRGBHex(0x16, 0x30, 0x6b);
}

void USKKBPadKeyWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (Img_Frame)
	{
		if (Frame)
		{
			Img_Frame->SetBrushFromTexture(Frame);
		}
		Img_Frame->SetDesiredSizeOverride(FVector2D(FrameSize, FrameSize));
	}
	if (Txt_Key)
	{
		Txt_Key->SetText(FText::FromString(KeyName(Key)));
		FSlateFontInfo Font = Txt_Key->GetFont();
		Font.Size = TextSize;
		Txt_Key->SetFont(Font);
	}
	bShownActive = false;
	ShownStick = FVector2D::ZeroVector;
	ApplyColours(Normal);
	SetRenderTranslation(FVector2D::ZeroVector);
}

void USKKBPadKeyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const USKKBPadInputSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<USKKBPadInputSubsystem>() : nullptr;
	if (!Subsystem)
	{
		ApplyInput(false, FVector2D::ZeroVector);
		return;
	}
	const FSKKBPadState& State = Subsystem->GetState();
	ApplyInput(State.IsActive(Key), State.GetStick(Key));
}

void USKKBPadKeyWidget::ApplyInput(bool bActive, const FVector2D& Stick)
{
	if (bActive != bShownActive)
	{
		bShownActive = bActive;
		ApplyColours(bActive ? Active : Normal);
	}
	if (!Stick.Equals(ShownStick))
	{
		ShownStick = Stick;
		SetRenderTranslation(Stick * TravelPx);
	}
}

void USKKBPadKeyWidget::ApplyColours(const FSKKBPadKeyColours& Colours)
{
	if (Img_Frame)
	{
		Img_Frame->SetColorAndOpacity(Colours.Fill);
	}
	if (Txt_Key)
	{
		Txt_Key->SetColorAndOpacity(FSlateColor(Colours.Text));
	}
}

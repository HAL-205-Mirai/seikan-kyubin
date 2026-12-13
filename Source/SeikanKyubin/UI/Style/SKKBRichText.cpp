#include "UI/Style/SKKBRichText.h"

#include "Algo/AllOf.h"
#include "Components/RichTextBlockDecorator.h"
#include "Framework/Text/ITextDecorator.h"

#define LOCTEXT_NAMESPACE "SKKBRichText"

namespace
{
	const TCHAR* const ColourTagName = TEXT("c");
	const TCHAR* const ColourHexAttribute = TEXT("hex");

	class FSKKBColourDecorator : public FRichTextDecorator
	{
	public:
		using FRichTextDecorator::FRichTextDecorator;

		virtual bool Supports(const FTextRunParseResults& RunParseResult, const FString& Text) const override
		{
			const FTextRange* HexRange = RunParseResult.MetaData.Find(ColourHexAttribute);
			return RunParseResult.Name == ColourTagName && HexRange
				&& SKKBRichText::ParseHex(Text.Mid(HexRange->BeginIndex, HexRange->Len())).IsSet();
		}

	protected:
		virtual void CreateDecoratorText(const FTextRunInfo& RunInfo, FTextBlockStyle& InOutTextStyle, FString& InOutString) const override
		{
			if (const FString* Hex = RunInfo.MetaData.Find(ColourHexAttribute))
			{
				if (const TOptional<FLinearColor> Colour = SKKBRichText::ParseHex(*Hex))
				{
					InOutTextStyle.ColorAndOpacity = FSlateColor(*Colour);
				}
			}
			// The engine passes the whole model text so far; the run's own text has to be appended.
			InOutString += RunInfo.Content.ToString();
		}
	};
}

FText SKKBRichText::Coloured(const FText& Text, const FLinearColor& Colour)
{
	return FText::Format(FTextFormat::FromString(TEXT("<c hex=\"{0}\">{1}</>")),
		FText::FromString(Colour.ToFColorSRGB().ToHex()), Text);
}

TOptional<FLinearColor> SKKBRichText::ParseHex(const FString& Hex)
{
	const FString Digits = Hex.StartsWith(TEXT("#")) ? Hex.RightChop(1) : Hex;
	if ((Digits.Len() != 6 && Digits.Len() != 8) || !Algo::AllOf(Digits, [](TCHAR Char) { return FChar::IsHexDigit(Char); }))
	{
		return TOptional<FLinearColor>();
	}
	return FLinearColor::FromSRGBColor(FColor::FromHex(Digits));
}

void USKKBRichText::SynchronizeProperties()
{
	FSlateFontInfo RoleFont = USKKBStyleProfile::Get().Type.Get(Role);
	if (FontSizeOverride > 0)
	{
		RoleFont.Size = FontSizeOverride;
	}
	SetDefaultFont(RoleFont);
	Super::SynchronizeProperties();
}

void USKKBRichText::CreateDecorators(TArray<TSharedRef<ITextDecorator>>& OutDecorators)
{
	Super::CreateDecorators(OutDecorators);
	OutDecorators.Add(MakeShared<FSKKBColourDecorator>(this));
}

#if WITH_EDITOR
const FText USKKBRichText::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "SKKB");
}
#endif

#undef LOCTEXT_NAMESPACE

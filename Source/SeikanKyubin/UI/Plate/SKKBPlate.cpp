#include "UI/Plate/SKKBPlate.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "Widgets/SLeafWidget.h"

#define LOCTEXT_NAMESPACE "SKKBPlate"

/** Draws one brush over its box grown by the bleed, and reports its size every frame. */
class SSKKBPlateLeaf : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSKKBPlateLeaf) {}
		SLATE_ARGUMENT(const FSlateBrush*, Brush)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		Brush = InArgs._Brush;
		SetCanTick(true);
	}

	TFunction<void(const FVector2D&, float)> OnTickPlate;
	float Bleed = 0.f;

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		if (OnTickPlate)
		{
			OnTickPlate(FVector2D(AllottedGeometry.GetLocalSize()), InDeltaTime);
		}
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		if (Brush && Brush->GetResourceObject())
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToInflatedPaintGeometry(FVector2D(Bleed)), Brush,
				ESlateDrawEffect::None, InWidgetStyle.GetColorAndOpacityTint());
		}
		return LayerId;
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D::ZeroVector;
	}

private:
	const FSlateBrush* Brush = nullptr;
};

void USKKBPlate::SetStyle(USKKBPlateStyle* InStyle)
{
	TransitionTo(InStyle, 0.f, 0.f);
}

void USKKBPlate::TransitionTo(USKKBPlateStyle* InStyle, float Seconds, float SelectionFillSeconds)
{
	Style = InStyle;
	From = Current;
	To = ResolveStyle(InStyle);
	ElapsedSeconds = 0.f;
	TransitionSeconds = FMath::Max(Seconds, 0.f);
	SelectionSeconds = FMath::Max(SelectionFillSeconds, 0.f);
	bTransitionDone = false;
	Advance(0.f);
}

void USKKBPlate::SetSelectionOrigin(FVector2D InOrigin)
{
	SelectionOrigin = InOrigin;
	bMaterialStale = true;
}

void USKKBPlate::ShearToSlant(UWidget* Content) const
{
	if (Content)
	{
		Content->SetRenderShear(FVector2D(SKKBPlate::GetContentShearDeg(Style, USKKBStyleProfile::Get()), 0.));
	}
}

void USKKBPlate::Advance(float DeltaSeconds)
{
	if (bTransitionDone)
	{
		return;
	}
	ElapsedSeconds += DeltaSeconds;

	const auto GetShare = [this](float Seconds) { return Seconds > 0.f ? FMath::Clamp(ElapsedSeconds / Seconds, 0.f, 1.f) : 1.f; };
	const float SelectionEaseOut = 1.f - FMath::Cube(1.f - GetShare(SelectionSeconds));
	Current = SKKBPlate::Lerp(From, To, GetShare(TransitionSeconds), SelectionEaseOut);
	bMaterialStale = true;
	bTransitionDone = ElapsedSeconds >= FMath::Max(TransitionSeconds, SelectionSeconds);
}

FSKKBPlateParams USKKBPlate::ResolveStyle(const USKKBPlateStyle* InStyle) const
{
	return SKKBPlate::Resolve(InStyle, USKKBStyleProfile::Get(), [this](FName Token) { return UThemePaletteLibrary::GetThemeColor(this, Token); });
}

void USKKBPlate::HandlePaletteChanged()
{
	SetStyle(Style);
}

void USKKBPlate::TickPlate(const FVector2D& LocalSize, float DeltaSeconds)
{
	Advance(DeltaSeconds);
	if (bMaterialStale || LocalSize != WrittenSize)
	{
		WriteMaterial(LocalSize);
	}
}

void USKKBPlate::WriteMaterial(const FVector2D& LocalSize)
{
	if (!MaterialInstance || !Leaf)
	{
		return;
	}
	for (int32 Index = 0; Index < Current.Colors.Num(); ++Index)
	{
		MaterialInstance->SetVectorParameterValue(SKKBPlate::GetParameterName(static_cast<ESKKBPlateColor>(Index)), Current.Colors[Index]);
	}
	for (int32 Index = 0; Index < Current.Scalars.Num(); ++Index)
	{
		MaterialInstance->SetScalarParameterValue(SKKBPlate::GetParameterName(static_cast<ESKKBPlateScalar>(Index)), Current.Scalars[Index]);
	}
	MaterialInstance->SetVectorParameterValue(TEXT("CornerCut"), FLinearColor(Current.CornerCut.X, Current.CornerCut.Y, Current.CornerCut.Z, Current.CornerCut.W));
	MaterialInstance->SetVectorParameterValue(TEXT("PlateSize"), FLinearColor(LocalSize.X, LocalSize.Y, 0.f, 0.f));
	MaterialInstance->SetVectorParameterValue(TEXT("SelectionOrigin"), FLinearColor(SelectionOrigin.X, SelectionOrigin.Y, 0.f, 0.f));
	Leaf->Bleed = Current.Scalar(ESKKBPlateScalar::Bleed);
	WrittenSize = LocalSize;
	bMaterialStale = false;
}

void USKKBPlate::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	SetStyle(Style);
}

TSharedRef<SWidget> USKKBPlate::RebuildWidget()
{
	if (UMaterialInterface* Parent = Material.LoadSynchronous())
	{
		MaterialInstance = UMaterialInstanceDynamic::Create(Parent, this);
		Brush.SetResourceObject(MaterialInstance);
	}
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBPlate::HandlePaletteChanged);
	}

	Leaf = SNew(SSKKBPlateLeaf).Brush(&Brush);
	Leaf->OnTickPlate = [WeakThis = TWeakObjectPtr<USKKBPlate>(this)](const FVector2D& LocalSize, float DeltaSeconds)
	{
		if (USKKBPlate* Plate = WeakThis.Get())
		{
			Plate->TickPlate(LocalSize, DeltaSeconds);
		}
	};
	bMaterialStale = true;
	return Leaf.ToSharedRef();
}

void USKKBPlate::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Leaf.Reset();
}

#if WITH_EDITOR
const FText USKKBPlate::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "SKKB");
}
#endif

#undef LOCTEXT_NAMESPACE

#include "UI/Box/SKKBBox.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Styling/StyleDefaults.h"
#include "UI/Palette/ThemePaletteLibrary.h"
#include "UI/Palette/ThemePaletteSubsystem.h"
#include "UI/Plate/SSKKBPlateLeaf.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"

#define LOCTEXT_NAMESPACE "SKKBBox"

USKKBBox::USKKBBox()
{
	SelectionTransition.Duration = ESKKBDurationToken::Medium;
	SelectionTransition.Easing = ESKKBEasingToken::Out;
}

void USKKBBox::SetState(ESKKBUIState InState)
{
	if (!bShowsAState)
	{
		SnapToState(InState);
		return;
	}
	if (InState == State)
	{
		return;
	}

	State = InState;
	const FSKKBBoxLook StateLook = SKKBBox::ResolveLook(Look, States, State);
	From = Current;
	To = ResolveTarget(StateLook);
	FromContentColor = CurrentContentColor;
	ToContentColor = ResolveContentColor(StateLook);

	const USKKBMotionProfile& Motion = USKKBMotionProfile::Get();
	TransitionSeconds = Transition.GetSeconds(Motion);
	SelectionSeconds = SelectionTransition.GetSeconds(Motion);
	ElapsedSeconds = 0.f;
	bTransitionDone = false;
	ShowVisible(StateLook.bVisible);
	Advance(0.f);
}

void USKKBBox::SnapToState(ESKKBUIState InState)
{
	State = InState;
	const FSKKBBoxLook StateLook = SKKBBox::ResolveLook(Look, States, State);
	To = ResolveTarget(StateLook);
	From = To;
	Current = To;
	ToContentColor = ResolveContentColor(StateLook);
	FromContentColor = ToContentColor;
	CurrentContentColor = ToContentColor;
	bTransitionDone = true;
	bShowsAState = true;
	bMaterialStale = true;
	ShowVisible(StateLook.bVisible);
}

void USKKBBox::Advance(float DeltaSeconds)
{
	if (bTransitionDone)
	{
		return;
	}
	ElapsedSeconds += DeltaSeconds;

	const USKKBMotionProfile& Motion = USKKBMotionProfile::Get();
	const auto GetShare = [this](float Seconds) { return Seconds > 0.f ? FMath::Clamp(ElapsedSeconds / Seconds, 0.f, 1.f) : 1.f; };
	const float Alpha = Transition.GetAlpha(Motion, GetShare(TransitionSeconds));
	Current = SKKBPlate::Lerp(From, To, Alpha, SelectionTransition.GetAlpha(Motion, GetShare(SelectionSeconds)));
	CurrentContentColor = FMath::Lerp(FromContentColor, ToContentColor, Alpha);
	bMaterialStale = true;
	bTransitionDone = ElapsedSeconds >= FMath::Max(TransitionSeconds, SelectionSeconds);
}

void USKKBBox::RetargetForPlateSize(const FVector2D& LocalSize)
{
	PlateSize = LocalSize;
	To = ResolveTarget(SKKBBox::ResolveLook(Look, States, State));
	if (bTransitionDone)
	{
		Current.Scalar(ESKKBPlateScalar::Bleed) = To.Scalar(ESKKBPlateScalar::Bleed);
		bMaterialStale = true;
	}
	else
	{
		Advance(0.f);
	}
}

FSKKBPlateParams USKKBBox::ResolveTarget(const FSKKBBoxLook& StateLook) const
{
	return SKKBPlate::Resolve(StateLook, USKKBStyleProfile::Get(), PlateSize, [this](FName Token) { return UThemePaletteLibrary::GetThemeColor(this, Token); });
}

FLinearColor USKKBBox::ResolveContentColor(const FSKKBBoxLook& StateLook) const
{
	return StateLook.Content.IsNone() ? FLinearColor::White : UThemePaletteLibrary::GetThemeColor(this, StateLook.Content);
}

void USKKBBox::ShowVisible(bool bShow)
{
	if (bShow)
	{
		if (VisibilityBeforeCollapse)
		{
			SetVisibility(*VisibilityBeforeCollapse);
			VisibilityBeforeCollapse.Reset();
		}
	}
	else
	{
		if (!VisibilityBeforeCollapse && GetVisibility() != ESlateVisibility::Collapsed)
		{
			VisibilityBeforeCollapse = GetVisibility();
		}
		SetVisibility(ESlateVisibility::Collapsed);
	}
}

void USKKBBox::ApplyChildShear()
{
	if (UWidget* Child = GetContent())
	{
		Child->SetRenderShear(FVector2D(-Look.GetEffectiveSlantDeg(USKKBStyleProfile::Get().Shape.SlantDeg), 0.));
	}
}

void USKKBBox::HandlePaletteChanged()
{
	SnapToState(State);
}

TArray<FName> USKKBBox::GetThemeTokenOptions() const
{
	return SKKBPlate::GetDefaultPaletteTokenNames();
}

void USKKBBox::TickPlate(const FVector2D& LocalSize, float DeltaSeconds)
{
	if (!LocalSize.Equals(PlateSize, 0.5))
	{
		RetargetForPlateSize(LocalSize);
	}
	Advance(DeltaSeconds);
	if (bMaterialStale || LocalSize != WrittenSize)
	{
		WriteMaterial(LocalSize);
	}
}

void USKKBBox::WriteMaterial(const FVector2D& LocalSize)
{
	if (ContentHolder)
	{
		ContentHolder->SetColorAndOpacity(CurrentContentColor);
	}
	if (!MaterialInstance || !Leaf)
	{
		return;
	}
	SKKBPlate::WriteMaterial(*MaterialInstance, Current, LocalSize, SelectionOrigin);
	Leaf->Bleed = Current.Scalar(ESKKBPlateScalar::Bleed);
	WrittenSize = LocalSize;
	bMaterialStale = false;
}

void USKKBBox::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	if (ContentHolder)
	{
		ContentHolder->SetPadding(Padding);
	}
	ApplyChildShear();
	SnapToState(State);
}

TSharedRef<SWidget> USKKBBox::RebuildWidget()
{
	if (UMaterialInterface* Parent = Material.LoadSynchronous())
	{
		MaterialInstance = UMaterialInstanceDynamic::Create(Parent, this);
		Brush.SetResourceObject(MaterialInstance);
	}
	if (UThemePaletteSubsystem* Palette = GetGameInstance() ? GetGameInstance()->GetSubsystem<UThemePaletteSubsystem>() : nullptr)
	{
		Palette->OnPaletteChanged.AddUniqueDynamic(this, &USKKBBox::HandlePaletteChanged);
	}

	Leaf = SNew(SSKKBPlateLeaf).Brush(&Brush);
	Leaf->OnTickPlate = [WeakThis = TWeakObjectPtr<USKKBBox>(this)](const FVector2D& LocalSize, float DeltaSeconds)
	{
		if (USKKBBox* Box = WeakThis.Get())
		{
			Box->TickPlate(LocalSize, DeltaSeconds);
		}
	};
	ContentHolder = SNew(SBorder)
		.BorderImage(FStyleDefaults::GetNoBrush())
		.Padding(Padding)
		.ColorAndOpacity(CurrentContentColor)
		[
			GetContent() ? GetContent()->TakeWidget() : SNullWidget::NullWidget
		];
	bMaterialStale = true;

	return SNew(SOverlay)
		+ SOverlay::Slot()[Leaf.ToSharedRef()]
		+ SOverlay::Slot()[ContentHolder.ToSharedRef()];
}

void USKKBBox::OnSlotAdded(UPanelSlot* InSlot)
{
	ApplyChildShear();
	if (ContentHolder)
	{
		ContentHolder->SetContent(InSlot->Content ? InSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}
}

void USKKBBox::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (ContentHolder)
	{
		ContentHolder->SetContent(SNullWidget::NullWidget);
	}
}

void USKKBBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Leaf.Reset();
	ContentHolder.Reset();
}

#if WITH_EDITOR
const FText USKKBBox::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "SKKB");
}

void USKKBBox::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	const auto* MemberNode = PropertyChangedEvent.PropertyChain.GetHead();
	const auto* StateNode = MemberNode ? MemberNode->GetNextNode() : nullptr;
	if (StateNode && PropertyChangedEvent.Property && MemberNode->GetValue()->GetFName() == GET_MEMBER_NAME_CHECKED(USKKBBox, States))
	{
		const int64 StateValue = StaticEnum<ESKKBUIState>()->GetValueByNameString(StateNode->GetValue()->GetName());
		if (StateValue != INDEX_NONE)
		{
			SKKBBox::SeedOverride(Look, States, static_cast<ESKKBUIState>(StateValue), PropertyChangedEvent.Property->GetFName());
		}
	}
	Super::PostEditChangeChainProperty(PropertyChangedEvent);
}
#endif

#undef LOCTEXT_NAMESPACE

void SKKBBoxState::SnapTree(const UWidgetTree& Tree, ESKKBUIState State)
{
	Tree.ForEachWidget([State](UWidget* Widget)
	{
		if (USKKBBox* Box = Cast<USKKBBox>(Widget))
		{
			Box->SnapToState(State);
		}
	});
}

void SKKBBoxState::SnapSubtree(UWidget& Root, ESKKBUIState State)
{
	const auto Snap = [State](UWidget* Widget)
	{
		if (USKKBBox* Box = Cast<USKKBBox>(Widget))
		{
			Box->SnapToState(State);
		}
		else if (const UUserWidget* User = Cast<UUserWidget>(Widget))
		{
			if (User->WidgetTree)
			{
				SnapTree(*User->WidgetTree, State);
			}
		}
	};
	Snap(&Root);
	UWidgetTree::ForWidgetAndChildren(&Root, Snap);
}

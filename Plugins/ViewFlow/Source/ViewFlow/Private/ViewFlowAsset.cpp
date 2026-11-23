#include "ViewFlowAsset.h"

#include "Misc/DataValidation.h"

namespace
{
	const FName AnyView(TEXT("Any"));

	FPropertyTextFName MakeOption(const FName Id)
	{
		FPropertyTextFName Option;
		Option.ValueString = Id;
		Option.DisplayName = FText::FromName(Id);
		return Option;
	}
}

FTransform FViewFlowMenuScene::GetSubjectAnchor() const
{
	return FTransform(FRotator(0.0, SubjectYaw, 0.0), SubjectLocation);
}

const FViewFlowView* UViewFlowAsset::FindView(const FName Id) const
{
	return Views.FindByPredicate([Id](const FViewFlowView& View) { return View.Id == Id; });
}

FViewFlowResolvedTransition UViewFlowAsset::ResolveTransition(const FName From, const FName To) const
{
	const FViewFlowTransition* Best = nullptr;
	int32 BestSpecificity = -1;
	for (const FViewFlowTransition& Rule : Transitions)
	{
		const bool bFromAny = Rule.From == AnyView;
		const bool bToAny = Rule.To == AnyView;
		if ((!bFromAny && Rule.From != From) || (!bToAny && Rule.To != To))
		{
			continue;
		}
		const int32 Specificity = (bFromAny ? 0 : 1) + (bToAny ? 0 : 1);
		if (Specificity > BestSpecificity)
		{
			Best = &Rule;
			BestSpecificity = Specificity;
		}
	}

	FViewFlowResolvedTransition Resolved;
	Resolved.From = From;
	Resolved.To = To;
	Resolved.DurationSec = Defaults.DurationSec;
	Resolved.Ease = Defaults.Ease;
	Resolved.CoverWindow = Defaults.CoverWindow;
	if (Best)
	{
		if (Best->bOverride_DurationSec)
		{
			Resolved.DurationSec = Best->DurationSec;
		}
		if (Best->bOverride_Ease)
		{
			Resolved.Ease = Best->Ease;
		}
		if (Best->bOverride_CoverWindow)
		{
			Resolved.CoverWindow = Best->CoverWindow;
		}
		Resolved.Events = Best->Events;
	}
	return Resolved;
}

TArray<FPropertyTextFName> UViewFlowAsset::GetViewOptions() const
{
	TArray<FPropertyTextFName> Options;
	Options.Reserve(Views.Num());
	for (const FViewFlowView& View : Views)
	{
		Options.Add(MakeOption(View.Id));
	}
	return Options;
}

TArray<FPropertyTextFName> UViewFlowAsset::GetViewOrAnyOptions() const
{
	TArray<FPropertyTextFName> Options = GetViewOptions();
	Options.Add(MakeOption(AnyView));
	return Options;
}

#if WITH_EDITOR
EDataValidationResult UViewFlowAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
	const auto Report = [&Context, &Result](const FString& Message)
	{
		Context.AddError(FText::FromString(Message));
		Result = EDataValidationResult::Invalid;
	};

	TSet<FName> SeenIds;
	for (const FViewFlowView& View : Views)
	{
		if (SeenIds.Contains(View.Id))
		{
			Report(FString::Printf(TEXT("Duplicate view Id '%s'."), *View.Id.ToString()));
		}
		SeenIds.Add(View.Id);
	}

	if (!FindView(StartView))
	{
		Report(FString::Printf(TEXT("Start View '%s' is not a view."), *StartView.ToString()));
	}
	for (const FViewFlowView& View : Views)
	{
		if (!View.NextView.IsNone() && !FindView(View.NextView))
		{
			Report(FString::Printf(TEXT("View '%s': Next View '%s' is not a view."), *View.Id.ToString(), *View.NextView.ToString()));
		}
	}
	for (const FViewFlowTransition& Rule : Transitions)
	{
		for (const FName Name : { Rule.From, Rule.To })
		{
			if (Name != AnyView && !FindView(Name))
			{
				Report(FString::Printf(TEXT("Transition '%s' to '%s': '%s' is not a view."), *Rule.From.ToString(), *Rule.To.ToString(), *Name.ToString()));
			}
		}
	}
	return Result;
}
#endif

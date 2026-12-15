#include "UI/Box/SKKBBoxLook.h"

float FSKKBBoxLook::GetEffectiveSlantDeg(float ProfileSlantDeg) const
{
	if (!bSlanted)
	{
		return 0.f;
	}
	return bOverrideSlantDeg ? SlantDeg : ProfileSlantDeg;
}

void FSKKBBoxStateOverride::ApplyTo(FSKKBBoxLook& Look) const
{
	if (bOverride_Offset) Look.Offset = Offset;
	if (bOverride_Fill) Look.Fill = Fill;
	if (bOverride_SelectionFill) Look.SelectionFill = SelectionFill;
	if (bOverride_SelectionLead) Look.SelectionLead = SelectionLead;
	if (bOverride_Stripes) Look.Stripes = Stripes;
	if (bOverride_Border) Look.Border = Border;
	if (bOverride_OuterGlow) Look.OuterGlow = OuterGlow;
	if (bOverride_InnerGlow) Look.InnerGlow = InnerGlow;
	if (bOverride_Underline) Look.Underline = Underline;
	if (bOverride_Brackets) Look.Brackets = Brackets;
	if (bOverride_Content) Look.Content = Content;
	if (bOverride_Visible) Look.bVisible = bVisible;
}

FSKKBBoxLook SKKBBox::ResolveLook(const FSKKBBoxLook& DefaultLook, const FSKKBBoxStates& States, ESKKBUIState State)
{
	FSKKBBoxLook Look = DefaultLook;
	switch (State)
	{
	case ESKKBUIState::Focus:
		States.Focus.ApplyTo(Look);
		break;
	case ESKKBUIState::Active:
		States.Active.ApplyTo(Look);
		break;
	case ESKKBUIState::Disabled:
		States.Disabled.ApplyTo(Look);
		break;
	case ESKKBUIState::DisabledFocus:
		States.Disabled.ApplyTo(Look);
		States.DisabledFocus.ApplyTo(Look);
		break;
	default:
		break;
	}
	return Look;
}

#if WITH_EDITOR
void SKKBBox::SeedOverride(const FSKKBBoxLook& DefaultLook, FSKKBBoxStates& States, ESKKBUIState State, FName OverrideFlag)
{
	FSKKBBoxStateOverride* Override = nullptr;
	switch (State)
	{
	case ESKKBUIState::Focus: Override = &States.Focus; break;
	case ESKKBUIState::Active: Override = &States.Active; break;
	case ESKKBUIState::Disabled: Override = &States.Disabled; break;
	case ESKKBUIState::DisabledFocus: Override = &States.DisabledFocus; break;
	default: return;
	}

	const UScriptStruct* OverrideStruct = FSKKBBoxStateOverride::StaticStruct();
	const FBoolProperty* Flag = CastField<FBoolProperty>(OverrideStruct->FindPropertyByName(OverrideFlag));
	FString ValueName = OverrideFlag.ToString();
	if (!Flag || !Flag->GetPropertyValue_InContainer(Override) || !ValueName.RemoveFromStart(TEXT("bOverride_")))
	{
		return;
	}

	const FProperty* Value = OverrideStruct->FindPropertyByName(*ValueName);
	if (!Value)
	{
		Value = OverrideStruct->FindPropertyByName(*(TEXT("b") + ValueName));
	}
	const FProperty* LookValue = Value ? FSKKBBoxLook::StaticStruct()->FindPropertyByName(Value->GetFName()) : nullptr;
	const FSKKBBoxStateOverride Untouched;
	if (!LookValue || !LookValue->SameType(Value) || !Value->Identical_InContainer(Override, &Untouched))
	{
		return;
	}

	const FSKKBBoxLook LevelBefore = ResolveLook(DefaultLook, States, State == ESKKBUIState::DisabledFocus ? ESKKBUIState::Disabled : ESKKBUIState::Default);
	Value->CopyCompleteValue(Value->ContainerPtrToValuePtr<void>(Override), LookValue->ContainerPtrToValuePtr<void>(&LevelBefore));
}
#endif

#include "Audio/SKKBSfxProfile.h"

#include "UI/Palette/ThemePaletteSettings.h"
#include "Delivery/Round/DeliveryTags.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#include "UObject/UnrealType.h"
#endif

const USKKBSfxProfile& USKKBSfxProfile::Get()
{
	const USKKBSfxProfile* Profile = GetDefault<UThemePaletteSettings>()->SfxProfile.LoadSynchronous();
	return Profile ? *Profile : *GetDefault<USKKBSfxProfile>();
}

TOptional<FSKKBCargoTypeSfx> USKKBSfxProfile::ResolveCargoSounds(FGameplayTag Type) const
{
	if (!Type.IsValid())
	{
		return {};
	}
	const FSKKBCargoTypeSfx* Own = CargoTypes.Find(Type);
	const FSKKBCargoTypeSfx* Shared = CargoTypes.Find(DeliveryTags::CargoTypeNormal);
	if (!Own && !Shared)
	{
		return {};
	}
	FSKKBCargoTypeSfx Result = Own ? *Own : *Shared;
	if (Own && Shared && Own != Shared)
	{
		const auto Inherit = [&](auto Member)
		{
			if (!(Result.*Member).Sound)
			{
				Result.*Member = Shared->*Member;
			}
		};
		Inherit(&FSKKBCargoTypeSfx::Pickup);
		Inherit(&FSKKBCargoTypeSfx::CarryLoop);
		Inherit(&FSKKBCargoTypeSfx::RuleArmed);
		Inherit(&FSKKBCargoTypeSfx::WarningStart);
		Inherit(&FSKKBCargoTypeSfx::WarningTick);
		Inherit(&FSKKBCargoTypeSfx::WarningClear);
		Inherit(&FSKKBCargoTypeSfx::Failed);
		Inherit(&FSKKBCargoTypeSfx::Delivered);
		Inherit(&FSKKBCargoTypeSfx::Launched);
		Inherit(&FSKKBCargoTypeSfx::ShotFlightLoop);
		Inherit(&FSKKBCargoTypeSfx::ShotHit);
		Inherit(&FSKKBCargoTypeSfx::ShotMissed);
	}
	return Result;
}

bool FSKKBSfx::CanPlayOneShot() const
{
	return Sound && !Sound->IsLooping();
}

bool USKKBSfxProfile::HasSeedFullGrownCue(FGameplayTag Type) const
{
	return Cargo.SeedFullGrown.CanPlayOneShot() && ResolveCargoSounds(Type).IsSet();
}

#if WITH_EDITOR
namespace
{
void ValidateProperty(const FProperty* Property, const void* Value, const FString& Path, FDataValidationContext& Context, bool& bOutInvalid);

void ValidateStruct(const UStruct* Struct, const void* Data, const FString& Path, FDataValidationContext& Context, bool& bOutInvalid)
{
	for (TFieldIterator<FProperty> It(Struct); It; ++It)
	{
		const FString Name = Path.IsEmpty() ? It->GetName() : Path + TEXT(".") + It->GetName();
		ValidateProperty(*It, It->ContainerPtrToValuePtr<void>(Data), Name, Context, bOutInvalid);
	}
}

void Report(const FString& Path, const TCHAR* Problem, FDataValidationContext& Context, bool& bOutInvalid)
{
	bOutInvalid = true;
	Context.AddError(FText::FromString(FString::Printf(TEXT("%s: %s"), *Path, Problem)));
}

void ValidateProperty(const FProperty* Property, const void* Value, const FString& Path, FDataValidationContext& Context, bool& bOutInvalid)
{
	if (const FStructProperty* StructProperty = CastField<FStructProperty>(Property))
	{
		if (StructProperty->Struct == FSKKBSfx::StaticStruct())
		{
			const USoundBase* Sound = static_cast<const FSKKBSfx*>(Value)->Sound;
			if (Sound && Sound->IsLooping())
			{
				Report(Path, TEXT("a looping sound is in a one-shot slot"), Context, bOutInvalid);
			}
		}
		else if (StructProperty->Struct == FSKKBSfxLoop::StaticStruct())
		{
			const USoundBase* Sound = static_cast<const FSKKBSfxLoop*>(Value)->Sound;
			if (Sound && !Sound->IsLooping())
			{
				Report(Path, TEXT("a non-looping sound is in a loop slot"), Context, bOutInvalid);
			}
		}
		else
		{
			ValidateStruct(StructProperty->Struct, Value, Path, Context, bOutInvalid);
		}
	}
	else if (const FMapProperty* MapProperty = CastField<FMapProperty>(Property))
	{
		FScriptMapHelper Map(MapProperty, Value);
		for (FScriptMapHelper::FIterator It = Map.CreateIterator(); It; ++It)
		{
			FString Key;
			MapProperty->KeyProp->ExportText_Direct(Key, Map.GetKeyPtr(It), Map.GetKeyPtr(It), nullptr, PPF_None);
			ValidateProperty(MapProperty->ValueProp, Map.GetValuePtr(It), FString::Printf(TEXT("%s[%s]"), *Path, *Key), Context, bOutInvalid);
		}
	}
}
}

EDataValidationResult USKKBSfxProfile::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	bool bInvalid = false;
	ValidateStruct(GetClass(), this, TEXT(""), Context, bInvalid);
	if (bInvalid)
	{
		return EDataValidationResult::Invalid;
	}
	return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif

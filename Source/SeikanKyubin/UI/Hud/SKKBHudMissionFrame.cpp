#include "UI/Hud/SKKBHudMissionFrame.h"

#include "Delivery/Orders/CargoRule.h"
#include "Delivery/Orders/CargoTypeDefinition.h"
#include "Delivery/Orders/DeliveryOrder.h"
#include "Delivery/Orders/MinSpeedRule.h"
#include "Delivery/Orders/SeedRule.h"
#include "UI/Hud/SKKBHudOrderFrame.h"

namespace
{
	struct FConditionLook
	{
		float Condition01 = 1.f;
		bool bWarn = false;
		bool bFailed = false;
	};

	FConditionLook ReadConditionLook(const UCargoRule& Rule, float TimeWarnFraction)
	{
		FConditionLook Look;
		const FHudSpeedRequirement Requirement = Rule.HudRequirement();
		Look.bFailed = Requirement.bFailed;
		if (const USeedRule* Seed = Cast<USeedRule>(&Rule))
		{
			Look.Condition01 = Seed->Progress01();
		}
		else if (Requirement.TimeLeftS.IsSet())
		{
			Look.Condition01 = Requirement.TimeLimitS > 0.f ? FMath::Clamp(*Requirement.TimeLeftS / Requirement.TimeLimitS, 0.f, 1.f) : 0.f;
			Look.bWarn = Look.Condition01 < TimeWarnFraction;
		}
		else if (Requirement.GraceLeftS.IsSet())
		{
			const UMinSpeedRule* MinSpeed = Cast<UMinSpeedRule>(&Rule);
			Look.Condition01 = MinSpeed && MinSpeed->GraceSeconds > 0.f ? FMath::Clamp(*Requirement.GraceLeftS / MinSpeed->GraceSeconds, 0.f, 1.f) : 1.f;
			Look.bWarn = true;
		}
		if (Look.bFailed)
		{
			Look.Condition01 = 0.f;
		}
		return Look;
	}

	/** The scale an average speed objective reads on: the speed meter's maximum, or the target without one. */
	float AverageSpeedScale(const UDeliveryOrder& Order, float MeterMaxSpeedMs)
	{
		return MeterMaxSpeedMs > 0.f ? MeterMaxSpeedMs : Order.GetTargetSpeedMs();
	}

	float ReadRank01(const UDeliveryOrder& Order, float MeterMaxSpeedMs)
	{
		const bool bAverage = Order.GetObjective() == EOrderObjective::AverageSpeed;
		if (Order.IsObjectiveAchieved() && !bAverage)
		{
			return 1.f;
		}
		const float Target = Order.GetTargetSpeedMs();
		if (Target <= 0.f)
		{
			return 0.f;
		}
		switch (Order.GetObjective())
		{
		case EOrderObjective::MaxSpeed:
			return FMath::Clamp(Order.GetSpeedRecordMs() / Target, 0.f, 1.f);
		case EOrderObjective::AverageSpeed:
			return FMath::Clamp(static_cast<float>(Order.GetAverageSpeedMs()) / AverageSpeedScale(Order, MeterMaxSpeedMs), 0.f, 1.f);
		default:
			return 0.f;
		}
	}

	float ReadRankTarget01(const UDeliveryOrder& Order, float MeterMaxSpeedMs)
	{
		const float Target = Order.GetTargetSpeedMs();
		if (Order.GetObjective() != EOrderObjective::AverageSpeed || Target <= 0.f)
		{
			return 1.f;
		}
		return FMath::Clamp(Target / AverageSpeedScale(Order, MeterMaxSpeedMs), 0.f, 1.f);
	}
}

FSKKBHudMissionFrame SKKBHudMission::Build(const UDeliveryOrder* Carried, float TimeWarnFraction, float MeterMaxSpeedMs)
{
	FSKKBHudMissionFrame Frame;
	if (!Carried || (!Carried->GetRule() && Carried->GetObjective() == EOrderObjective::None))
	{
		return Frame;
	}
	Frame.bVisible = true;
	if (const UCargoTypeDefinition* Cargo = Carried->GetCargoType())
	{
		Frame.CargoIcon = Cargo->HudIcon;
		Frame.CargoColour = Cargo->HudColour;
	}
	if (const UCargoRule* Rule = Carried->GetRule())
	{
		const FConditionLook Look = ReadConditionLook(*Rule, TimeWarnFraction);
		Frame.bHasRule = true;
		Frame.Condition01 = Look.Condition01;
		Frame.bWarn = Look.bWarn;
		Frame.bFailed = Look.bFailed;
		Frame.ConditionText = SKKBHudOrder::ConditionText(*Carried);
		Frame.RuleIcon = Rule->Hud.Icon;
	}
	Frame.Objective = Carried->GetObjective();
	if (Frame.HasRank())
	{
		Frame.Rank01 = ReadRank01(*Carried, MeterMaxSpeedMs);
		Frame.RankTarget01 = ReadRankTarget01(*Carried, MeterMaxSpeedMs);
		Frame.bRankReached = Carried->IsObjectiveAchieved();
		Frame.bObjectiveCleared = Frame.Objective == EOrderObjective::MaxSpeed && Frame.bRankReached;
		Frame.TargetSpeed = FMath::FloorToInt32(Carried->GetTargetSpeedMs());
	}
	return Frame;
}

float SKKBHudMission::RankX(int32 Index, int32 Count, float RankTarget01)
{
	return Count > 0 ? Middle + HalfWidth * RankTarget01 * static_cast<float>(Index + 1) / static_cast<float>(Count) : Middle;
}

FText SKKBHudMission::HintText(EOrderObjective Objective, const FSKKBHudMissionHintFormats& Formats, int32 TargetSpeed, bool bCleared)
{
	if (bCleared && Objective != EOrderObjective::None)
	{
		return Formats.Cleared;
	}
	switch (Objective)
	{
	case EOrderObjective::MaxSpeed:
		return FText::Format(Formats.MaxSpeed, FText::AsNumber(TargetSpeed, &FNumberFormattingOptions::DefaultNoGrouping()));
	case EOrderObjective::AverageSpeed:
		return FText::Format(Formats.AverageSpeed, FText::AsNumber(TargetSpeed, &FNumberFormattingOptions::DefaultNoGrouping()));
	case EOrderObjective::ShootingGate:
		return FText::Format(Formats.ShootingGate, FText::AsNumber(TargetSpeed, &FNumberFormattingOptions::DefaultNoGrouping()));
	default:
		return FText::GetEmpty();
	}
}

bool SKKBHudMission::IsClearedShown(bool bObjectiveCleared, float HintShownSeconds, float MinHintSeconds)
{
	return bObjectiveCleared && HintShownSeconds >= MinHintSeconds;
}

bool SKKBHudMission::IsHintFlashOn(float ElapsedS, int32 Count, float PeriodS)
{
	return PeriodS > 0.f && ElapsedS >= 0.f && ElapsedS < Count * PeriodS && FMath::Fmod(ElapsedS, PeriodS) < PeriodS * 0.5f;
}

UTexture2D* SKKBHudMission::ObjectiveIcon(EOrderObjective Objective, const FSKKBHudMissionObjectiveIcons& Icons)
{
	switch (Objective)
	{
	case EOrderObjective::MaxSpeed:
		return Icons.MaxSpeed;
	case EOrderObjective::AverageSpeed:
		return Icons.AverageSpeed;
	case EOrderObjective::ShootingGate:
		return Icons.ShootingGate;
	default:
		return nullptr;
	}
}

int32 SKKBHudMission::RankLabelIndex(int32 Rank, int32 ShownRanks, int32 LadderSize)
{
	return LadderSize - ShownRanks + Rank;
}

int32 SKKBHudMission::ReachedRanks(float Rank01, float RankTarget01, bool bRankReached, int32 Count)
{
	if (bRankReached)
	{
		return Count;
	}
	int32 Reached = 0;
	while (Reached + 1 < Count && Rank01 >= RankTarget01 * static_cast<float>(Reached + 1) / static_cast<float>(Count))
	{
		++Reached;
	}
	return Reached;
}

SKKBHudMission::FMarkerCentres SKKBHudMission::MarkerCentres(float Condition01, float Rank01, bool bHasRank)
{
	const float CargoEnd = Middle - HalfWidth * FMath::Clamp(Condition01, 0.f, 1.f);
	if (!bHasRank)
	{
		return { CargoEnd, Middle };
	}
	const float RankEnd = Middle + HalfWidth * FMath::Clamp(Rank01, 0.f, 1.f);
	const float Push = FMath::Max(0.f, (2.f * MarkerRadius - (RankEnd - CargoEnd)) * 0.5f);
	return { CargoEnd - Push, RankEnd + Push };
}

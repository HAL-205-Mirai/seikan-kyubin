#include "ViewFlowMath.h"

namespace
{
	float InOutPower(const float U, const float Power)
	{
		return U < 0.5f ? 0.5f * FMath::Pow(2.f * U, Power) : 1.f - 0.5f * FMath::Pow(2.f - 2.f * U, Power);
	}
}

float ViewFlowMath::Ease(const EViewFlowEase Kind, const float U)
{
	const float Clamped = FMath::Clamp(U, 0.f, 1.f);
	switch (Kind)
	{
	case EViewFlowEase::CubicInOut:
		return InOutPower(Clamped, 3.f);
	case EViewFlowEase::QuintInOut:
		return InOutPower(Clamped, 5.f);
	case EViewFlowEase::Linear:
	default:
		return Clamped;
	}
}

float ViewFlowMath::CoverAt(const float FromCover, const float ToCover, const float U, const FVector2D& Window)
{
	const double WindowLength = Window.Y - Window.X;
	const double InWindow = WindowLength > 0.0 ? (U - Window.X) / WindowLength : (U >= Window.X ? 1.0 : 0.0);
	const float Progress = Ease(EViewFlowEase::CubicInOut, static_cast<float>(InWindow));
	// Not Lerp: this form returns ToCover exactly at Progress 1, which the cover-boundary check relies on.
	return (1.f - Progress) * FromCover + Progress * ToCover;
}

float ViewFlowMath::IrisRadius(const FVector2D& CenterPx, const FVector2D& ViewSizePx, const float Cover)
{
	const double FarthestX = FMath::Max(FMath::Abs(CenterPx.X), FMath::Abs(CenterPx.X - ViewSizePx.X));
	const double FarthestY = FMath::Max(FMath::Abs(CenterPx.Y), FMath::Abs(CenterPx.Y - ViewSizePx.Y));
	return static_cast<float>((1.f - Cover) * FMath::Sqrt(FarthestX * FarthestX + FarthestY * FarthestY));
}

FTransform ViewFlowMath::YawOnlyAnchor(const FVector& Location, const FRotator& Rotation)
{
	return FTransform(FRotator(0.0, Rotation.Yaw, 0.0), Location);
}

FTransform ViewFlowMath::RelocationDelta(const FTransform& Current, const FTransform& Target)
{
	return Current.Inverse() * Target;
}

FTransform ViewFlowMath::MenuLevelTransform(const FTransform& SubjectAnchor, const FTransform& Home)
{
	return SubjectAnchor.Inverse() * Home;
}

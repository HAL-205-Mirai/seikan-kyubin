#include "SKKBShootingGateVisualizer.h"

#include "Delivery/World/ShootingGate.h"
#include "Delivery/World/ShootingGateTuning.h"
#include "SceneManagement.h"

namespace
{
	constexpr int32 CircleSides = 24;
	constexpr float LineThicknessPx = 2.f;
	constexpr float NoDepthBias = 0.f;
	constexpr bool bThicknessInScreenSpace = true;
}

void FSKKBShootingGateVisualizer::DrawVisualization(const UActorComponent* Component, const FSceneView* View,
	FPrimitiveDrawInterface* PDI)
{
	const AShootingGate* Gate = Component ? Cast<AShootingGate>(Component->GetOwner()) : nullptr;
	if (!Gate || !Gate->Tuning)
	{
		return;
	}

	const FVector Centre = Gate->GetActorLocation();
	const FVector Right = Gate->GetActorRightVector();
	const FVector Up = Gate->GetActorUpVector();

	DrawWireSphere(PDI, FTransform(Gate->GetActorQuat(), Centre), FLinearColor(0.1f, 0.8f, 1.0f), Gate->Tuning->FieldRadiusCm,
		CircleSides, SDPG_World, LineThicknessPx, NoDepthBias, bThicknessInScreenSpace);
	DrawCircle(PDI, Centre, Right, Up, FLinearColor(1.0f, 0.9f, 0.1f), Gate->Tuning->OpeningRadiusCm, CircleSides, SDPG_World,
		LineThicknessPx, NoDepthBias, bThicknessInScreenSpace);
}

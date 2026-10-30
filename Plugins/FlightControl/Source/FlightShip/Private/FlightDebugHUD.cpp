#include "FlightDebugHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "FlightDebugText.h"
#include "FlightShipPawn.h"

void AFlightDebugHUD::ToggleFlightDebug()
{
	bShowFlightDebug = !bShowFlightDebug;
}

bool AFlightDebugHUD::ShouldDrawFlightDebug() const
{
	return bShowFlightDebug && Cast<AFlightShipPawn>(GetOwningPawn()) != nullptr;
}

void AFlightDebugHUD::DrawHUD()
{
	Super::DrawHUD();

	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (!ShouldDrawFlightDebug() || !Font || !Canvas)
	{
		return;
	}
	const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwningPawn());

	const TArray<FFlightDebugLine> Lines = FlightDebugText::Lines(
		Ship->GetTelemetry(), Ship->GetBodyParams(), Ship->GetActorLocation(), Ship->GetActorRotation(), Ship->GetFlightVelocity());
	float Y = 16.f;
	const float LineHeight = Font->GetMaxCharHeight() + 2.f;
	for (const FFlightDebugLine& Line : Lines)
	{
		FCanvasTextItem Item(FVector2D(16.f, Y), FText::FromString(Line.Text), Font, FLinearColor(Line.Color));
		Item.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(Item);
		Y += LineHeight;
	}
}

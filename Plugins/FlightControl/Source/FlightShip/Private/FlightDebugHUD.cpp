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

	const AFlightShipPawn* Ship = Cast<AFlightShipPawn>(GetOwningPawn());
	UFont* Font = GEngine ? GEngine->GetSmallFont() : nullptr;
	if (!bShowFlightDebug || !Ship || !Font || !Canvas)
	{
		return;
	}

	const TArray<FString> Lines = FlightDebugText::Lines(
		Ship->GetTelemetry(), Ship->GetActorLocation(), Ship->GetActorRotation(), Ship->GetFlightVelocity());
	float Y = 16.f;
	const float LineHeight = Font->GetMaxCharHeight() + 2.f;
	for (const FString& Line : Lines)
	{
		FCanvasTextItem Item(FVector2D(16.f, Y), FText::FromString(Line), Font, FLinearColor::White);
		Item.EnableShadow(FLinearColor::Black);
		Canvas->DrawItem(Item);
		Y += LineHeight;
	}
}

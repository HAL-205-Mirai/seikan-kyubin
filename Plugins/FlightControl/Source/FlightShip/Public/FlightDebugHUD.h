#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FlightDebugHUD.generated.h"

/**
 * The test map's debug panel: FlightDebugText's lines in the top-left corner while the owning pawn is a flight ship.
 * Only the test game mode uses it; a game brings its own HUD and player controller.
 */
UCLASS()
class FLIGHTSHIP_API AFlightDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	/** Whether the panel is drawn; AFlightTestPlayerController toggles it with Tab or the pad's View button. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Flight|Debug")
	bool bShowFlightDebug = true;

	UFUNCTION(BlueprintCallable, Category = "Flight|Debug")
	void ToggleFlightDebug();

	/** True when the panel is on and the HUD's owning pawn is a flight ship. */
	bool ShouldDrawFlightDebug() const;

	virtual void DrawHUD() override;
};

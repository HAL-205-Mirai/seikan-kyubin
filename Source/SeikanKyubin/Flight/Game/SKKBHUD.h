#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SKKBHUD.generated.h"

/** Draws each near planet's attributes beside it on the HUD canvas, so the text is part of the game frame. */
UCLASS()
class SEIKANKYUBIN_API ASKKBHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};

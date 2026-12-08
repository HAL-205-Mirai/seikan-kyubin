#pragma once

#include "CoreMinimal.h"
#include "UI/FlightHUDWidget.h"
#include "SKKBFlightHUDWidget.generated.h"

/** The flight HUD whose font roles are the text roles of the style profile: a role's text takes that role's family and typeface. */
UCLASS()
class SEIKANKYUBIN_API USKKBFlightHUDWidget : public UFlightHUDWidget
{
	GENERATED_BODY()

public:
	virtual FSlateFontInfo WithRoleFace(FSlateFontInfo FontInfo, FName Role) const override;

	/** Plays the Hud slot of the SFX profile that belongs to Sound. */
	void PlayHudSound(EHudSound Sound) const;

	/** No role, then every text role of the style profile: the options of each font role on the HUD. */
	UFUNCTION()
	static TArray<FName> GetFontRoleNames();

protected:
	virtual void NativeOnInitialized() override;
};

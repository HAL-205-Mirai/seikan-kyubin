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

	/** No role, then every text role of the style profile: the options of each font role on the HUD. */
	UFUNCTION()
	static TArray<FName> GetFontRoleNames();
};

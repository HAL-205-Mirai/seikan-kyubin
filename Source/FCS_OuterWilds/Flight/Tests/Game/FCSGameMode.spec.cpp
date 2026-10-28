#include "Misc/AutomationTest.h"
#include "Flight/Game/FCSGameMode.h"
#include "Flight/Game/FCSPlayerController.h"
#include "GameFramework/GameModeBase.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FFCSGameModeSpec, "FCS.Flight.Game.FCSGameMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FFCSGameModeSpec)

void FFCSGameModeSpec::Define()
{
	It("spawns the pause-menu player controller by default", [this]()
	{
		TestTrue(TEXT("game mode"), GetDefault<AFCSGameMode>()->PlayerControllerClass == AFCSPlayerController::StaticClass());
	});

	It("makes BP_FCSGameMode spawn BP_FCSPlayerController", [this]()
	{
		const UClass* ModeClass = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Flight/BP_FCSGameMode.BP_FCSGameMode_C"));
		if (TestNotNull(TEXT("BP_FCSGameMode"), ModeClass))
		{
			const UClass* PCClass = GetDefault<AGameModeBase>(ModeClass)->PlayerControllerClass;
			TestTrue(*FString::Printf(TEXT("player controller %s"), *GetPathNameSafe(PCClass)),
				PCClass && PCClass->GetPathName().EndsWith(TEXT("BP_FCSPlayerController_C")));
		}
	});
}

#endif

#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Flight/Game/SKKBGameMode.h"
#include "Flight/Game/SKKBPlayerController.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBGameModeSpec, "SKKB.Flight.Game.SKKBGameMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBGameModeSpec)

void FSKKBGameModeSpec::Define()
{
	It("spawns the pause-menu player controller by default", [this]()
	{
		TestTrue(TEXT("game mode"), GetDefault<ASKKBGameMode>()->PlayerControllerClass == ASKKBPlayerController::StaticClass());
	});

	It("makes BP_SKKBGameMode spawn BP_SKKBPlayerController", [this]()
	{
		const UClass* ModeClass = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Flight/BP_SKKBGameMode.BP_SKKBGameMode_C"));
		if (TestNotNull(TEXT("BP_SKKBGameMode"), ModeClass))
		{
			const UClass* PCClass = GetDefault<AGameModeBase>(ModeClass)->PlayerControllerClass;
			TestTrue(*FString::Printf(TEXT("player controller %s"), *GetPathNameSafe(PCClass)),
				PCClass && PCClass->GetPathName().EndsWith(TEXT("BP_SKKBPlayerController_C")));
		}
	});

	It("is the game mode of L_SolarSystem", [this]()
	{
		UWorld* World = LoadObject<UWorld>(nullptr, TEXT("/Game/World/L_SolarSystem.L_SolarSystem"));
		if (TestNotNull(TEXT("L_SolarSystem"), World))
		{
			UClass* GameMode = World->GetWorldSettings()->DefaultGameMode;
			if (TestNotNull(TEXT("world settings game mode override"), GameMode))
			{
				TestEqualSensitive(TEXT("game mode class"), GameMode->GetPathName(),
					FString(TEXT("/Game/Flight/BP_SKKBGameMode.BP_SKKBGameMode_C")));
			}
		}
	});
}

#endif

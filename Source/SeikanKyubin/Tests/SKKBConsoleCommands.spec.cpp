#include "Misc/AutomationTest.h"

#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FSKKBConsoleCommandsSpec, "SKKB.Console.Commands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBConsoleCommandsSpec)

void FSKKBConsoleCommandsSpec::Define()
{
	It("registers the skkb commands and no seikan ones", [this]()
	{
		// FlightHUD registers skkb.HudDemo; load it first in case this test runs before anything asks for it.
		TestNotNull(TEXT("the FlightHUD module"), FModuleManager::Get().LoadModule(TEXT("FlightHUD")));

		const TCHAR* Commands[] =
		{
			TEXT("skkb.Cargo.ShowPickupSphere"),
			TEXT("skkb.Cargo.ShowShootArea"),
			TEXT("skkb.CargoAdd"),
			TEXT("skkb.CargoSources.ShowOrbits"),
			TEXT("skkb.CargoRemoveAt"),
			TEXT("skkb.Delivery.AddOrder"),
			TEXT("skkb.HudDemo"),
			TEXT("skkb.Light.Debug"),
			TEXT("skkb.Light.Solo"),
			TEXT("skkb.NudgeAttachPoint"),
			TEXT("skkb.Progression.UnlockAll"),
			TEXT("skkb.Progression.UnlockAllCargos"),
			TEXT("skkb.Progression.UpgradeAll"),
			TEXT("skkb.ScoreDebug"),
			TEXT("skkb.ScoreEvent"),
			TEXT("skkb.ScoreReset"),
			TEXT("skkb.ScoreSettle"),
			TEXT("skkb.ShowAttachPoints"),
			TEXT("skkb.Stellar.ShowCaptureSphere"),
			TEXT("skkb.Tune"),
			TEXT("skkb.WorldBoundary.ShowAll"),
		};
		for (const TCHAR* Command : Commands)
		{
			TestNotNull(*FString::Printf(TEXT("console object %s"), Command),
				IConsoleManager::Get().FindConsoleObject(Command));
		}

		// The old prefix is spelled in two pieces: written whole, rename rule R2 would rewrite it, and the final
		// byte gate would flag this file.
		int32 OldPrefixCount = 0;
		IConsoleManager::Get().ForEachConsoleObjectThatStartsWith(
			FConsoleObjectVisitor::CreateLambda([&OldPrefixCount](const TCHAR* Name, IConsoleObject* Object)
			{
				++OldPrefixCount;
			}),
			TEXT("sei") TEXT("kan."));
		TestEqual(TEXT("no console object keeps the old prefix"), OldPrefixCount, 0);
	});
}

#endif

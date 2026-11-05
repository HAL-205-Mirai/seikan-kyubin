// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SeikanKyubin : ModuleRules
{
	public SeikanKyubin(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Lets module files include each other as "Flight/<File>.h".
		PublicIncludePaths.Add(ModuleDirectory);

		// FlightCore/FlightShip: the ship's public header includes FlightShipPawn.h, so the flight plugin's modules are
		// part of this module's public interface. FlightHUD: UFlightHudDataSource feeds the HUD.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Niagara", "FlightCore", "FlightShip", "FlightHUD" });

		// Chaos: async physics tick body handle. PhysicsCore: runtime physical material.
		// Slate/SlateCore: the pause menu's C++-built widget tree.
		// GameplayTags/DeveloperSettings: Enhanced Input's user-settings headers (key rebinding).
		PrivateDependencyModuleNames.AddRange(new string[] { "Chaos", "PhysicsCore", "Slate", "SlateCore", "GameplayTags", "DeveloperSettings", "RHI", "ProceduralMeshComponent" });

		// UnrealEd: the ship's PIE automation tests (SeikanShipModulePIE and SeikanShipPauseMenuPIE) end their play session
		// (FEndPlayMapCommand, Tests/AutomationEditorCommon.h), and SeikanShipTuning.spec.cpp:22 pulls
		// KismetEditorUtilities under WITH_EDITOR; editor builds only.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

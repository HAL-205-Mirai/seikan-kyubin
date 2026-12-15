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
		// part of this module's public interface. FlightHUD: UFlightHudDataSource feeds the HUD. GameplayTags: the
		// delivery facts' type tags.
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Niagara", "EngineCameras","FlightCore", "FlightShip", "FlightHUD", "ViewFlow", "GameplayTags", "ModelViewViewModel", "FieldNotification" });

		// Chaos: async physics tick body handle. PhysicsCore: runtime physical material.
		// Slate/SlateCore: the pause menu's C++-built widget tree.
		// DeveloperSettings: the FlightInputSettings spec's EnhancedInputDeveloperSettings.h include.
		PrivateDependencyModuleNames.AddRange(new string[] { "Chaos", "PhysicsCore", "Slate", "SlateCore", "DeveloperSettings", "RHI", "ProceduralMeshComponent", "InGameUI" });

		// UnrealEd: the ship's PIE automation tests (SKKBShipModulePIE and SKKBShipPauseMenuPIE) end their play session
		// (FEndPlayMapCommand, Tests/AutomationEditorCommon.h), and skkb.Tune records an editor undo step
		// (FScopedTransaction); editor builds only. AssetRegistry: UStellarSystemSubsystem listens for asset removal.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "AssetRegistry" });
		}

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

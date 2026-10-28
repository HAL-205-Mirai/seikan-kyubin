// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FCS_OuterWilds : ModuleRules
{
	public FCS_OuterWilds(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Lets module files include each other as "Flight/<File>.h".
		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG", "Niagara" });

		// Chaos: async physics tick body handle. PhysicsCore: runtime physical material.
		// Slate/SlateCore: the pause menu's C++-built widget tree.
		// GameplayTags/DeveloperSettings: Enhanced Input's user-settings headers (key rebinding).
		PrivateDependencyModuleNames.AddRange(new string[] { "Chaos", "PhysicsCore", "Slate", "SlateCore", "GameplayTags", "DeveloperSettings", "RHI" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}

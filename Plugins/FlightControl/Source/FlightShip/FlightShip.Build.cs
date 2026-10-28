using UnrealBuildTool;

public class FlightShip : ModuleRules
{
	public FlightShip(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "EnhancedInput", "FlightCore" });

		// Chaos: the async physics tick body handle the ship's forces and torques are applied through.
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "PhysicsCore", "Chaos", "Slate", "SlateCore", "ApplicationCore" });
	}
}

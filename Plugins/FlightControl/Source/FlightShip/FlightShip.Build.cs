using UnrealBuildTool;

public class FlightShip : ModuleRules
{
	public FlightShip(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "EnhancedInput", "FlightCore" });

		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "PhysicsCore", "Slate", "SlateCore", "ApplicationCore" });
	}
}

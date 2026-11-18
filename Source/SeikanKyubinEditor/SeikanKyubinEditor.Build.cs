using UnrealBuildTool;

public class SeikanKyubinEditor : ModuleRules
{
	public SeikanKyubinEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });

		// SeikanKyubin: the two tuning assets. FlightCore: the plugin's Body/Control structs.
		// PropertyEditor: IDetailCustomization and FPropertyEditorModule. UnrealEd, Slate and SlateCore: the
		// editor-module conventions the details panel is built on. InputCore: the shape handles' click keys.
		PrivateDependencyModuleNames.AddRange(new string[] { "SeikanKyubin", "FlightCore", "PropertyEditor", "Slate", "SlateCore", "UnrealEd", "InputCore" });
	}
}

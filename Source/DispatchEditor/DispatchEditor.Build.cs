using UnrealBuildTool;

public class DispatchEditor : ModuleRules
{
	public DispatchEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Dispatch", "UnrealEd" });

		PrivateDependencyModuleNames.AddRange(new[] {
			"ApplicationCore", "AssetRegistry", "AssetTools", "ContentBrowser",
			"DeveloperSettings", "EditorFramework", "EditorSubsystem", "InputCore", "MainFrame", "PropertyEditor",
			"Slate", "SlateCore", "StateTreeModule", "ToolMenus"
		});
	}
}

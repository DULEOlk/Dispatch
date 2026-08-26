using UnrealBuildTool;

public class DispatchEditor : ModuleRules
{
	public DispatchEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "Dispatch" });

		PrivateDependencyModuleNames.AddRange(new[] {
			"ApplicationCore", "AssetRegistry", "AssetTools", "ContentBrowser",
			"EditorFramework", "EditorSubsystem", "InputCore", "PropertyEditor",
			"Slate", "SlateCore", "ToolMenus", "UnrealEd"
		});
	}
}

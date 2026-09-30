using UnrealBuildTool;

public class DispatchEditor : ModuleRules
{
	public DispatchEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Editor utilities/tests contain file-local helpers with the same names.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "DeveloperSettings", "Engine", "Dispatch", "UnrealEd" });

		PrivateDependencyModuleNames.AddRange(new[] {
			"ApplicationCore", "AssetRegistry", "AssetTools", "ContentBrowser", "DirectoryWatcher",
			"EditorFramework", "EditorSubsystem", "InputCore", "MainFrame", "PropertyEditor",
			"Slate", "SlateCore", "RenderCore", "StateTreeModule", "GameplayStateTreeModule", "ToolMenus", "UMG", "UMGEditor", "MovieScene", "MovieSceneTracks"
		});
	}
}

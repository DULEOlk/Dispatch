#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceModuleLoadsTest,
	"Dispatch.Editor.StoryWorkspace.ModuleLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceModuleLoadsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("DispatchEditor is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("DispatchEditor")));
	return true;
}

#endif

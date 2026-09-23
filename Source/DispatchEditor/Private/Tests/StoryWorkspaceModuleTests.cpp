#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"
#include "StoryWorkspace/StoryFoundationSampleBuilder.h"
#include "StoryWorkspace/StoryLegacyMigrationReport.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWorkspaceModuleLoadsTest,
	"Dispatch.Editor.StoryWorkspace.ModuleLoads",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWorkspaceModuleLoadsTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("DispatchEditor is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("DispatchEditor")));
	TestNotNull(TEXT("Read-only migration report command is registered"),
		IConsoleManager::Get().FindConsoleObject(
			FStoryLegacyMigrationReportService::ReportCommandName()));
	TestNotNull(TEXT("Foundation sample dry-run command is registered"),
		IConsoleManager::Get().FindConsoleObject(
			FStoryFoundationSampleBuilder::DryRunCommandName()));
	TestNotNull(TEXT("Foundation sample Apply command is registered"),
		IConsoleManager::Get().FindConsoleObject(
			FStoryFoundationSampleBuilder::ApplyCommandName()));
	return true;
}

#endif

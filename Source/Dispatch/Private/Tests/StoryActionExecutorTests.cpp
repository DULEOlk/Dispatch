#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Story/Narrative/StoryActionExecutorComponent.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Characters/PlayerCharacter.h"
#include "Items/WritingDesk.h"
#include "Quest/LetterDefinition.h"
#include "Widget/LetterWidgetBase.h"
#include "Tests/AutomationEditorCommon.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryActionExecutorBindingTest, "Dispatch.Narrative.ActionExecutor.Binding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryActionExecutorBindingTest::RunTest(const FString& Parameters)
{
	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>();
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UNarrativeRuntimeSubsystem* Runtime = NewObject<UNarrativeRuntimeSubsystem>(GameInstance);
	TestFalse(TEXT("Missing runtime cannot be bound"), Executor->StartExecutor(nullptr));
	TestTrue(TEXT("Runtime binds before campaign startup"), Executor->StartExecutor(Runtime));
	TestTrue(TEXT("Native action consumer is installed"), Runtime->OnNarrativeActionRequestedNative().IsBound());
	TestFalse(TEXT("Double start cannot add duplicate action listener"), Executor->StartExecutor(Runtime));
	Executor->StopExecutor();
	TestFalse(TEXT("Stop removes native action consumer"), Runtime->OnNarrativeActionRequestedNative().IsBound());
	TestTrue(TEXT("Stopped executor can bind again"), Executor->StartExecutor(Runtime));
	Executor->StopExecutor();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryWritingPresentationFailureTest, "Dispatch.Narrative.ActionExecutor.WritingFailure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryWritingPresentationFailureTest::RunTest(const FString& Parameters)
{
	UWorld* World = FAutomationEditorCommonUtils::CreateNewMap();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	AWritingDesk* Desk = World->SpawnActor<AWritingDesk>();
	TestFalse(TEXT("Missing controller/widget refuses writing"), Player->TryEnterWritingMode(Desk));
	TestFalse(TEXT("Failed presentation cannot mark player writing"), Player->IsWriting());
	TestNull(TEXT("Failed presentation cannot retain desk"), Player->GetCurrentWritingDesk());
	TestNull(TEXT("Failed presentation cannot retain widget"), Player->GetActiveWritingWidget());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryLetterPresentationCompletionTest, "Dispatch.Narrative.ActionExecutor.LetterCompletion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryLetterPresentationCompletionTest::RunTest(const FString& Parameters)
{
	ULetterWidgetBase* Widget = NewObject<ULetterWidgetBase>();
	ULetterDefinition* Letter = NewObject<ULetterDefinition>();
	Letter->LetterID = TEXT("Executor.Letter");
	Letter->Title = FText::FromString(TEXT("Executor letter"));
	int32 SuccessCount = 0;
	Widget->OnReadingFinishedNative.AddLambda([&SuccessCount](bool bRead) { if (bRead) ++SuccessCount; });
	TestTrue(TEXT("Reader initializes real definition"), Widget->InitializeLetter(Letter, nullptr, nullptr));
	TestEqual(TEXT("Initialization is not completion"), SuccessCount, 0);
	TestTrue(TEXT("Actual close completes"), Widget->CloseLetter());
	TestEqual(TEXT("Close reports exactly once"), SuccessCount, 1);
	TestFalse(TEXT("Duplicate close rejected"), Widget->CloseLetter());
	TestEqual(TEXT("Duplicate close cannot report twice"), SuccessCount, 1);
	Widget->OnReadingFinishedNative.Clear();
	return true;
}
#endif

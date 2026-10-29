#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StoryWorkspace/SStoryValidationPreview.h"
#include "StoryWorkspace/StoryUIPreviewCoordinator.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "Commission/CommissionDefinition.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryNotebookPreviewEntryTest,
	"Dispatch.Editor.StoryWorkspace.NotebookQuickPreview.Entry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryNotebookPreviewEntryTest::RunTest(const FString& Parameters)
{
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>();
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>();
	TSharedPtr<FStoryUIPreviewCoordinator> Coordinator = MakeShared<FStoryUIPreviewCoordinator>();
	TSharedRef<SStoryValidationPreview> Panel = SNew(SStoryValidationPreview)
		.Campaign(Campaign).PreviewCoordinator(Coordinator);
	TestEqual(TEXT("Quick preview defaults to the unified player notebook"),
		Panel->GetPreviewTypeForTesting(), EStoryWorkspacePreviewType::PlayerNotebook);
	TestFalse(TEXT("Standalone clue notebook is no longer a selectable preview"),
		Panel->SetPreviewTypeForTesting(EStoryWorkspacePreviewType::ClueNotebook));
	TestTrue(TEXT("The whole J notebook has a preview entry"),
		Panel->SetPreviewTypeForTesting(static_cast<EStoryWorkspacePreviewType>(2)));
	TestTrue(TEXT("An empty notebook can preview without a Day, two clues or a dispatch NPC"), Panel->CanStartPreviewForTesting());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryNotebookPreviewDataTest,
	"Dispatch.Editor.StoryWorkspace.NotebookQuickPreview.Data",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryNotebookPreviewDataTest::RunTest(const FString& Parameters)
{
	FStoryNotebookPreviewRequest Request;
	Request.NotebookWidgetClass = GetDefault<UStoryWorkspaceEditorSettings>()->NotebookWidgetClass;
	Request.PreviewMap = UStoryWorkspaceEditorSettings::GetDefaultPreviewMapPath();
	TArray<FText> Errors; TArray<FQuestInfo> Quests; TArray<FDispatchItemInfo> Items;
	TestTrue(TEXT("Empty UI preview is valid"), Request.Validate(Errors));
	UCommissionDefinition* DA = NewObject<UCommissionDefinition>();
	DA->CommissionID = TEXT("Preview.Authored.Quest");
	DA->Presentation.Title = FText::FromString(TEXT("Authored title"));
	DA->Presentation.Summary = FText::FromString(TEXT("Authored summary"));
	FStoryNotebookQuestPreviewEntry Quest; Quest.Commission = DA; Quest.Stage = EQuestNotebookStage::Active;
	Quest.DispatchDay = 2; Quest.CompletedDay = 4;
    Quest.bAwaitingReport=true;
	Request.Quests.Add(Quest);
	FStoryNotebookItemPreviewEntry Item;
	Item.ItemClass = TSoftClassPtr<AItem>(FSoftObjectPath(TEXT("/Game/BluePrints/Items/Pickup/BP_Item_Apple.BP_Item_Apple_C")));
	Item.Count = 2;
	Request.Items.Add(Item);
	const AItem* Source = Item.ItemClass.LoadSynchronous()->GetDefaultObject<AItem>();
	const int32 OriginalCount = Source->ItemInfo.Count;
	TestTrue(TEXT("Authored UI content builds without dispatch rules or NPC"), Request.BuildContents(Quests, Items, Errors));
	if (Quests.Num() == 1 && Items.Num() == 1)
	{
		TestEqual(TEXT("Commission title comes from its DA"), Quests[0].QuestTitle.ToString(), DA->Presentation.Title.ToString());
		TestEqual(TEXT("Only the preview display stage changes"), Quests[0].NotebookStage, EQuestNotebookStage::Active);
        TestTrue(TEXT("Report-ready remains an Active preview substate"),Quests[0].bAwaitingReport);
		TestEqual(TEXT("Dispatch day is copied as display data"), Quests[0].DispatchDay, 2);
		TestEqual(TEXT("Completion day is copied as display data"), Quests[0].CompletedDay, 4);
		TestEqual(TEXT("Inventory reads the selected item class"), Items[0].ItemName.ToString(), Source->ItemInfo.ItemName.ToString());
		TestEqual(TEXT("Count override belongs to the copied UI item"), Items[0].Count, 2);
	}
	TestEqual(TEXT("Item class default count is untouched"), Source->ItemInfo.Count, OriginalCount);
	DA->Presentation.Title = FText::FromString(TEXT("Edited source title"));
	Request.BuildContents(Quests, Items, Errors);
	if (Quests.Num() == 1) TestEqual(TEXT("Restart resolves edited DA content"), Quests[0].QuestTitle.ToString(), FString(TEXT("Edited source title")));
	Request.Quests.Add(Quest);
	TestFalse(TEXT("Duplicate commission IDs cannot make ambiguous rows"), Request.Validate(Errors));
	Request.Quests.Pop(); Request.Quests[0].Stage = EQuestNotebookStage::Unspecified;
	TestFalse(TEXT("An unspecified display category is rejected"), Request.Validate(Errors));
	Request.Quests[0].Stage = EQuestNotebookStage::Pending;
	Request.Quests[0].CompletedDay = 1;
	TestFalse(TEXT("A completion date before dispatch is rejected"), Request.Validate(Errors));
	Request.Quests[0].CompletedDay = 4;
	Request.Items[0].Count = 0;
	TestFalse(TEXT("Zero item count is rejected"), Request.Validate(Errors));
	Request.Items[0].Count = 2; Request.Items.Add(Item);
	TestFalse(TEXT("Duplicate inventory IDs are rejected"), Request.Validate(Errors));
	Request.Items.Pop();
	TestTrue(TEXT("Correcting the input restores validity"), Request.Validate(Errors));
	return true;
}
#endif

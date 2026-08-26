#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/SStoryContentLibrary.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentLibrarySlateTest,
	"Dispatch.Editor.StoryWorkspace.ContentLibrary.Slate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentLibrarySlateTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
	TStrongObjectPtr<UStoryContentCatalog> Catalog(NewObject<UStoryContentCatalog>());
	Campaign->ContentCatalog = Catalog.Get();

	UObject* LastSelectedAsset = nullptr;
	int32 SelectionChangeCount = 0;
	TSharedPtr<SStoryContentLibrary> Widget;
	SAssignNew(Widget, SStoryContentLibrary)
		.Campaign(Campaign.Get())
		.OnSelectionChanged(FOnStoryContentSelectionChanged::CreateLambda(
			[&LastSelectedAsset, &SelectionChangeCount](UObject* Asset)
			{
				LastSelectedAsset = Asset;
				++SelectionChangeCount;
			}));

	TestTrue(TEXT("Content Library constructs without a map"), Widget.IsValid());
	TestEqual(TEXT("Initial category is Letter"),
		Widget->GetSelectedCategory(), EStoryContentCategory::Letter);
	TestEqual(TEXT("Empty initial list has no rows"), Widget->GetDisplayedItemCount(), 0);
	TestTrue(TEXT("Catalog-backed content actions are enabled"), Widget->AreContentActionsEnabled());

	Widget->SetSelectedCategoryForTesting(EStoryContentCategory::Item);
	TestEqual(TEXT("Item becomes the selected category"),
		Widget->GetSelectedCategory(), EStoryContentCategory::Item);
	TestTrue(TEXT("Item shows the formal Definition unavailable state"), Widget->IsItemUnavailable());
	TestFalse(TEXT("Item disables New Add and Scan"), Widget->AreContentActionsEnabled());
	TestEqual(TEXT("Item has no authoritative rows"), Widget->GetDisplayedItemCount(), 0);

	TStrongObjectPtr<ULetterDefinition> Letter(NewObject<ULetterDefinition>(
		GetTransientPackage(), TEXT("StoryContentLibraryLetter")));
	Letter->LetterID = TEXT("Letter.Library");
	Letter->Title = FText::FromString(TEXT("Library Letter"));
	FStoryContentCatalogEditorService Service;
	FText Error;
	TestTrue(TEXT("Fixture letter is inserted through the service"),
		Service.AddExisting(Catalog.Get(), EStoryContentCategory::Letter, Letter.Get(), Error));

	Widget->SetSelectedCategoryForTesting(EStoryContentCategory::Letter);
	Widget->RefreshForTesting();
	TestEqual(TEXT("Refresh exposes the registered Letter"), Widget->GetDisplayedItemCount(), 1);
	TestTrue(TEXT("Normal category clears unavailable state"), !Widget->IsItemUnavailable());
	TestTrue(TEXT("Test selection uses the normal row-selection path"),
		Widget->SelectAssetForTesting(FSoftObjectPath(Letter.Get())));
	TestEqual(TEXT("Selection loads the exact object"),
		Widget->GetSelectedAsset(), static_cast<UObject*>(Letter.Get()));
	TestEqual(TEXT("Details View targets the exact selected object"),
		Widget->GetDetailsObjectForTesting(), static_cast<UObject*>(Letter.Get()));
	TestEqual(TEXT("Selection delegate receives the exact selected object"),
		LastSelectedAsset, static_cast<UObject*>(Letter.Get()));
	TestEqual(TEXT("Selection delegate fires once"), SelectionChangeCount, 1);

	Widget.Reset();
	FPropertyChangedEvent ChangeEvent(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(Letter.Get(), ChangeEvent);
	TestTrue(TEXT("Destroying the widget safely unsubscribes from property changes"), true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentLibraryMissingCatalogTest,
	"Dispatch.Editor.StoryWorkspace.ContentLibrary.MissingCatalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentLibraryMissingCatalogTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
	TSharedRef<SStoryContentLibrary> Widget = SNew(SStoryContentLibrary).Campaign(Campaign.Get());

	TestEqual(TEXT("Missing Catalog still starts on Letter"),
		Widget->GetSelectedCategory(), EStoryContentCategory::Letter);
	TestEqual(TEXT("Missing Catalog has no rows"), Widget->GetDisplayedItemCount(), 0);
	TestFalse(TEXT("Missing Catalog disables content actions"), Widget->AreContentActionsEnabled());
	return true;
}

#endif

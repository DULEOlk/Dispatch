#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Framework/Application/SlateApplication.h"
#include "Interfaces/IMainFrameModule.h"
#include "Editor.h"
#include "Editor/TransBuffer.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "StoryWorkspace/SStoryContentLibrary.h"
#include "StoryWorkspace/StoryContentCatalogEditorService.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

namespace
{
class FScopedContentLibraryTestTransactor
{
public:
	FScopedContentLibraryTestTransactor()
	{
		if (GEditor != nullptr)
		{
			PreviousTransactor = GEditor->Trans;
			TransactionBuffer.Reset(NewObject<UTransBuffer>(GetTransientPackage()));
			TransactionBuffer->Initialize(1024 * 1024);
			GEditor->Trans = TransactionBuffer.Get();
		}
	}

	~FScopedContentLibraryTestTransactor()
	{
		if (GEditor != nullptr)
		{
			GEditor->Trans = PreviousTransactor;
		}
	}

	UTransBuffer* Get() const { return TransactionBuffer.Get(); }

private:
	UTransactor* PreviousTransactor = nullptr;
	TStrongObjectPtr<UTransBuffer> TransactionBuffer;
};
}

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
	TestTrue(TEXT("Unhosted widget resolves the MainFrame window as dialog fallback"),
		Widget->GetDialogParentWindowForTesting()
			== IMainFrameModule::Get().GetParentWindow());
	const void* WidgetDelegateIdentity = Widget.Get();
	TestTrue(TEXT("Live widget is subscribed to property changes"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(WidgetDelegateIdentity));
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
	TestEqual(TEXT("Selection retains the exact object path"),
		Widget->GetSelectedAssetPath(), FSoftObjectPath(Letter.Get()));
	TestEqual(TEXT("Details View targets the exact selected object"),
		Widget->GetDetailsObjectForTesting(), static_cast<UObject*>(Letter.Get()));
	TestEqual(TEXT("Selection delegate receives the exact selected object"),
		LastSelectedAsset, static_cast<UObject*>(Letter.Get()));
	TestEqual(TEXT("Selection delegate fires once"), SelectionChangeCount, 1);

	Widget->SetSearchTextForTesting(TEXT("Library Letter"));
	TestEqual(TEXT("Search restoration retains the selected path"),
		Widget->GetSelectedAssetPath(), FSoftObjectPath(Letter.Get()));
	TestEqual(TEXT("Search restoration does not re-fire selection"), SelectionChangeCount, 1);
	Widget->SetSearchTextForTesting(FString());
	TestEqual(TEXT("Clearing a matching search does not re-fire selection"), SelectionChangeCount, 1);
	Widget->RefreshForTesting();
	TestEqual(TEXT("Programmatic refresh restoration does not re-fire selection"),
		SelectionChangeCount, 1);
	FPropertyChangedEvent SelectedChangeEvent(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(Letter.Get(), SelectedChangeEvent);
	TestEqual(TEXT("Selected-object property refresh does not re-fire selection"),
		SelectionChangeCount, 1);

	TStrongObjectPtr<ULetterDefinition> SecondLetter(NewObject<ULetterDefinition>(
		GetTransientPackage(), TEXT("StoryContentLibrarySecondLetter")));
	SecondLetter->LetterID = TEXT("Letter.Second");
	SecondLetter->Title = FText::FromString(TEXT("Second Letter"));
	TestTrue(TEXT("Second fixture letter is inserted through the service"),
		Service.AddExisting(Catalog.Get(), EStoryContentCategory::Letter, SecondLetter.Get(), Error));
	Widget->RefreshForTesting();
	TestEqual(TEXT("Catalog refresh preserving path does not re-fire selection"),
		SelectionChangeCount, 1);
	TestTrue(TEXT("User selection changes to the second row"),
		Widget->SelectAssetForTesting(FSoftObjectPath(SecondLetter.Get())));
	TestEqual(TEXT("True user selection change fires exactly once"), SelectionChangeCount, 2);
	Widget->SetSearchTextForTesting(TEXT("no matching story content"));
	TestFalse(TEXT("Filtering out selection clears its path"), Widget->GetSelectedAssetPath().IsValid());
	TestEqual(TEXT("Filtering out selection fires exactly one clear event"), SelectionChangeCount, 3);
	Widget->SetSearchTextForTesting(FString());
	TestEqual(TEXT("Clearing filter without a selection does not fire"), SelectionChangeCount, 3);

	Widget.Reset();
	TestFalse(TEXT("Destroyed widget is unsubscribed from property changes"),
		FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(WidgetDelegateIdentity));
	FPropertyChangedEvent ChangeEvent(nullptr);
	FCoreUObjectDelegates::OnObjectPropertyChanged.Broadcast(Letter.Get(), ChangeEvent);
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentLibraryStaleReferenceTest,
	"Dispatch.Editor.StoryWorkspace.ContentLibrary.StaleReference",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentLibraryStaleReferenceTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
	TStrongObjectPtr<UStoryContentCatalog> Catalog(NewObject<UStoryContentCatalog>());
	Campaign->ContentCatalog = Catalog.Get();
	const FSoftObjectPath StalePath(
		TEXT("/Game/Developers/StoryWorkspaceTests/StaleLetter.StaleLetter"));
	Catalog->Letters.Add(TSoftObjectPtr<ULetterDefinition>(StalePath));
	AddExpectedError(
		TEXT("SkipPackage: /Game/Developers/StoryWorkspaceTests/StaleLetter"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	AddExpectedError(
		TEXT("StaleLetter.StaleLetter"),
		EAutomationExpectedErrorFlags::Contains,
		1);

	int32 SelectionChangeCount = 0;
	TSharedRef<SStoryContentLibrary> Widget = SNew(SStoryContentLibrary)
		.Campaign(Campaign.Get())
		.OnSelectionChanged(FOnStoryContentSelectionChanged::CreateLambda(
			[&SelectionChangeCount](UObject*)
			{
				++SelectionChangeCount;
			}));

	TestEqual(TEXT("Stale Catalog path is still displayed"), Widget->GetDisplayedItemCount(), 1);
	TestTrue(TEXT("Stale row is selectable by path"), Widget->SelectAssetForTesting(StalePath));
	TestEqual(TEXT("Stale row retains its selected path"), Widget->GetSelectedAssetPath(), StalePath);
	TestNull(TEXT("Stale row has no loaded selection"), Widget->GetSelectedAsset());
	TestTrue(TEXT("Remove is enabled for a valid stale selected path"),
		Widget->IsRemoveEnabledForTesting());
	TestFalse(TEXT("Locate remains disabled without a loaded object"),
		Widget->IsLocateEnabledForTesting());
	TestNull(TEXT("Details View has no object for a stale path"),
		Widget->GetDetailsObjectForTesting());
	TestEqual(TEXT("Selecting stale row fires one user selection event"), SelectionChangeCount, 1);

	FScopedContentLibraryTestTransactor TestTransactor;
	TestNotNull(TEXT("Stale-reference removal uses an isolated test transaction buffer"), TestTransactor.Get());
	TestTrue(TEXT("Stale reference is removable through the widget service path"),
		Widget->RemoveSelectedReferenceForTesting());
	TestFalse(TEXT("Removal clears only the Catalog reference"), Catalog->ContainsContent(StalePath));
	TestNull(TEXT("Removal does not create or delete an asset object"), StalePath.ResolveObject());
	TestEqual(TEXT("Removal refresh clears the displayed row"), Widget->GetDisplayedItemCount(), 0);
	TestFalse(TEXT("Removal clears selected path"), Widget->GetSelectedAssetPath().IsValid());
	TestEqual(TEXT("Removal emits exactly one selection-clear event"), SelectionChangeCount, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentLibraryTransactionTest,
	"Dispatch.Editor.StoryWorkspace.ContentLibrary.Transactions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentLibraryTransactionTest::RunTest(const FString& Parameters)
{
	FScopedContentLibraryTestTransactor TestTransactor;
	UTransBuffer* TransactionBuffer = TestTransactor.Get();
	if (!TestNotNull(TEXT("Transaction test owns an isolated editor transaction buffer"), TransactionBuffer))
	{
		return false;
	}

	TStrongObjectPtr<UStoryContentCatalog> Catalog(NewObject<UStoryContentCatalog>());
	Catalog->SetFlags(RF_Transactional);
	TStrongObjectPtr<ULetterDefinition> FirstLetter(NewObject<ULetterDefinition>(
		GetTransientPackage(), TEXT("StoryContentLibraryTransactionFirstLetter")));
	FirstLetter->LetterID = TEXT("Letter.Transaction.First");
	TStrongObjectPtr<ULetterDefinition> SecondLetter(NewObject<ULetterDefinition>(
		GetTransientPackage(), TEXT("StoryContentLibraryTransactionSecondLetter")));
	SecondLetter->LetterID = TEXT("Letter.Transaction.Second");
	FStoryContentCatalogEditorService Service;
	FText Error;

	TestTrue(TEXT("Add mutation is transacted through the shared command wrapper"),
		FStoryContentLibraryCommandTransaction::Execute(
			Catalog.Get(),
			FText::FromString(TEXT("Add Story Content")),
			[&Service, &Catalog, &FirstLetter, &Error]()
			{
				return Service.AddExisting(Catalog.Get(), EStoryContentCategory::Letter, FirstLetter.Get(), Error);
			}));
	TestEqual(TEXT("Add records one transaction"), TransactionBuffer->GetQueueLength(), 1);
	TestTrue(TEXT("Add registers the selected asset"), Catalog->ContainsContent(FirstLetter.Get()));
	TestTrue(TEXT("Undo removes the added Catalog registration"), TransactionBuffer->Undo());
	TestFalse(TEXT("Undo leaves the asset itself alive but unregisters it"), Catalog->ContainsContent(FirstLetter.Get()));
	TestTrue(TEXT("Redo restores the added Catalog registration"), TransactionBuffer->Redo());
	TestTrue(TEXT("Redo restores the same Catalog registration"), Catalog->ContainsContent(FirstLetter.Get()));

	TestTrue(TEXT("Remove mutation is transacted through the shared command wrapper"),
		FStoryContentLibraryCommandTransaction::Execute(
			Catalog.Get(),
			FText::FromString(TEXT("Remove Story Content")),
			[&Service, &Catalog, &FirstLetter, &Error]()
			{
				return Service.RemoveReference(Catalog.Get(), FirstLetter.Get(), Error);
			}));
	TestEqual(TEXT("Add and remove create distinct transactions"), TransactionBuffer->GetQueueLength(), 2);
	TestFalse(TEXT("Remove unregisters the asset"), Catalog->ContainsContent(FirstLetter.Get()));
	TestTrue(TEXT("Undo restores the removed registration"), TransactionBuffer->Undo());
	TestTrue(TEXT("Undo of remove restores the asset reference"), Catalog->ContainsContent(FirstLetter.Get()));
	TestTrue(TEXT("Redo removes the same registration again"), TransactionBuffer->Redo());
	TestFalse(TEXT("Redo of remove unregisters the asset again"), Catalog->ContainsContent(FirstLetter.Get()));

	TStrongObjectPtr<UStoryContentCatalog> BatchCatalog(NewObject<UStoryContentCatalog>());
	BatchCatalog->SetFlags(RF_Transactional);
	FScopedContentLibraryTestTransactor BatchTestTransactor;
	UTransBuffer* BatchTransactionBuffer = BatchTestTransactor.Get();
	if (!TestNotNull(TEXT("Batch test owns an isolated editor transaction buffer"), BatchTransactionBuffer))
	{
		return false;
	}
	TestTrue(TEXT("Scan batch groups successful additions in one transaction"),
		FStoryContentLibraryCommandTransaction::Execute(
			BatchCatalog.Get(),
			FText::FromString(TEXT("Register Story Content Batch")),
			[&Service, &BatchCatalog, &FirstLetter, &SecondLetter, &Error]()
			{
				bool bAddedAny = Service.AddExisting(
					BatchCatalog.Get(), EStoryContentCategory::Letter, FirstLetter.Get(), Error);
				bAddedAny |= Service.AddExisting(
					BatchCatalog.Get(), EStoryContentCategory::Letter, SecondLetter.Get(), Error);
				return bAddedAny;
			}));
	TestEqual(TEXT("Scan batch records one transaction"), BatchTransactionBuffer->GetQueueLength(), 1);
	TestTrue(TEXT("Scan batch registers its first asset"), BatchCatalog->ContainsContent(FirstLetter.Get()));
	TestTrue(TEXT("Scan batch registers its second asset"), BatchCatalog->ContainsContent(SecondLetter.Get()));
	TestTrue(TEXT("One undo removes every successful batch registration"), BatchTransactionBuffer->Undo());
	TestFalse(TEXT("Batch undo removes the first registration"), BatchCatalog->ContainsContent(FirstLetter.Get()));
	TestFalse(TEXT("Batch undo removes the second registration"), BatchCatalog->ContainsContent(SecondLetter.Get()));
	TestTrue(TEXT("One redo restores every successful batch registration"), BatchTransactionBuffer->Redo());
	TestTrue(TEXT("Batch redo restores the first registration"), BatchCatalog->ContainsContent(FirstLetter.Get()));
	TestTrue(TEXT("Batch redo restores the second registration"), BatchCatalog->ContainsContent(SecondLetter.Get()));

	const int32 QueueLengthBeforeFailedMutation = BatchTransactionBuffer->GetQueueLength();
	TestFalse(TEXT("Failed service mutation cancels its transaction"),
		FStoryContentLibraryCommandTransaction::Execute(
			BatchCatalog.Get(),
			FText::FromString(TEXT("Add Duplicate Story Content")),
			[&Service, &BatchCatalog, &FirstLetter, &Error]()
			{
				return Service.AddExisting(BatchCatalog.Get(), EStoryContentCategory::Letter, FirstLetter.Get(), Error);
			}));
	TestEqual(TEXT("Failed service mutation records no transaction"),
		BatchTransactionBuffer->GetQueueLength(), QueueLengthBeforeFailedMutation);
	TestFalse(TEXT("Empty operation cancels its transaction"),
		FStoryContentLibraryCommandTransaction::Execute(
			BatchCatalog.Get(),
			FText::FromString(TEXT("Empty Story Content Batch")),
			[]()
			{
				return false;
			}));
	TestEqual(TEXT("Empty operation records no transaction"),
		BatchTransactionBuffer->GetQueueLength(), QueueLengthBeforeFailedMutation);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryContentLibraryNewAssetTransactionTest,
	"Dispatch.Editor.StoryWorkspace.ContentLibrary.NewAssetTransactions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryContentLibraryNewAssetTransactionTest::RunTest(const FString& Parameters)
{
	FScopedContentLibraryTestTransactor TestTransactor;
	UTransBuffer* TransactionBuffer = TestTransactor.Get();
	if (!TestNotNull(TEXT("New-asset test owns an isolated editor transaction buffer"), TransactionBuffer))
	{
		return false;
	}

	TStrongObjectPtr<UStoryCampaignDefinition> Campaign(NewObject<UStoryCampaignDefinition>());
	TStrongObjectPtr<UStoryContentCatalog> Catalog(NewObject<UStoryContentCatalog>());
	Catalog->SetFlags(RF_Transactional);
	Campaign->ContentCatalog = Catalog.Get();
	TSharedRef<SStoryContentLibrary> Widget = SNew(SStoryContentLibrary).Campaign(Campaign.Get());
	FStoryContentCatalogEditorService Service;
	const FString FixtureRoot = FString::Printf(
		TEXT("/Game/Developers/StoryWorkspaceTests/NewAssetTransaction_%s"),
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
	const FString PackagePath = FixtureRoot / TEXT("Created");
	const FString AssetName = TEXT("NewLetter");
	const FString LongPackageName = PackagePath / AssetName;
	const FSoftObjectPath CreatedPath(FString::Printf(TEXT("%s.%s"), *LongPackageName, *AssetName));
	FText Error;
	UObject* CreatedAsset = nullptr;

	TestTrue(TEXT("Shared New path creates and registers the Definition"),
		Widget->CreateNewAtPathForTesting(PackagePath, AssetName, CreatedAsset, Error));
	if (!TestNotNull(TEXT("Shared New path returns the created asset"), CreatedAsset))
	{
		return false;
	}
	TestEqual(TEXT("Shared New path returns the requested object path"), FSoftObjectPath(CreatedAsset), CreatedPath);
	TestTrue(TEXT("Shared New path registers the asset in the registry"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(CreatedPath).IsValid());
	TestTrue(TEXT("Shared New path registers the asset in the Catalog"), Catalog->ContainsContent(CreatedAsset));
	TestEqual(TEXT("New registration records one transaction"), TransactionBuffer->GetQueueLength(), 1);

	TestTrue(TEXT("Undo removes only the New Catalog registration"), TransactionBuffer->Undo());
	TestFalse(TEXT("Undo removes the New asset from the Catalog"), Catalog->ContainsContent(CreatedPath));
	TestEqual(TEXT("Undo keeps the New object resolving to the same asset"), CreatedPath.ResolveObject(), CreatedAsset);
	TestTrue(TEXT("Undo keeps the New asset valid"), IsValid(CreatedAsset));
	TestFalse(TEXT("Undo does not garbage the New asset"),
		CreatedAsset->HasAnyInternalFlags(EInternalObjectFlags::Garbage));
	TestTrue(TEXT("Redo restores only the New Catalog registration"), TransactionBuffer->Redo());
	TestTrue(TEXT("Redo restores the New asset registration"), Catalog->ContainsContent(CreatedPath));

	TransactionBuffer->Reset(FText::FromString(TEXT("Content Library new-asset test cleanup")));
	TestTrue(TEXT("Test cleanup removes the created Catalog reference through the service"),
		Service.RemoveReference(Catalog.Get(), CreatedPath, Error));
	Service.RollBackCreatedUnregisteredAsset(CreatedAsset);
	TestNull(TEXT("Exact cleanup clears the created asset pointer"), CreatedAsset);
	TestFalse(TEXT("Exact cleanup unregisters only the created asset"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(CreatedPath).IsValid());

	const FString FailedPackagePath = FixtureRoot / TEXT("Failed");
	const FString FailedAssetName = TEXT("DuplicateRegistrationLetter");
	const FString FailedLongPackageName = FailedPackagePath / FailedAssetName;
	const FSoftObjectPath FailedPath(FString::Printf(
		TEXT("%s.%s"), *FailedLongPackageName, *FailedAssetName));
	Catalog->Letters.Add(TSoftObjectPtr<ULetterDefinition>(FailedPath));
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	int32 CreatedEventCount = 0;
	int32 RemovedEventCount = 0;
	const FDelegateHandle AddedHandle = AssetRegistry.OnAssetAdded().AddLambda(
		[&CreatedEventCount, &FailedPath](const FAssetData& AssetData)
		{
			CreatedEventCount += AssetData.GetSoftObjectPath() == FailedPath ? 1 : 0;
		});
	const FDelegateHandle RemovedHandle = AssetRegistry.OnAssetRemoved().AddLambda(
		[&RemovedEventCount, &FailedPath](const FAssetData& AssetData)
		{
			RemovedEventCount += AssetData.GetSoftObjectPath() == FailedPath ? 1 : 0;
		});
	UObject* FailedAsset = nullptr;
	Error = FText::GetEmpty();
	TestFalse(TEXT("Post-create registration failure is reported"),
		Widget->CreateNewAtPathForTesting(FailedPackagePath, FailedAssetName, FailedAsset, Error));
	AssetRegistry.OnAssetAdded().Remove(AddedHandle);
	AssetRegistry.OnAssetRemoved().Remove(RemovedHandle);
	TestNull(TEXT("Failed registration returns no orphan asset"), FailedAsset);
	TestEqual(TEXT("Failed registration starts no retained transaction"), TransactionBuffer->GetQueueLength(), 0);
	TestEqual(TEXT("Failed registration creates the exact asset once before rollback"), CreatedEventCount, 1);
	TestEqual(TEXT("Failed registration rolls back the exact asset once"), RemovedEventCount, 1);
	TestFalse(TEXT("Failed registration leaves no registry asset"),
		FAssetRegistryModule::GetRegistry().GetAssetByObjectPath(FailedPath).IsValid());
	TestNull(TEXT("Failed registration leaves no object"),
		StaticFindObject(UObject::StaticClass(), nullptr, *FailedPath.ToString()));
	UPackage* FailedPackage = FindPackage(nullptr, *FailedLongPackageName);
	TestTrue(TEXT("Failed registration marks only the created package for garbage"),
		FailedPackage == nullptr || FailedPackage->HasAnyInternalFlags(EInternalObjectFlags::Garbage));
	TestTrue(TEXT("Test cleanup removes the injected stale Catalog path through the service"),
		Service.RemoveReference(Catalog.Get(), FailedPath, Error));
	return true;
}

#endif

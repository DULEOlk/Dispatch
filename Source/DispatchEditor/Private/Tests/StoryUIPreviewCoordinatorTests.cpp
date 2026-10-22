#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Editor.h"
#include "Editor/EditorEngine.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "PlayInEditorDataTypes.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/WrapBox.h"
#include "Components/SizeBox.h"
#include "Components/WidgetSwitcher.h"
#include "Blueprint/WidgetTree.h"
#include "Widget/QuestListItemWidget.h"
#include "Widget/InventorySlotWidget.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Engine/Texture2D.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "Commission/CommissionSubsystem.h"
#include "Quest/ClueDefinition.h"
#include "Quest/ClueSubsystem.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryUIPreviewCoordinator.h"
#include "UObject/Package.h"
#include "Widget/PlayerNotebookWidget.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Components/HorizontalBox.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Writing/DailyWritingSubsystem.h"
#include "UnrealEdGlobals.h"

namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests
{
constexpr double PreviewTimeoutSeconds = 60.0;

void AddWritingSection(UDayDefinition* Day, const FName SectionID)
{
	FDailyWritingSection Section;
	Section.SectionID = SectionID;
	Section.Heading = FText::FromName(SectionID);

	FDailyWritingOption Option;
	Option.OptionID = FName(*FString::Printf(TEXT("%s.Default"), *SectionID.ToString()));
	Option.Text = FText::FromString(TEXT("Default"));
	Option.bDefaultOption = true;
	Section.Options.Add(Option);
	Day->DailyWriting.Sections.Add(Section);
}

void MakeValidDay(UDayDefinition* Day)
{
	Day->DayNumber = 7;
	Day->DayTitle = FText::FromString(TEXT("Coordinator Preview Day"));
	Day->bAllowLegacyDayWithoutWriting = false;
	AddWritingSection(Day, TEXT("Event"));
	AddWritingSection(Day, TEXT("People"));
	AddWritingSection(Day, TEXT("Judgement"));
}

void MakeValidClue(UClueDefinition* Clue, const FName ClueID, const TCHAR* Title)
{
	Clue->ClueID = ClueID;
	Clue->Title = FText::FromString(Title);
}

UGameInstance* FindPIEGameInstance()
{
	if (GEngine == nullptr)
	{
		return nullptr;
	}

	for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
	{
		if (WorldContext.WorldType != EWorldType::PIE || WorldContext.OwningGameInstance == nullptr
			|| WorldContext.RunAsDedicated)
		{
			continue;
		}

		UGameInstance* GameInstance = WorldContext.OwningGameInstance;
		UWorld* World = GameInstance->GetWorld();
		if (World == nullptr)
		{
			continue;
		}
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PlayerController = It->Get();
			if (PlayerController != nullptr && PlayerController->IsLocalController())
			{
				return GameInstance;
			}
		}
	}
	return nullptr;
}

TArray<UGameInstance*> FindAllPIEGameInstances()
{
	TArray<UGameInstance*> Result;
	if (GEngine == nullptr)
	{
		return Result;
	}

	for (const FWorldContext& WorldContext : GEngine->GetWorldContexts())
	{
		UGameInstance* GameInstance = WorldContext.OwningGameInstance;
		if (WorldContext.WorldType == EWorldType::PIE && GameInstance != nullptr
			&& GameInstance->GetWorld() != nullptr)
		{
			Result.AddUnique(GameInstance);
		}
	}
	return Result;
}

bool IsEditorPlaySessionFullyIdle()
{
	return GUnrealEd == nullptr
		|| (!GUnrealEd->IsPlaySessionInProgress()
			&& !GUnrealEd->IsPlaySessionRequestQueued()
			&& !GUnrealEd->GetPlayInEditorSessionInfo().IsSet()
			&& FindAllPIEGameInstances().IsEmpty());
}

ULevelEditorPlaySettings* QueueSameValueExternalRequest(const FStoryCluePreviewRequest& Request)
{
	ULevelEditorPlaySettings* RequestSettings = NewObject<ULevelEditorPlaySettings>(GetTransientPackage());
	// Config-backed transient settings inherit the mutable editor CDO. Keep this
	// ownership fixture deterministic even when an earlier test used multiplayer PIE.
	RequestSettings->SetPlayNetMode(EPlayNetMode::PIE_Standalone);
	RequestSettings->SetRunUnderOneProcess(true);
	RequestSettings->SetPlayNumberOfClients(1);
	RequestSettings->bLaunchSeparateServer = false;
	FRequestPlaySessionParams Params;
	Params.SessionDestination = EPlaySessionDestinationType::InProcess;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.GlobalMapOverride = Request.PreviewMap.GetLongPackageName();
	Params.bAllowOnlineSubsystem = false;
	Params.EditorPlaySettings = RequestSettings;
	GUnrealEd->RequestPlaySession(Params);

	const TOptional<FRequestPlaySessionParams> QueuedRequest = GUnrealEd->GetPlaySessionRequest();
	return QueuedRequest.IsSet() ? QueuedRequest->EditorPlaySettings : nullptr;
}

struct FPreviewTestContext
{
	UPackage* Package = nullptr;
	UStoryCampaignDefinition* Campaign = nullptr;
	UStoryContentCatalog* Catalog = nullptr;
	UDayDefinition* Day = nullptr;
	UClueDefinition* ClueA = nullptr;
	UClueDefinition* ClueB = nullptr;
	UClueDefinition* ConflictingClueB = nullptr;
	TUniquePtr<FStoryUIPreviewCoordinator> Coordinator;
	TArray<EStoryUIPreviewState> ObservedStates;
	UStoryContentCatalog* ExpectedCampaignCatalog = nullptr;
	TArray<TSoftObjectPtr<UDayDefinition>> ExpectedCatalogDays;
	TArray<TSoftObjectPtr<UClueDefinition>> ExpectedCatalogClues;
	int32 ExpectedDayNumber = INDEX_NONE;
	FString ExpectedDayTitle;
	bool bExpectedAllowLegacyDayWithoutWriting = false;
	TArray<FName> ExpectedWritingSectionIDs;
	FName ExpectedClueAID;
	FString ExpectedClueATitle;
	FName ExpectedClueBID;
	FString ExpectedClueBTitle;
	TWeakObjectPtr<ULevelEditorPlaySettings> ExternalRequestIdentity;
	EPlayNetMode OriginalPlayNetMode = EPlayNetMode::PIE_Standalone;
	bool bOriginalRunUnderOneProcess = true;
	int32 OriginalPlayNumberOfClients = 1;
	bool bOriginalLaunchSeparateServer = false;
	bool bHostilePlayDefaultsApplied = false;
	TArray<FStoryCommissionPreviewAssetEntry> CommissionAssets;
	FIntPoint OriginalNotebookWindowSize = FIntPoint(GetDefault<ULevelEditorPlaySettings>()->NewWindowWidth, GetDefault<ULevelEditorPlaySettings>()->NewWindowHeight);
	FIntPoint OriginalNotebookLastSize = GetDefault<ULevelEditorPlaySettings>()->LastSize;

	FPreviewTestContext()
	{
		const FString PackageName = FString::Printf(
			TEXT("/Temp/DispatchStoryUIPreviewCoordinatorTests_%llu"),
			static_cast<uint64>(FPlatformTime::Cycles64()));
		Package = CreatePackage(*PackageName);
		Package->AddToRoot();

		Campaign = NewObject<UStoryCampaignDefinition>(
			Package, TEXT("Campaign"), RF_Public | RF_Standalone | RF_Transient);
		Catalog = NewObject<UStoryContentCatalog>(
			Package, TEXT("Catalog"), RF_Public | RF_Standalone | RF_Transient);
		Day = NewObject<UDayDefinition>(
			Package, TEXT("Day"), RF_Public | RF_Standalone | RF_Transient);
		ClueA = NewObject<UClueDefinition>(
			Package, TEXT("ClueA"), RF_Public | RF_Standalone | RF_Transient);
		ClueB = NewObject<UClueDefinition>(
			Package, TEXT("ClueB"), RF_Public | RF_Standalone | RF_Transient);
		ConflictingClueB = NewObject<UClueDefinition>(
			Package, TEXT("ConflictingClueB"), RF_Public | RF_Standalone | RF_Transient);

		Campaign->ContentCatalog = Catalog;
		MakeValidDay(Day);
		MakeValidClue(ClueA, TEXT("Clue.Preview.A"), TEXT("Preview A"));
		MakeValidClue(ClueB, TEXT("Clue.Preview.B"), TEXT("Preview B"));
		MakeValidClue(ConflictingClueB, TEXT("Clue.Preview.B"), TEXT("Conflicting Preview B"));
		Catalog->Days = {Day};
		Catalog->Clues = {ClueA, ClueB};
		Package->SetDirtyFlag(false);

		ExpectedCampaignCatalog = Campaign->ContentCatalog;
		ExpectedCatalogDays = Catalog->Days;
		ExpectedCatalogClues = Catalog->Clues;
		ExpectedDayNumber = Day->DayNumber;
		ExpectedDayTitle = Day->DayTitle.ToString();
		bExpectedAllowLegacyDayWithoutWriting = Day->bAllowLegacyDayWithoutWriting;
		for (const FDailyWritingSection& Section : Day->DailyWriting.Sections)
		{
			ExpectedWritingSectionIDs.Add(Section.SectionID);
		}
		ExpectedClueAID = ClueA->ClueID;
		ExpectedClueATitle = ClueA->Title.ToString();
		ExpectedClueBID = ClueB->ClueID;
		ExpectedClueBTitle = ClueB->Title.ToString();

		Coordinator = MakeUnique<FStoryUIPreviewCoordinator>();
		Coordinator->OnPreviewStateChanged().AddLambda([this](const EStoryUIPreviewState State)
		{
			ObservedStates.Add(State);
		});
	}

	~FPreviewTestContext()
	{
		Coordinator.Reset();
		RestorePlayDefaults();
		Package->RemoveFromRoot();
	}

	void ApplyHostilePlayDefaults()
	{
		if (bHostilePlayDefaultsApplied)
		{
			return;
		}
		ULevelEditorPlaySettings* DefaultPlaySettings = GetMutableDefault<ULevelEditorPlaySettings>();
		DefaultPlaySettings->GetPlayNetMode(OriginalPlayNetMode);
		DefaultPlaySettings->GetRunUnderOneProcess(bOriginalRunUnderOneProcess);
		DefaultPlaySettings->GetPlayNumberOfClients(OriginalPlayNumberOfClients);
		bOriginalLaunchSeparateServer = DefaultPlaySettings->bLaunchSeparateServer;
		DefaultPlaySettings->SetPlayNetMode(EPlayNetMode::PIE_Client);
		DefaultPlaySettings->SetRunUnderOneProcess(false);
		DefaultPlaySettings->SetPlayNumberOfClients(3);
		DefaultPlaySettings->bLaunchSeparateServer = true;
		bHostilePlayDefaultsApplied = true;
	}

	void RestorePlayDefaults()
	{
		if (!bHostilePlayDefaultsApplied)
		{
			return;
		}
		ULevelEditorPlaySettings* DefaultPlaySettings = GetMutableDefault<ULevelEditorPlaySettings>();
		DefaultPlaySettings->SetPlayNetMode(OriginalPlayNetMode);
		DefaultPlaySettings->SetRunUnderOneProcess(bOriginalRunUnderOneProcess);
		DefaultPlaySettings->SetPlayNumberOfClients(OriginalPlayNumberOfClients);
		DefaultPlaySettings->bLaunchSeparateServer = bOriginalLaunchSeparateServer;
		bHostilePlayDefaultsApplied = false;
	}

	FStoryCluePreviewRequest MakeValidRequest() const
	{
		FStoryCluePreviewRequest Request;
		Request.Campaign = Campaign;
		Request.Day = Day;
		Request.CollectedClues = {ClueA, ClueB};
		Request.NotebookWidgetClass = UPlayerNotebookWidget::StaticClass();
		Request.PreviewMap = FSoftObjectPath(
			TEXT("/Game/Developers/StoryPreview/L_StoryUIPreview.L_StoryUIPreview"));
		return Request;
	}

	FStoryCommissionPreviewRequest MakeValidCommissionRequest() const
	{
		FStoryCommissionPreviewRequest Request;
		Request.SelectionWidgetClass = UCommissionSelectionUIBase::StaticClass();
		Request.CardWidgetClass = UCommissionCardWidgetBase::StaticClass();
		Request.DispatchWidgetClass = UCommissionDispatchUIBase::StaticClass();
		if (!CommissionAssets.IsEmpty())
		{
			Request.bUseAssets = true;
			Request.Assets = CommissionAssets;
			Request.SelectionWidgetClass = TSoftClassPtr<UCommissionSelectionUIBase>(UStoryWorkspaceEditorSettings::GetDefaultCommissionSelectionWidgetClassPath());
			Request.CardWidgetClass = TSoftClassPtr<UCommissionCardWidgetBase>(UStoryWorkspaceEditorSettings::GetDefaultCommissionCardWidgetClassPath());
			Request.DispatchWidgetClass = TSoftClassPtr<UUserWidget>(UStoryWorkspaceEditorSettings::GetDefaultCommissionDispatchWidgetClassPath());
		}
		Request.PreviewMap = FSoftObjectPath(
			TEXT("/Game/Developers/StoryPreview/L_StoryUIPreview.L_StoryUIPreview"));
		return Request;
	}

	FStoryNotebookPreviewRequest MakeNotebookRequest() const
	{
		FStoryNotebookPreviewRequest Request;
		static_cast<FStoryCluePreviewRequest&>(Request) = MakeValidRequest();
		Request.CollectedClues = {ClueA};
		Request.NotebookWidgetClass = GetDefault<UStoryWorkspaceEditorSettings>()->NotebookWidgetClass;
		for (int32 I = 0; I < 3; ++I)
		{
			FStoryNotebookQuestPreviewEntry Entry;
			Entry.Commission = CommissionAssets[I].Commission;
			Entry.Stage = static_cast<EQuestNotebookStage>(I + 1);
			Request.Quests.Add(Entry);
		}
		FStoryNotebookItemPreviewEntry Item;
		Item.ItemClass = TSoftClassPtr<AItem>(FSoftObjectPath(TEXT("/Game/BluePrints/Items/Pickup/BP_Item_Apple.BP_Item_Apple_C")));
		Item.Count = 2; Request.Items.Add(Item);
		return Request;
	}

	void ConfigureCommissionAssets()
	{
		for (int32 I = 0; I < 3; ++I)
		{
			auto* Commission = NewObject<UCommissionDefinition>(Package, NAME_None, RF_Public | RF_Standalone | RF_Transient);
			Commission->CommissionID = FName(*FString::Printf(TEXT("Authored.Commission.%d"), I));
			Commission->Display.QuestTitle = FText::FromString(FString::Printf(TEXT("DA title %d"), I));
			Commission->Display.QuestDescription = FText::FromString(TEXT("DA description"));
			Commission->SpecialRequirements = FText::FromString(TEXT("DA requirements"));
			Commission->DefaultPreviewReactionText = FText::FromString(TEXT("DA reaction"));
			Commission->Display.QuestDetailImage = NewObject<UTexture2D>(Package, NAME_None, RF_Public | RF_Standalone | RF_Transient);
			auto* NPC = NewObject<UNPCDefinition>(Package, NAME_None, RF_Public | RF_Standalone | RF_Transient);
			NPC->NPCID = FName(*FString::Printf(TEXT("Authored.NPC.%d"), I));
			NPC->DisplayName = FText::FromString(FString::Printf(TEXT("DA NPC %d"), I));
			NPC->Description = FText::FromString(TEXT("DA biography"));
			NPC->DispatchStatusText = FText::FromString(TEXT("DA status"));
			NPC->Portrait = NewObject<UTexture2D>(Package, NAME_None, RF_Public | RF_Standalone | RF_Transient);

			FStoryCommissionPreviewAssetEntry Entry;
			Entry.Commission = Commission;
			Entry.NPC = NPC;

			FCommissionPreparationViewData Rope;
			Rope.Preparation.Type = ECommissionPreparationType::Item;
			Rope.Preparation.ContentID = FName(*FString::Printf(TEXT("Preview.Rope.%d"), I));
			Rope.DisplayName = FText::FromString(FString::Printf(TEXT("Rope %d"), I));
			Rope.AvailableCount = 1;
			Entry.PreviewPreparations.Add(Rope);

			FCommissionPreparationViewData Lantern;
			Lantern.Preparation.Type = ECommissionPreparationType::Item;
			Lantern.Preparation.ContentID = FName(*FString::Printf(TEXT("Preview.Lantern.%d"), I));
			Lantern.DisplayName = FText::FromString(FString::Printf(TEXT("Lantern %d"), I));
			Lantern.AvailableCount = 2;
			Entry.PreviewPreparations.Add(Lantern);

			CommissionAssets.Add(Entry);
		}
		// An out-of-range empty row must not prevent the first three from displaying.
		CommissionAssets.AddDefaulted();
		Package->SetDirtyFlag(false);
	}
};

void TestSourceAssetsUnchanged(FAutomationTestBase* Test, const FPreviewTestContext& Context)
{
	Test->TestTrue(
		TEXT("Campaign still references the original content catalog"),
		Context.Campaign->ContentCatalog == Context.ExpectedCampaignCatalog);
	Test->TestTrue(
		TEXT("Catalog day references are unchanged"),
		Context.Catalog->Days == Context.ExpectedCatalogDays);
	Test->TestTrue(
		TEXT("Catalog clue references are unchanged"),
		Context.Catalog->Clues == Context.ExpectedCatalogClues);
	Test->TestEqual(TEXT("Day number is unchanged"), Context.Day->DayNumber, Context.ExpectedDayNumber);
	Test->TestEqual(TEXT("Day title is unchanged"), Context.Day->DayTitle.ToString(), Context.ExpectedDayTitle);
	Test->TestEqual(
		TEXT("Day legacy-writing flag is unchanged"),
		Context.Day->bAllowLegacyDayWithoutWriting,
		Context.bExpectedAllowLegacyDayWithoutWriting);
	TArray<FName> ActualWritingSectionIDs;
	for (const FDailyWritingSection& Section : Context.Day->DailyWriting.Sections)
	{
		ActualWritingSectionIDs.Add(Section.SectionID);
	}
	Test->TestTrue(
		TEXT("Day writing section identities are unchanged"),
		ActualWritingSectionIDs == Context.ExpectedWritingSectionIDs);
	Test->TestEqual(TEXT("Clue A ID is unchanged"), Context.ClueA->ClueID, Context.ExpectedClueAID);
	Test->TestEqual(TEXT("Clue A title is unchanged"), Context.ClueA->Title.ToString(), Context.ExpectedClueATitle);
	Test->TestEqual(TEXT("Clue B ID is unchanged"), Context.ClueB->ClueID, Context.ExpectedClueBID);
	Test->TestEqual(TEXT("Clue B title is unchanged"), Context.ClueB->Title.ToString(), Context.ExpectedClueBTitle);
	Test->TestFalse(TEXT("Source asset package remains clean"), Context.Campaign->GetOutermost()->IsDirty());
}

void TestGameInstanceWasNotSeeded(FAutomationTestBase* Test, UGameInstance* GameInstance, const FString& Label)
{
	if (GameInstance == nullptr)
	{
		return;
	}
	if (UClueSubsystem* Clues = GameInstance->GetSubsystem<UClueSubsystem>())
	{
		Test->TestFalse(*FString::Printf(TEXT("%s has no preview clue A"), *Label), Clues->HasClue(TEXT("Clue.Preview.A")));
		Test->TestFalse(*FString::Printf(TEXT("%s has no preview clue B"), *Label), Clues->HasClue(TEXT("Clue.Preview.B")));
	}
	if (UDailyWritingSubsystem* Writing = GameInstance->GetSubsystem<UDailyWritingSubsystem>())
	{
		Test->TestNotEqual(*FString::Printf(TEXT("%s did not begin the preview day"), *Label), Writing->GetCurrentDay(), 7);
	}
	if (UCommissionSubsystem* Commissions =
		GameInstance->GetSubsystem<UCommissionSubsystem>())
	{
		Test->TestTrue(
			*FString::Printf(TEXT("%s has no pending formal commission ID"), *Label),
			Commissions->GetPendingDispatchCommissionID().IsNone());
		Test->TestNull(
			*FString::Printf(TEXT("%s has no pending formal commission asset"), *Label),
			Commissions->GetPendingDispatchCommissionDefinition());
		Test->TestFalse(
			*FString::Printf(TEXT("%s has no formal commission draft"), *Label),
			Commissions->HasCurrentDraft());
		Test->TestTrue(
			*FString::Printf(TEXT("%s has no formal commission instance"), *Label),
			Commissions->GetCommissionInstances().IsEmpty());
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStartPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStartPreviewCommand::Update()
{
	if (GUnrealEd == nullptr || !IsEditorPlaySessionFullyIdle())
	{
		Test->AddError(TEXT("Lifecycle test requires an idle editor play session."));
		return true;
	}

	const FStoryCluePreviewRequest Request = Context->MakeValidRequest();
	Test->TestTrue(TEXT("Preview starts"), Context->Coordinator->StartCluePreview(Request));
	Test->TestEqual(
		TEXT("Start enters Starting state"),
		Context->Coordinator->GetState(),
		EStoryUIPreviewState::Starting);
	Test->TestTrue(TEXT("Starting counts as an owned preview run"), Context->Coordinator->IsPreviewRunning());
	Test->TestFalse(
		TEXT("A duplicate start is refused"),
		Context->Coordinator->StartCluePreview(Request));
	Test->TestEqual(
		TEXT("Duplicate refusal does not take the active run out of Starting"),
		Context->Coordinator->GetState(),
		EStoryUIPreviewState::Starting);
	Test->TestFalse(
		TEXT("Request assets remain clean while PIE is requested"),
		Context->Campaign->GetOutermost()->IsDirty());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStartCommissionPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStartCommissionPreviewCommand::Update()
{
	if (GUnrealEd == nullptr || !IsEditorPlaySessionFullyIdle())
	{
		Test->AddError(TEXT("Commission preview test requires an idle editor play session."));
		return true;
	}

	Test->TestTrue(TEXT("Commission preview starts without story inputs"),
		Context->Coordinator->StartCommissionPreview(
			Context->MakeValidCommissionRequest()));
	Test->TestEqual(TEXT("Commission start enters Starting state"),
		Context->Coordinator->GetState(),
		EStoryUIPreviewState::Starting);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForPreviewRunningCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForPreviewRunningCommand::Update()
{
	if (Context->Coordinator->GetState() == EStoryUIPreviewState::Running)
	{
		return true;
	}
	if (Context->Coordinator->GetState() == EStoryUIPreviewState::Failed)
	{
		Test->AddError(FString::Printf(
			TEXT("Preview failed while waiting to run: %s"),
			*Context->Coordinator->GetLastError().ToString()));
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for the isolated PIE preview to reach Running."));
		Context->Coordinator->StopPreview();
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FInspectPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FInspectPreviewCommand::Update()
{
	Test->TestEqual(
		TEXT("Story preview creates exactly one PIE GameInstance"),
		FindAllPIEGameInstances().Num(),
		1);
	UGameInstance* PIEGameInstance = FindPIEGameInstance();
	Test->TestNotNull(TEXT("A PIE GameInstance exists"), PIEGameInstance);
	if (PIEGameInstance == nullptr)
	{
		return true;
	}

	UClueSubsystem* PIEClues = PIEGameInstance->GetSubsystem<UClueSubsystem>();
	UDailyWritingSubsystem* PIEWriting = PIEGameInstance->GetSubsystem<UDailyWritingSubsystem>();
	Test->TestNotNull(TEXT("PIE owns a clue subsystem"), PIEClues);
	Test->TestNotNull(TEXT("PIE owns a writing subsystem"), PIEWriting);
	if (PIEClues != nullptr)
	{
		Test->TestTrue(TEXT("PIE clue A is collected"), PIEClues->HasClue(TEXT("Clue.Preview.A")));
		Test->TestTrue(TEXT("PIE clue B is collected"), PIEClues->HasClue(TEXT("Clue.Preview.B")));

		const TArray<FCollectedClueRecord> Records = PIEClues->GetCollectedClueRecords();
		const bool bEveryRecordHasPreviewContext = Records.Num() == 2
			&& Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
			{
				return Record.ClueID == TEXT("Clue.Preview.A")
					&& Record.AcquiredDay == 7
					&& Record.SourceID == TEXT("Editor.UIPreview")
					&& Record.CommissionID.IsNone();
			})
			&& Records.ContainsByPredicate([](const FCollectedClueRecord& Record)
			{
				return Record.ClueID == TEXT("Clue.Preview.B")
					&& Record.AcquiredDay == 7
					&& Record.SourceID == TEXT("Editor.UIPreview")
					&& Record.CommissionID.IsNone();
			});
		Test->TestTrue(TEXT("Only the selected clues receive preview acquisition context"), bEveryRecordHasPreviewContext);
	}
	if (PIEWriting != nullptr)
	{
		Test->TestEqual(TEXT("PIE writing day"), PIEWriting->GetCurrentDay(), 7);
	}

	UPlayerNotebookWidget* Notebook = Context->Coordinator->GetActiveNotebookForTesting();
	Test->TestNotNull(TEXT("Real notebook is in the PIE viewport"), Notebook);
	if (Notebook != nullptr)
	{
		Test->TestTrue(TEXT("Notebook was added to a viewport"), Notebook->IsInViewport());
		Test->TestTrue(TEXT("Notebook belongs to the PIE world"), Notebook->GetWorld() != nullptr
			&& Notebook->GetWorld()->WorldType == EWorldType::PIE);
	}
	for (UGameInstance* OtherGameInstance : FindAllPIEGameInstances())
	{
		if (OtherGameInstance != PIEGameInstance)
		{
			TestGameInstanceWasNotSeeded(Test, OtherGameInstance, TEXT("Other PIE GameInstance"));
		}
	}

	Test->TestEqual(TEXT("Coordinator reaches Running"), Context->Coordinator->GetState(), EStoryUIPreviewState::Running);
	TestSourceAssetsUnchanged(Test, *Context);
	Test->TestTrue(TEXT("Starting was broadcast"), Context->ObservedStates.Contains(EStoryUIPreviewState::Starting));
	Test->TestTrue(TEXT("Running was broadcast"), Context->ObservedStates.Contains(EStoryUIPreviewState::Running));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FInspectCommissionSelectionCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FInspectCommissionSelectionCommand::Update()
{
	UCommissionSelectionUIBase* Selection =
		Context->Coordinator->GetActiveCommissionSelectionForTesting();
	Test->TestNotNull(TEXT("Commission selection Widget exists in PIE"), Selection);
	Test->TestNull(TEXT("Commission preview never creates the clue notebook"),
		Context->Coordinator->GetActiveNotebookForTesting());
	if (Selection == nullptr)
	{
		return true;
	}

	Test->TestTrue(TEXT("Commission selection Widget is in the viewport"),
		Selection->IsInViewport());
	Test->TestEqual(TEXT("Commission selection owns exactly three preview definitions"),
		Selection->AvailableCommissions.Num(), 3);
	if (!Context->CommissionAssets.IsEmpty())
	{
		for (int32 I = 0; I < Selection->AvailableCommissions.Num(); ++I)
		{
			Test->TestEqual(TEXT("Configured DA order reaches actual selection page"),
				Selection->AvailableCommissions[I]->Display.QuestTitle.ToString(),
				Context->CommissionAssets[I].Commission->Display.QuestTitle.ToString());
			Test->TestNotEqual(TEXT("Selection exposes a snapshot, never source DA"),
				Selection->AvailableCommissions[I].Get(), Context->CommissionAssets[I].Commission.Get());
		}
	}
	for (UCommissionDefinition* Definition : Selection->AvailableCommissions)
	{
		Test->TestNotNull(TEXT("Preview definition exists"), Definition);
		if (Definition != nullptr)
		{
			Test->TestTrue(TEXT("Preview definition is transient"),
				Definition->HasAnyFlags(RF_Transient));
			Test->TestTrue(TEXT("Preview definition is owned by the selection session"),
				Definition->GetOuter()->IsA<UStoryCommissionPreviewSession>());
		}
	}

	UGameInstance* PIEGameInstance = FindPIEGameInstance();
	TestGameInstanceWasNotSeeded(Test, PIEGameInstance, TEXT("Commission PIE GameInstance"));
	TestSourceAssetsUnchanged(Test, *Context);
	auto* Row = Cast<UHorizontalBox>(Selection->GetWidgetFromName(TEXT("Box_CommissionCards")));
	if (!Test->TestNotNull(TEXT("Card row exists"), Row)) return true;
	auto* Card = Cast<UCommissionCardWidgetBase>(Row->GetChildAt(1));
	if (!Test->TestNotNull(TEXT("Second card exists"), Card)) return true;
	Test->TestTrue(TEXT("Clicking a card requests its dossier"), Card->RequestSelection());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FReturnFromCommissionSelectionCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FReturnFromCommissionSelectionCommand::Update()
{
	UCommissionSelectionUIBase* Selection =
		Context->Coordinator->GetActiveCommissionSelectionForTesting();
	if (!Test->TestNotNull(TEXT("Selection page exists before return"), Selection)) return true;
	auto* Return = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection")));
	if (Test->TestNotNull(TEXT("Selection return arrow exists"), Return))
	{
		Return->OnClicked.Broadcast();
		Test->TestEqual(TEXT("Selection return stops the isolated preview"),
			Context->Coordinator->GetState(), EStoryUIPreviewState::Stopping);
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FInspectCommissionDispatchCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FInspectCommissionDispatchCommand::Update()
{
	UCommissionSelectionUIBase* Selection =
		Context->Coordinator->GetActiveCommissionSelectionForTesting();
	UUserWidget* DispatchWidget =
		Context->Coordinator->GetActiveCommissionDispatchForTesting();
	Test->TestNotNull(TEXT("Coordinator retains preview data owner after selection"),
		Selection);
	Test->TestFalse(TEXT("Selection page leaves the viewport after the dossier arrow"),
		Selection != nullptr && Selection->IsInViewport());
	Test->TestNotNull(TEXT("Dossier arrow opens the dispatch dossier Widget"),
		DispatchWidget);
	if (DispatchWidget != nullptr)
	{
		Test->TestTrue(TEXT("Dispatch dossier is in the PIE viewport"),
			DispatchWidget->IsInViewport());
		if (!Context->CommissionAssets.IsEmpty())
		{
			const auto* Commission = Context->CommissionAssets[1].Commission.Get();
			const auto* NPC = Context->CommissionAssets[1].NPC.Get();
			auto CheckText = [&](const TCHAR* Name, const FText& Expected)
			{
				auto* Text = Cast<UTextBlock>(DispatchWidget->GetWidgetFromName(Name));
				if (Test->TestNotNull(Name, Text)) Test->TestEqual(Name, Text->GetText().ToString(), Expected.ToString());
			};
			CheckText(TEXT("Text_CommissionTitle"), Commission->Display.QuestTitle);
			CheckText(TEXT("Text_CommissionDescription"), Commission->Display.QuestDescription);
			CheckText(TEXT("Text_SpecialRequirements"), Commission->SpecialRequirements);
			CheckText(TEXT("Text_NPCName"), NPC->DisplayName);
			CheckText(TEXT("Text_NPCDescription"), NPC->Description);
			CheckText(TEXT("Text_NPCStatus"), NPC->DispatchStatusText);
			CheckText(TEXT("Text_NPCReaction"), Commission->DefaultPreviewReactionText);
			auto CheckImage = [&](const TCHAR* Name, UObject* Expected)
			{
				auto* Image = Cast<UImage>(DispatchWidget->GetWidgetFromName(Name));
				if (Test->TestNotNull(Name, Image)) Test->TestEqual(Name, Image->GetBrush().GetResourceObject(), Expected);
			};
			CheckImage(TEXT("Image_Commission"), Commission->Display.QuestDetailImage.Get());
			CheckImage(TEXT("Image_NPCPortrait"), NPC->Portrait.Get());
			Test->TestFalse(TEXT("Reading and displaying source DAs does not dirty their package"), Context->Package->IsDirty());
		}
	}
	TestGameInstanceWasNotSeeded(
		Test,
		FindPIEGameInstance(),
		TEXT("Commission PIE GameInstance after selection"));
	return true;
}

class FPrepareDraftAndReturnCommand : public IAutomationLatentCommand
{
public:
    FPrepareDraftAndReturnCommand(TSharedRef<FPreviewTestContext> InContext, FAutomationTestBase* InTest)
        : Context(InContext), Test(InTest) {}
    bool Update() override
    {
        auto* Dossier = Cast<UCommissionDispatchUIBase>(Context->Coordinator->GetActiveCommissionDispatchForTesting());
        if (!Dossier) { Test->AddError(TEXT("Dossier disappeared during navigation")); return true; }
        if (Started == 0.) Started = FPlatformTime::Seconds();
        if (FPlatformTime::Seconds() - Started > 20.) { Test->AddError(TEXT("Desk navigation timed out")); return true; }
        auto* Content = Dossier->GetWidgetFromName(TEXT("Canvas_DeskContent"));
        if (!Content) { Test->AddError(TEXT("Authored desk missing")); return true; }
        if (Phase == 0)
        {
            if (!Resident.IsValid()) Resident = Dossier->GetPreparationPage();
            auto* Child = Cast<UUserWidget>(Dossier->GetWidgetFromName(FName(*FString::Printf(TEXT("PreparationSlot_%d"), Index + 1))));
            auto* Button = Child ? Cast<UButton>(Child->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
            if (!Button) { Test->AddError(TEXT("Real slot button missing")); return true; }
            Button->OnClicked.Broadcast();
            Test->TestTrue(TEXT("Slot click starts pan in PIE"), Dossier->IsPreparationPageOpen());
            Test->TestFalse(TEXT("Repeated open is rejected"), Dossier->OpenPreparationPageForSlot(Index));
            Phase = 1;
            return false;
        }
        if (Phase == 1)
        {
            if (Content->GetRenderTransform().Translation.X != -850.f) return false;
            auto* Page = Dossier->GetPreparationPage();
            if (!Page) { Test->AddError(TEXT("Resident page missing")); return true; }
            Test->TestTrue(TEXT("Same resident page across all slots"), Page == Resident.Get());
            Test->TestFalse(TEXT("Sheet is not a separate viewport"), Page->IsInViewport());
            Test->TestTrue(TEXT("Same dossier stays in viewport"), Dossier->IsInViewport());
            auto* Label = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_SelectedPreparationSlot")));
            static const TCHAR* SlotNumerals[] = {TEXT("I"), TEXT("II"), TEXT("III")};
            Test->TestTrue(TEXT("Selected slot label"), Label && Label->GetText().ToString() ==
                FString::Printf(TEXT("准备位 · %s"), SlotNumerals[Index]));
            auto* Button = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ReturnToDossier")));
            if (!Button) { Test->AddError(TEXT("Return button missing")); return true; }
            Test->TestTrue(TEXT("Sheet endpoint focuses return button"), Button->HasUserFocus(Dossier->GetOwningPlayer()));
            const FKeyEvent Tab(EKeys::Tab, FModifierKeysState(), 0, false, 0, 0);
            FSlateApplication::Get().ProcessKeyDownEvent(Tab);
            Test->TestTrue(TEXT("Tab stays within active sheet"),
                Page->HasUserFocus(Dossier->GetOwningPlayer())
                || Page->HasUserFocusedDescendants(Dossier->GetOwningPlayer()));
            Test->TestFalse(TEXT("Tab does not focus offscreen dossier"),
                Dossier->HasUserFocus(Dossier->GetOwningPlayer()));
            if (Index == 2 && !bResetChecked)
            {
                bResetChecked = true;
                Button->SetUserFocus(Dossier->GetOwningPlayer());
                const auto Available = Dossier->GetAvailablePreviewPreparations();
                Dossier->InitializePreviewDraft(Context->CommissionAssets[1].Commission.Get(), Context->CommissionAssets[1].NPC.Get(), Available);
                Test->TestFalse(TEXT("Reset does not leave focus on offscreen return"), Button->HasUserFocus(Dossier->GetOwningPlayer()));
                Phase = 0;
                return false;
            }
            if (Index == 1)
            {
                const FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
                FSlateApplication::Get().ProcessKeyDownEvent(Escape);
                Test->TestFalse(TEXT("Esc routed through focused child returns desk"), Dossier->IsPreparationPageOpen());
            }
            else Button->OnClicked.Broadcast();
            Phase = 2;
            return false;
        }
        if (Content->GetRenderTransform().Translation.X != 0.f) return false;
        Test->TestFalse(TEXT("Return closes navigation"), Dossier->IsPreparationPageOpen());
        Test->TestEqual(TEXT("Slot index survives return"), Dossier->GetSelectedPreparationSlotIndex(), Index);
        auto* FocusChild = Cast<UUserWidget>(Dossier->GetWidgetFromName(FName(*FString::Printf(TEXT("PreparationSlot_%d"), Index + 1))));
        auto* FocusButton = FocusChild ? Cast<UButton>(FocusChild->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
        Test->TestTrue(TEXT("Return restores current slot focus"), FocusButton && FocusButton->HasUserFocus(Dossier->GetOwningPlayer()));
        const FKeyEvent DossierTab(EKeys::Tab, FModifierKeysState(), 0, false, 0, 0);
        for (int32 NavigationStep = 0; NavigationStep < 4; ++NavigationStep)
        {
            FSlateApplication::Get().ProcessKeyDownEvent(DossierTab);
            auto* OffscreenButton = Cast<UButton>(Dossier->GetPreparationPage()->GetWidgetFromName(TEXT("Button_ReturnToDossier")));
            Test->TestFalse(TEXT("Dossier Tab cannot reach offscreen sheet"), OffscreenButton->HasUserFocus(Dossier->GetOwningPlayer()));
        }
        TestGameInstanceWasNotSeeded(Test, FindPIEGameInstance(), TEXT("After navigation"));
        for (const auto& Ref : Dossier->GetPreviewDraftSlots()) Test->TestFalse(TEXT("No item assigned"), Ref.IsValid());
        if (++Index < 3) { Phase = 0; return false; }
        Test->TestTrue(TEXT("Slot selection accepted"), Dossier->SelectPreparationSlot(0));
        Test->TestTrue(TEXT("Existing preview-only draft API preserved"), Dossier->ChoosePreviewPreparation(0));
        Test->TestTrue(TEXT("Draft retains chosen preparation"), Dossier->GetPreviewDraftSlots()[0].IsValid());
        Dossier->RequestReturn();
        return true;
    }
private:
    TSharedRef<FPreviewTestContext> Context;
    FAutomationTestBase* Test;
    TWeakObjectPtr<UUserWidget> Resident;
    int32 Index = 0;
    int32 Phase = 0;
    double Started = 0.;
    bool bResetChecked = false;
};

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FInspectReturnedSelectionCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FInspectReturnedSelectionCommand::Update()
{
	Test->TestNull(TEXT("Return removes the dossier from the viewport"),
		Context->Coordinator->GetActiveCommissionDispatchForTesting());
	UCommissionSelectionUIBase* Selection =
		Context->Coordinator->GetActiveCommissionSelectionForTesting();
	Test->TestNotNull(TEXT("Return restores the selection page"), Selection);
	if (Selection != nullptr)
	{
		Test->TestTrue(TEXT("Selection page is back in the viewport"),
			Selection->IsInViewport());
		Test->TestEqual(TEXT("Returning retains the previously chosen commission"),
			Selection->SelectedCommissionIndex, 1);
		auto* ViewDossier = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ViewDossier")));
		if (Test->TestNotNull(TEXT("Dossier arrow remains available"), ViewDossier))
			Test->TestTrue(TEXT("Right arrow can reopen the retained commission"), ViewDossier->GetIsEnabled());
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FReselectAndConfirmCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FReselectAndConfirmCommand::Update()
{
	UCommissionSelectionUIBase* Selection =
		Context->Coordinator->GetActiveCommissionSelectionForTesting();
	Test->TestNotNull(TEXT("Selection page exists for reselect"), Selection);
	if (Selection == nullptr)
	{
		return true;
	}
	auto* Row = Cast<UHorizontalBox>(Selection->GetWidgetFromName(TEXT("Box_CommissionCards")));
	if (!Test->TestNotNull(TEXT("Returned card row"), Row)) return true;
	auto* Card = Cast<UCommissionCardWidgetBase>(Row->GetChildAt(0));
	if (!Test->TestNotNull(TEXT("First card on return"), Card)) return true;
	Test->TestTrue(TEXT("Clicking a different card opens it directly"), Card->RequestSelection());

	UCommissionDispatchUIBase* Dossier = Cast<UCommissionDispatchUIBase>(
		Context->Coordinator->GetActiveCommissionDispatchForTesting());
	Test->TestNotNull(TEXT("Reselect opens a fresh dossier"), Dossier);
	if (Dossier == nullptr)
	{
		return true;
	}
	for (int32 I = 0; I < 3; ++I)
	{
		Test->TestTrue(*FString::Printf(TEXT("Fresh dossier slot %d is empty"), I),
			!Dossier->GetPreviewDraftSlots()[I].IsValid());
	}
	Test->TestTrue(TEXT("Slot selection is accepted"), Dossier->SelectPreparationSlot(0));
	Test->TestTrue(TEXT("Preview preparation is chosen"), Dossier->ChoosePreviewPreparation(0));
	Test->TestTrue(TEXT("Preview dispatch confirms"), Dossier->RequestPreviewDispatch());
	Test->TestTrue(TEXT("Second confirmation is refused"), !Dossier->RequestPreviewDispatch());

	const FCommissionDispatchPreviewResult* Result =
		Context->Coordinator->GetLastCommissionPreviewResultForTesting();
	Test->TestNotNull(TEXT("Confirmation stores one preview result"), Result);
	if (Result != nullptr)
	{
		Test->TestEqual(TEXT("Preview result matches the reselected commission"),
			Result->CommissionID, FName(TEXT("Authored.Commission.0")));
	}

	Test->TestFalse(TEXT("Source asset package remains clean after confirmation"),
		Context->Package->IsDirty());
	if (UGameInstance* PIEGameInstance = FindPIEGameInstance())
	{
		if (UCommissionSubsystem* Commissions = PIEGameInstance->GetSubsystem<UCommissionSubsystem>())
		{
			Test->TestTrue(TEXT("No real commission instance is created"),
				Commissions->GetCommissionInstances().IsEmpty());
		}
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStopPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStopPreviewCommand::Update()
{
	Context->Coordinator->StopPreview();
	Test->TestEqual(TEXT("Stop enters Stopping state"), Context->Coordinator->GetState(), EStoryUIPreviewState::Stopping);
	Test->TestTrue(TEXT("Stopping still counts as an owned preview run"), Context->Coordinator->IsPreviewRunning());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FEditCommissionSourceCommand, TSharedRef<FPreviewTestContext>, Context);
bool FEditCommissionSourceCommand::Update()
{
	Context->CommissionAssets[1].Commission->Display.QuestTitle = FText::FromString(TEXT("Edited between preview runs"));
	Context->CommissionAssets[1].NPC->DisplayName = FText::FromString(TEXT("Edited NPC between preview runs"));
	Context->CommissionAssets[1].NPC->Portrait.Reset();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(
	FEndPreviewExternallyCommand,
	FAutomationTestBase*, Test);

bool FEndPreviewExternallyCommand::Update()
{
	if (GUnrealEd == nullptr || !GUnrealEd->IsPlayingSessionInEditor())
	{
		Test->AddError(TEXT("External EndPIE test requires an active editor play session."));
		return true;
	}
	GUnrealEd->RequestEndPlayMap();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForPreviewStoppedCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForPreviewStoppedCommand::Update()
{
	const bool bEditorSessionIdle = IsEditorPlaySessionFullyIdle();
	if (!Context->Coordinator->IsPreviewRunning() && bEditorSessionIdle)
	{
		Test->TestEqual(TEXT("EndPIE returns coordinator to Stopped"), Context->Coordinator->GetState(), EStoryUIPreviewState::Stopped);
		Test->TestNull(TEXT("EndPIE clears the active notebook"), Context->Coordinator->GetActiveNotebookForTesting());
		Test->TestNull(TEXT("EndPIE clears the commission selection"),
			Context->Coordinator->GetActiveCommissionSelectionForTesting());
		Test->TestNull(TEXT("EndPIE clears the commission dispatch page"),
			Context->Coordinator->GetActiveCommissionDispatchForTesting());
		Test->TestTrue(TEXT("Stopped was broadcast"), Context->ObservedStates.Contains(EStoryUIPreviewState::Stopped));
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for isolated PIE preview cleanup."));
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FRestartPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FRestartPreviewCommand::Update()
{
	Test->TestTrue(
		TEXT("A second preview starts cleanly after EndPIE"),
		Context->Coordinator->StartCluePreview(Context->MakeValidRequest()));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FVerifyLifecycleTransitionsCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FVerifyLifecycleTransitionsCommand::Update()
{
	const TArray<EStoryUIPreviewState> ExpectedStates = {
		EStoryUIPreviewState::Starting,
		EStoryUIPreviewState::Running,
		EStoryUIPreviewState::Stopped,
		EStoryUIPreviewState::Starting,
		EStoryUIPreviewState::Running,
		EStoryUIPreviewState::Stopping,
		EStoryUIPreviewState::Stopped
	};
	Test->TestTrue(
		TEXT("External EndPIE and owned stop broadcast exact lifecycle transitions"),
		Context->ObservedStates == ExpectedStates);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStartFailingPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStartFailingPreviewCommand::Update()
{
	Test->TestTrue(
		TEXT("Failure fixture preview request starts"),
		Context->Coordinator->StartCluePreview(Context->MakeValidRequest()));
	Context->Catalog->Clues = {Context->ClueA, Context->ConflictingClueB};
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForFailedPreviewCleanupCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForFailedPreviewCleanupCommand::Update()
{
	if (Context->Coordinator->GetState() == EStoryUIPreviewState::Running)
	{
		Test->AddError(TEXT(
			"Coordinator seeded a different catalog clue that reused the selected clue ID."));
		Context->Catalog->Clues = {Context->ClueA, Context->ClueB};
		return true;
	}

	const bool bEditorSessionIdle = IsEditorPlaySessionFullyIdle();
	if (!Context->Coordinator->IsPreviewRunning() && bEditorSessionIdle)
	{
		Test->TestEqual(
			TEXT("Post-start failure remains Failed after EndPIE"),
			Context->Coordinator->GetState(),
			EStoryUIPreviewState::Failed);
		Test->TestTrue(
			TEXT("Post-start failure remains actionable after a reentrant start attempt"),
			Context->Coordinator->GetLastError().ToString().Contains(
				Context->ClueB->GetPathName()));
		Test->TestNull(
			TEXT("Failed EndPIE clears the active notebook"),
			Context->Coordinator->GetActiveNotebookForTesting());
		const TArray<EStoryUIPreviewState> ExpectedFailureStates = {
			EStoryUIPreviewState::Starting,
			EStoryUIPreviewState::Stopping,
			EStoryUIPreviewState::Failed
		};
		Test->TestTrue(
			TEXT("Post-start failure remains Stopping until EndPIE completes"),
			Context->ObservedStates == ExpectedFailureStates);

		Context->Catalog->Clues = {Context->ClueA, Context->ClueB};
		Test->TestTrue(
			TEXT("A clean preview can restart after post-start failure cleanup"),
			Context->Coordinator->StartCluePreview(Context->MakeValidRequest()));
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for failed preview cleanup."));
		Context->Catalog->Clues = {Context->ClueA, Context->ClueB};
		Context->Coordinator->StopPreview();
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FStartSameValueReplacementCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FStartSameValueReplacementCommand::Update()
{
	if (GUnrealEd == nullptr || !IsEditorPlaySessionFullyIdle())
	{
		Test->AddError(TEXT("Ownership replacement test requires an idle editor play session."));
		return true;
	}

	const FStoryCluePreviewRequest Request = Context->MakeValidRequest();
	Test->TestTrue(TEXT("Owned preview request starts before replacement"), Context->Coordinator->StartCluePreview(Request));
	Context->ExternalRequestIdentity = QueueSameValueExternalRequest(Request);
	Test->TestTrue(TEXT("Same-value external replacement has a request identity"),
		Context->ExternalRequestIdentity.IsValid());
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForReplacementOwnershipFailureCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForReplacementOwnershipFailureCommand::Update()
{
	const EStoryUIPreviewState State = Context->Coordinator->GetState();
	if (State == EStoryUIPreviewState::Running)
	{
		Test->AddError(TEXT("Coordinator accepted a same-value external PIE session as its own."));
		Context->Coordinator->StopPreview();
		return true;
	}
	if (State == EStoryUIPreviewState::Failed)
	{
		const TOptional<FPlayInEditorSessionInfo> SessionInfo = GUnrealEd != nullptr
			? GUnrealEd->GetPlayInEditorSessionInfo()
			: TOptional<FPlayInEditorSessionInfo>();
		const bool bExternalSessionIsActive = GUnrealEd != nullptr
			&& GUnrealEd->IsPlayingSessionInEditor()
			&& SessionInfo.IsSet()
			&& SessionInfo->OriginalRequestParams.EditorPlaySettings == Context->ExternalRequestIdentity.Get();
		if (!bExternalSessionIsActive)
		{
			if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
			{
				Test->AddError(TEXT("Timed out waiting for the unrelated replacement PIE session to become active."));
			}
			return FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds;
		}

		Test->TestFalse(TEXT("Ownership failure releases coordinator ownership before Failed listeners run"),
			Context->Coordinator->IsPreviewRunning());
		Test->TestTrue(TEXT("Ownership failure is actionable"),
			Context->Coordinator->GetLastError().ToString().Contains(TEXT("lost ownership")));
		Test->TestNull(TEXT("Unrelated PIE receives no notebook"), Context->Coordinator->GetActiveNotebookForTesting());
		Test->TestTrue(TEXT("Reentrant StopPreview does not end the unrelated active session"),
			GUnrealEd != nullptr && GUnrealEd->IsPlayingSessionInEditor());

		Test->TestTrue(TEXT("Unrelated active session keeps its exact request identity"),
			SessionInfo.IsSet()
			&& SessionInfo->OriginalRequestParams.EditorPlaySettings == Context->ExternalRequestIdentity.Get());
		for (UGameInstance* GameInstance : FindAllPIEGameInstances())
		{
			TestGameInstanceWasNotSeeded(Test, GameInstance, TEXT("Unrelated PIE GameInstance"));
		}
		TestSourceAssetsUnchanged(Test, *Context);
		GUnrealEd->RequestEndPlayMap();
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for same-value replacement ownership failure."));
		if (GUnrealEd != nullptr && GUnrealEd->IsPlaySessionInProgress())
		{
			GUnrealEd->RequestEndPlayMap();
		}
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForReplacementSessionIdleCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForReplacementSessionIdleCommand::Update()
{
	if (IsEditorPlaySessionFullyIdle())
	{
		Test->TestEqual(TEXT("Unrelated EndPIE leaves the released coordinator Failed"),
			Context->Coordinator->GetState(), EStoryUIPreviewState::Failed);
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out ending the unrelated replacement PIE session."));
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FQueueActiveReplacementAndStopCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FQueueActiveReplacementAndStopCommand::Update()
{
	Context->ExternalRequestIdentity = QueueSameValueExternalRequest(Context->MakeValidRequest());
	Test->TestTrue(TEXT("External request queues while the owned preview is active"),
		Context->ExternalRequestIdentity.IsValid());
	Context->Coordinator->StopPreview();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForActiveReplacementCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForActiveReplacementCommand::Update()
{
	if (GUnrealEd == nullptr)
	{
		Test->AddError(TEXT("Active replacement test requires GUnrealEd."));
		return true;
	}

	const TOptional<FPlayInEditorSessionInfo> SessionInfo = GUnrealEd->GetPlayInEditorSessionInfo();
	if (SessionInfo.IsSet()
		&& SessionInfo->OriginalRequestParams.EditorPlaySettings == Context->ExternalRequestIdentity.Get())
	{
		for (UGameInstance* GameInstance : FindAllPIEGameInstances())
		{
			TestGameInstanceWasNotSeeded(Test, GameInstance, TEXT("Active external replacement GameInstance"));
		}
		GUnrealEd->RequestEndPlayMap();
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for the unrelated queued request to become the active PIE session."));
		if (GUnrealEd->IsPlaySessionInProgress())
		{
			GUnrealEd->RequestEndPlayMap();
		}
		return true;
	}
	return false;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FQueueActiveReplacementAndDestroyCommand,
	TSharedRef<FPreviewTestContext>, Context,
	FAutomationTestBase*, Test);

bool FQueueActiveReplacementAndDestroyCommand::Update()
{
	Context->ExternalRequestIdentity = QueueSameValueExternalRequest(Context->MakeValidRequest());
	Test->TestTrue(TEXT("External request queues before active coordinator destruction"),
		Context->ExternalRequestIdentity.IsValid());
	Context->Coordinator.Reset();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FWaitForEditorSessionIdleCommand,
	FAutomationTestBase*, Test,
	double, StartTime);

bool FWaitForEditorSessionIdleCommand::Update()
{
	if (IsEditorPlaySessionFullyIdle())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= PreviewTimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for editor play-session cleanup."));
		return true;
	}
	return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorRefusalTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.Refusals",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorRefusalTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	if (GUnrealEd == nullptr)
	{
		AddError(TEXT("GUnrealEd is required for coordinator tests."));
		return false;
	}
	if (!IsEditorPlaySessionFullyIdle())
	{
		AddError(TEXT("Refusal test requires an idle editor play session."));
		return false;
	}

	FStoryUIPreviewCoordinator Coordinator;
	FStoryCluePreviewRequest InvalidRequest;
	TestFalse(TEXT("Invalid requests are refused"), Coordinator.StartCluePreview(InvalidRequest));
	TestEqual(TEXT("Invalid request enters Failed"), Coordinator.GetState(), EStoryUIPreviewState::Failed);
	TestFalse(TEXT("Invalid request never becomes owned"), Coordinator.IsPreviewRunning());
	TestTrue(TEXT("Invalid request reports an actionable error"), !Coordinator.GetLastError().IsEmpty());
	TestFalse(TEXT("Invalid request does not queue PIE"), GUnrealEd->IsPlaySessionInProgress());

	{
		ULevelEditorPlaySettings* DefaultPlaySettings = GetMutableDefault<ULevelEditorPlaySettings>();
		EPlayNetMode OriginalPlayNetMode = EPlayNetMode::PIE_Standalone;
		bool bOriginalRunUnderOneProcess = true;
		int32 OriginalPlayNumberOfClients = 1;
		DefaultPlaySettings->GetPlayNetMode(OriginalPlayNetMode);
		DefaultPlaySettings->GetRunUnderOneProcess(bOriginalRunUnderOneProcess);
		DefaultPlaySettings->GetPlayNumberOfClients(OriginalPlayNumberOfClients);
		const bool bOriginalLaunchSeparateServer = DefaultPlaySettings->bLaunchSeparateServer;

		DefaultPlaySettings->SetPlayNetMode(EPlayNetMode::PIE_Client);
		DefaultPlaySettings->SetRunUnderOneProcess(false);
		DefaultPlaySettings->SetPlayNumberOfClients(3);
		DefaultPlaySettings->bLaunchSeparateServer = true;

		FPreviewTestContext IsolationFixture;
		TestTrue(
			TEXT("Preview starts even when user PIE defaults request multiplayer"),
			IsolationFixture.Coordinator->StartCluePreview(IsolationFixture.MakeValidRequest()));
		const TOptional<FRequestPlaySessionParams> PreviewRequest = GUnrealEd->GetPlaySessionRequest();
		ULevelEditorPlaySettings* PreviewSettings = PreviewRequest.IsSet()
			? PreviewRequest->EditorPlaySettings
			: nullptr;
		TestNotNull(TEXT("Preview queued explicit play settings"), PreviewSettings);
		if (PreviewSettings != nullptr)
		{
			EPlayNetMode ActualPlayNetMode = EPlayNetMode::PIE_Client;
			bool bActualRunUnderOneProcess = false;
			int32 ActualPlayNumberOfClients = 0;
			PreviewSettings->GetPlayNetMode(ActualPlayNetMode);
			PreviewSettings->GetRunUnderOneProcess(bActualRunUnderOneProcess);
			PreviewSettings->GetPlayNumberOfClients(ActualPlayNumberOfClients);
			TestEqual(TEXT("Preview forces standalone net mode"), ActualPlayNetMode, EPlayNetMode::PIE_Standalone);
			TestTrue(TEXT("Preview forces one-process PIE"), bActualRunUnderOneProcess);
			TestEqual(TEXT("Preview forces exactly one client"), ActualPlayNumberOfClients, 1);
			TestFalse(TEXT("Preview never launches a separate server"), PreviewSettings->bLaunchSeparateServer);
		}
		IsolationFixture.Coordinator->StopPreview();

		DefaultPlaySettings->SetPlayNetMode(OriginalPlayNetMode);
		DefaultPlaySettings->SetRunUnderOneProcess(bOriginalRunUnderOneProcess);
		DefaultPlaySettings->SetPlayNumberOfClients(OriginalPlayNumberOfClients);
		DefaultPlaySettings->bLaunchSeparateServer = bOriginalLaunchSeparateServer;
	}

	FPreviewTestContext Fixture;
	FRequestPlaySessionParams UnrelatedParams;
	UnrelatedParams.SessionDestination = EPlaySessionDestinationType::InProcess;
	UnrelatedParams.WorldType = EPlaySessionWorldType::PlayInEditor;
	UnrelatedParams.GlobalMapOverride = Fixture.MakeValidRequest().PreviewMap.GetLongPackageName();
	UnrelatedParams.bAllowOnlineSubsystem = false;
	GUnrealEd->RequestPlaySession(UnrelatedParams);
	TestTrue(TEXT("Unrelated PIE request is queued"), GUnrealEd->IsPlaySessionRequestQueued());

	FStoryUIPreviewCoordinator RefusingCoordinator;
	TestFalse(
		TEXT("An unrelated requested PIE session is refused"),
		RefusingCoordinator.StartCluePreview(Fixture.MakeValidRequest()));
	TestEqual(
		TEXT("Unrelated PIE refusal enters Failed"),
		RefusingCoordinator.GetState(),
		EStoryUIPreviewState::Failed);
	TestTrue(
		TEXT("Unrelated PIE refusal explains ownership"),
		RefusingCoordinator.GetLastError().ToString().Contains(TEXT("play session")));
	TestFalse(TEXT("Coordinator does not take ownership of unrelated PIE"), RefusingCoordinator.IsPreviewRunning());

	GUnrealEd->CancelRequestPlaySession();
	TestFalse(TEXT("Test cleanup cancels the unrelated request"), GUnrealEd->IsPlaySessionInProgress());

	{
		FPreviewTestContext ReentrantFixture;
		ReentrantFixture.Coordinator->OnPreviewStateChanged().AddLambda(
			[&ReentrantFixture](const EStoryUIPreviewState State)
			{
				if (State == EStoryUIPreviewState::Starting)
				{
					ReentrantFixture.Coordinator->StopPreview();
				}
			});
		TestFalse(
			TEXT("A reentrant stop cancels StartCluePreview"),
			ReentrantFixture.Coordinator->StartCluePreview(ReentrantFixture.MakeValidRequest()));
		TestEqual(
			TEXT("Reentrant stop leaves the coordinator Stopped"),
			ReentrantFixture.Coordinator->GetState(),
			EStoryUIPreviewState::Stopped);
		TestFalse(
			TEXT("Reentrant stop releases preview ownership"),
			ReentrantFixture.Coordinator->IsPreviewRunning());
		TestFalse(
			TEXT("Reentrant stop leaves no queued PIE request"),
			GUnrealEd->IsPlaySessionInProgress());
	}

	{
		FPreviewTestContext CanceledFixture;
		TestTrue(
			TEXT("Cancelable preview request starts"),
			CanceledFixture.Coordinator->StartCluePreview(CanceledFixture.MakeValidRequest()));
		GUnrealEd->CancelRequestPlaySession();
		TestEqual(
			TEXT("External PIE cancellation enters Failed"),
			CanceledFixture.Coordinator->GetState(),
			EStoryUIPreviewState::Failed);
		TestFalse(
			TEXT("External PIE cancellation releases preview ownership"),
			CanceledFixture.Coordinator->IsPreviewRunning());
		TestTrue(
			TEXT("External PIE cancellation reports an actionable error"),
			CanceledFixture.Coordinator->GetLastError().ToString().Contains(TEXT("canceled")));
		TestTrue(
			TEXT("Preview can restart after external request cancellation"),
			CanceledFixture.Coordinator->StartCluePreview(CanceledFixture.MakeValidRequest()));
		CanceledFixture.Coordinator->StopPreview();
		TestFalse(
			TEXT("Restarted queued preview stops without residue"),
			GUnrealEd->IsPlaySessionInProgress());
	}

	{
		FPreviewTestContext ReplacedFixture;
		const FStoryCluePreviewRequest Request = ReplacedFixture.MakeValidRequest();
		TestTrue(TEXT("Preview queues before Stop replacement regression"),
			ReplacedFixture.Coordinator->StartCluePreview(Request));
		ULevelEditorPlaySettings* ReplacementIdentity = QueueSameValueExternalRequest(Request);
		TestNotNull(TEXT("External Stop replacement has an identity"), ReplacementIdentity);
		ReplacedFixture.Coordinator->StopPreview();
		const TOptional<FRequestPlaySessionParams> RemainingRequest = GUnrealEd->GetPlaySessionRequest();
		TestTrue(TEXT("Stop leaves a same-value unrelated queued request untouched"),
			RemainingRequest.IsSet() && RemainingRequest->EditorPlaySettings == ReplacementIdentity);
		TestFalse(TEXT("Stop releases only coordinator ownership after queued replacement"),
			ReplacedFixture.Coordinator->IsPreviewRunning());
		GUnrealEd->CancelRequestPlaySession();
	}

	{
		FPreviewTestContext ReplacedFixture;
		const FStoryCluePreviewRequest Request = ReplacedFixture.MakeValidRequest();
		TUniquePtr<FStoryUIPreviewCoordinator> DestroyedCoordinator = MakeUnique<FStoryUIPreviewCoordinator>();
		TestTrue(TEXT("Preview queues before destructor replacement regression"),
			DestroyedCoordinator->StartCluePreview(Request));
		ULevelEditorPlaySettings* ReplacementIdentity = QueueSameValueExternalRequest(Request);
		TestNotNull(TEXT("External destructor replacement has an identity"), ReplacementIdentity);
		DestroyedCoordinator.Reset();
		const TOptional<FRequestPlaySessionParams> RemainingRequest = GUnrealEd->GetPlaySessionRequest();
		TestTrue(TEXT("Destructor leaves a same-value unrelated queued request untouched"),
			RemainingRequest.IsSet() && RemainingRequest->EditorPlaySettings == ReplacementIdentity);
		GUnrealEd->CancelRequestPlaySession();
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorLifecycleTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->ApplyHostilePlayDefaults();

	ADD_LATENT_AUTOMATION_COMMAND(FStartPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPreviewExternallyCommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FRestartPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FVerifyLifecycleTransitionsCommand(Context, this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUICommissionPreviewCoordinatorLifecycleTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.CommissionLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUICommissionPreviewCoordinatorLifecycleTest::RunTest(
	const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->ConfigureCommissionAssets();

	ADD_LATENT_AUTOMATION_COMMAND(FStartCommissionPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(
		Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectCommissionSelectionCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectCommissionDispatchCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FPrepareDraftAndReturnCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectReturnedSelectionCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FReselectAndConfirmCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(
		Context, this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUICommissionSelectionReturnLifecycleTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.CommissionSelectionReturn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUICommissionSelectionReturnLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->ConfigureCommissionAssets();
	ADD_LATENT_AUTOMATION_COMMAND(FStartCommissionPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FReturnFromCommissionSelectionCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryUICommissionAssetsLifecycleTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.CommissionAssetsLifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryUICommissionAssetsLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const auto Context = MakeShared<FPreviewTestContext>();
	Context->ConfigureCommissionAssets();
	for (int32 Run = 0; Run < 2; ++Run)
	{
		if (Run == 1) ADD_LATENT_AUTOMATION_COMMAND(FEditCommissionSourceCommand(Context));
		ADD_LATENT_AUTOMATION_COMMAND(FStartCommissionPreviewCommand(Context, this));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
		ADD_LATENT_AUTOMATION_COMMAND(FInspectCommissionSelectionCommand(Context, this));
		ADD_LATENT_AUTOMATION_COMMAND(FInspectCommissionDispatchCommand(Context, this));
		ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
		ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorFailureCleanupTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.FailureCleanup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorFailureCleanupTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->Coordinator->OnPreviewStateChanged().AddLambda(
		[RawContext = &Context.Get()](const EStoryUIPreviewState State)
		{
			if (State == EStoryUIPreviewState::Stopping)
			{
				RawContext->Coordinator->StartCluePreview(RawContext->MakeValidRequest());
			}
			else if (State == EStoryUIPreviewState::Failed)
			{
				RawContext->Coordinator->StopPreview();
			}
		});

	ADD_LATENT_AUTOMATION_COMMAND(FStartFailingPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForFailedPreviewCleanupCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorOwnershipReplacementTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.OwnershipReplacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorOwnershipReplacementTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->Coordinator->OnPreviewStateChanged().AddLambda(
		[RawContext = &Context.Get()](const EStoryUIPreviewState State)
		{
			if (State == EStoryUIPreviewState::Failed)
			{
				RawContext->Coordinator->StopPreview();
			}
		});

	ADD_LATENT_AUTOMATION_COMMAND(FStartSameValueReplacementCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForReplacementOwnershipFailureCommand(
		Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForReplacementSessionIdleCommand(
		Context, this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryUIPreviewCoordinatorActiveReplacementTest,
	"Dispatch.Editor.StoryWorkspace.PreviewCoordinator.ActiveReplacement",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryUIPreviewCoordinatorActiveReplacementTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();

	ADD_LATENT_AUTOMATION_COMMAND(FStartPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FQueueActiveReplacementAndStopCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForActiveReplacementCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FRestartPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FQueueActiveReplacementAndDestroyCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForActiveReplacementCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForEditorSessionIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests
{
DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FVerifyNotebookWindowPreferencesCommand,
	TSharedRef<FPreviewTestContext>, Context, FAutomationTestBase*, Test);
bool FVerifyNotebookWindowPreferencesCommand::Update()
{
	const ULevelEditorPlaySettings* Settings = GetDefault<ULevelEditorPlaySettings>();
	Test->TestTrue(TEXT("Notebook preview does not replace the user's PIE window size"),
		Context->OriginalNotebookWindowSize == FIntPoint(Settings->NewWindowWidth, Settings->NewWindowHeight));
	Test->TestTrue(TEXT("Notebook preview restores the previous PIE size history"), Context->OriginalNotebookLastSize == Settings->LastSize);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FStartEmptyNotebookQuickPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context, FAutomationTestBase*, Test);
bool FStartEmptyNotebookQuickPreviewCommand::Update()
{
	FStoryNotebookPreviewRequest Request;
	Request.NotebookWidgetClass = GetDefault<UStoryWorkspaceEditorSettings>()->NotebookWidgetClass;
	Request.PreviewMap = UStoryWorkspaceEditorSettings::GetDefaultPreviewMapPath();
	Test->TestTrue(TEXT("Whole notebook can restart with no configured content or Day"), Context->Coordinator->StartNotebookPreview(Request));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FInspectEmptyNotebookQuickPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context, FAutomationTestBase*, Test);
bool FInspectEmptyNotebookQuickPreviewCommand::Update()
{
	UPlayerNotebookWidget* Notebook = Context->Coordinator->GetActiveNotebookForTesting();
	if (!Test->TestNotNull(TEXT("Empty J notebook is active"), Notebook)) return true;
	Test->TestEqual(TEXT("Previous preview clues and legacy samples do not leak into an empty run"), Notebook->GetDisplayedClueRecords().Num(), 0);
	UScrollBox* Scroll = CastChecked<UScrollBox>(Notebook->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
	Test->TestEqual(TEXT("Previous preview commissions do not leak"), Scroll->GetChildrenCount(), 0);
	UWrapBox* Bag = CastChecked<UWrapBox>(Notebook->WidgetTree->FindWidget(TEXT("WrapBox_BagItems")));
	Test->TestEqual(TEXT("Empty inventory still renders its slots"), Bag->GetChildrenCount(), 16);
	UInventorySlotWidget* Slot = CastChecked<UInventorySlotWidget>(CastChecked<USizeBox>(Bag->GetChildAt(0))->GetContent());
	Test->TestFalse(TEXT("Previous inventory does not leak"), Slot->HasItem());
	Test->TestEqual(TEXT("Previous preview Day is not active in the new PIE"), Notebook->GetGameInstance()->GetSubsystem<UDailyWritingSubsystem>()->GetCurrentDay(), INDEX_NONE);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(FStartNotebookQuickPreviewCommand,
	TSharedRef<FPreviewTestContext>, Context, FAutomationTestBase*, Test);
bool FStartNotebookQuickPreviewCommand::Update()
{
	Test->TestTrue(TEXT("Whole notebook preview starts with one clue and authored content"),
		Context->Coordinator->StartNotebookPreview(Context->MakeNotebookRequest()));
	return true;
}

class FInspectNotebookQuickPreviewCommand : public IAutomationLatentCommand
{
	TSharedRef<FPreviewTestContext> Context;
	FAutomationTestBase* Test;
	int32 Step = 0;
	double NextTime = 0.;
public:
	FInspectNotebookQuickPreviewCommand(TSharedRef<FPreviewTestContext> InContext, FAutomationTestBase* InTest)
		: Context(InContext), Test(InTest) {}
	bool Update() override
	{
		if (FPlatformTime::Seconds() < NextTime) return false;
		UPlayerNotebookWidget* Notebook = Context->Coordinator->GetActiveNotebookForTesting();
		if (!Test->TestNotNull(TEXT("Real J notebook is active in PIE"), Notebook)) return true;
		UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(Notebook->WidgetTree->FindWidget(TEXT("WidgetSwitcher_Page")));
		if (!Test->TestNotNull(TEXT("All notebook pages share the real page switcher"), Switcher)) return true;
		auto Click = [&](const TCHAR* Name)
		{
			UButton* Button = Cast<UButton>(Notebook->WidgetTree->FindWidget(Name));
			if (Test->TestNotNull(Name, Button)) Button->OnClicked.Broadcast();
		};
		auto Capture = [&](const TCHAR* Name)
		{
			TArray<FColor> Pixels;
			FIntVector Size;
			if (!Test->TestTrue(TEXT("Read the actual PIE Slate UI"), FSlateApplication::Get().TakeScreenshot(Notebook->TakeWidget(), Pixels, Size))) return;
			UE_LOG(LogTemp, Display, TEXT("NotebookQuickPreview screenshot=%s size=%dx%d local=%s draw=%s"), Name, Size.X, Size.Y,
				*Notebook->GetCachedGeometry().GetLocalSize().ToString(), *Notebook->GetCachedGeometry().GetDrawSize().ToString());
			Test->TestTrue(TEXT("Preview preserves a usable full-book aspect ratio"), Size.Y > 0 && float(Size.X) / Size.Y < 2.f);
			Test->TestTrue(TEXT("Captured evidence includes visible UI pixels"), Pixels.ContainsByPredicate([](const FColor& Pixel)
				{ return Pixel.R > 80 && Pixel.G > 60; }));
			const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/NotebookQuickPreview");
			IFileManager::Get().MakeDirectory(*Directory, true);
			Test->TestTrue(TEXT("Actual PIE page evidence saved"), FFileHelper::CreateBitmap(*(Directory / Name), Size.X, Size.Y, Pixels.GetData()));
		};
		if (Step == 0)
		{
			Test->TestTrue(TEXT("Preview uses an isolated PIE world"), Notebook->IsInViewport() && Notebook->GetWorld()->WorldType == EWorldType::PIE);
			Test->TestEqual(TEXT("Single clue is shown without requiring a second clue"), Notebook->GetDisplayedClueRecords().Num(), 1);
			UScrollBox* Scroll = CastChecked<UScrollBox>(Notebook->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
			Test->TestEqual(TEXT("Pending category has one authored commission"), Scroll->GetChildrenCount(), 1);
			Click(TEXT("Button_CommissionActive"));
			Test->TestEqual(TEXT("Active category has one authored commission"), Scroll->GetChildrenCount(), 1);
			UQuestListItemWidget* Row = Cast<UQuestListItemWidget>(Scroll->GetChildAt(0));
			if (Test->TestNotNull(TEXT("Generated row uses the current real widget"), Row))
			{
				Test->TestEqual(TEXT("Selected category carries the configured UI state"), Row->GetQuestData().NotebookStage, EQuestNotebookStage::Active);
				CastChecked<UButton>(Row->WidgetTree->FindWidget(TEXT("Button_Quest")))->OnClicked.Broadcast();
				Test->TestTrue(TEXT("Preview click opens the existing commission detail"), Notebook->GetSelectedQuestItem() == Row);
			}
			Test->TestFalse(TEXT("Starting a second preview is rejected"), Context->Coordinator->StartNotebookPreview(Context->MakeNotebookRequest()));
			Click(TEXT("Button_TabQuest"));
		}
		else if (Step == 1)
		{
			Test->TestEqual(TEXT("Commission page can be opened"), Switcher->GetActiveWidgetIndex(), 0);
			Capture(TEXT("Commissions.bmp")); Click(TEXT("Button_TabBag"));
			UWrapBox* Bag = CastChecked<UWrapBox>(Notebook->WidgetTree->FindWidget(TEXT("WrapBox_BagItems")));
			Test->TestEqual(TEXT("Inventory uses the current sixteen-slot page"), Bag->GetChildrenCount(), 16);
			UInventorySlotWidget* Slot = Cast<UInventorySlotWidget>(CastChecked<USizeBox>(Bag->GetChildAt(0))->GetContent());
			if (Test->TestNotNull(TEXT("Inventory item uses the current real widget"), Slot))
			{
				Test->TestTrue(TEXT("Selected item class appears in inventory"), Slot->HasItem());
				Test->TestEqual(TEXT("Preview item quantity"), Slot->GetItemInfo().Count, 2);
				Slot->OnSelected.Broadcast(Slot);
				Test->TestTrue(TEXT("Inventory detail selection works"), Slot->IsInventorySelected());
			}
		}
		else if (Step == 2)
		{
			Test->TestEqual(TEXT("Inventory page can be opened"), Switcher->GetActiveWidgetIndex(), 1);
			Capture(TEXT("Inventory.bmp")); Click(TEXT("Button_TabClue"));
			Test->TestTrue(TEXT("Clue detail selection works in the same preview"), Notebook->SelectClue(TEXT("Clue.Preview.A")));
		}
		else
		{
			Test->TestEqual(TEXT("Clue page can be opened"), Switcher->GetActiveWidgetIndex(), 2);
			Capture(TEXT("Clues.bmp"));
			TestSourceAssetsUnchanged(Test, *Context);
			return true;
		}
		++Step; NextTime = FPlatformTime::Seconds() + 0.25;
		return false;
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryNotebookQuickPreviewLifecycleTest,
	"Dispatch.Editor.StoryWorkspace.NotebookQuickPreview.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryNotebookQuickPreviewLifecycleTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryWorkspace::PreviewCoordinatorTests;
	const TSharedRef<FPreviewTestContext> Context = MakeShared<FPreviewTestContext>();
	Context->ConfigureCommissionAssets();
	ADD_LATENT_AUTOMATION_COMMAND(FStartNotebookQuickPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectNotebookQuickPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FStartEmptyNotebookQuickPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewRunningCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FInspectEmptyNotebookQuickPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FStopPreviewCommand(Context, this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPreviewStoppedCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FVerifyNotebookWindowPreferencesCommand(Context, this));
	return true;
}

#endif

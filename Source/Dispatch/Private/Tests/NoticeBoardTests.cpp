#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"

#include "Camera/CameraComponent.h"
#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Quest/QuestContentSubsystem.h"
#include "Quest/ReadableContentTypes.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/DispatchTestUserWidget.h"
#include "Interactable/DoorTeleportActor.h"
#include "Interface/InteractInterface.h"
#include "Items/Item.h"
#include "Items/NoticeBoard.h"
#include "Items/Pickup/PickupItems.h"

namespace NoticeBoardTests
{
UDataTable* MakeClueTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FClueDefinitionRow::StaticStruct();
	return Table;
}

UDataTable* MakeDocumentTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FReadableDocumentRow::StaticStruct();

	FReadableDocumentRow Document;
	FReadableTextSegment Segment;
	Segment.Text = FText::FromString(TEXT("The merchant did not return."));
	Document.Segments = {Segment};
	Table->AddRow(TEXT("Document.Notebook"), Document);
	return Table;
}

UDataTable* MakeQuestTable()
{
	UDataTable* Table = NewObject<UDataTable>();
	Table->RowStruct = FQuestContentRow::StaticStruct();

	FQuestContentRow Quest;
	Quest.Title = FText::FromString(TEXT("Find the missing merchant"));
	Quest.QuestSummary = FText::FromString(TEXT("Trace the missing merchant."));
	Quest.QuestMeta = FText::FromString(TEXT("Innkeeper / 20 coins"));
	Quest.QuestLocation = FText::FromString(TEXT("North Forest"));
	Quest.QuestListIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_List.T_List")));
	Quest.QuestDetailImage = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_Detail.T_Detail")));
	Quest.QuestMapImage = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/Test/T_Map.T_Map")));
	Quest.DocumentID = TEXT("Document.Notebook");
	Table->AddRow(TEXT("Quest.Notebook"), Quest);
	return Table;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoticeBoardDefaultsTest, "Dispatch.Items.NoticeBoard.Defaults", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNoticeBoardDefaultsTest::RunTest(const FString& Parameters)
{
	const ANoticeBoard* NoticeBoardDefaults = GetDefault<ANoticeBoard>();

	TestTrue(TEXT("Notice board implements the interaction interface"), NoticeBoardDefaults->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestNotNull(TEXT("Notice board has a static mesh component"), NoticeBoardDefaults->FindComponentByClass<UStaticMeshComponent>());
	TestNotNull(TEXT("Notice board has an interaction box component"), NoticeBoardDefaults->FindComponentByClass<UBoxComponent>());
	TestNotNull(TEXT("Notice board has an inspect camera component"), NoticeBoardDefaults->GetInspectCamera());
	TestFalse(TEXT("Notice board does not tick by default"), NoticeBoardDefaults->PrimaryActorTick.bCanEverTick);
	TestEqual(TEXT("Notice board interact prompt"), NoticeBoardDefaults->GetInteractText_Implementation().ToString(), FString(TEXT("E \u67E5\u770B\u544A\u793A\u724C")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNoticeBoardQuestSlotTest, "Dispatch.Items.NoticeBoard.QuestSlot", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNoticeBoardQuestSlotTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ANoticeBoard* Board = TestWorld->SpawnActor<ANoticeBoard>();
	TestNotNull(TEXT("Notice board spawned"), Board);
	if (!Board)
	{
		return false;
	}

	AActor* Slot0 = TestWorld->SpawnActor<AActor>();
	AActor* Slot1 = TestWorld->SpawnActor<AActor>();
	AActor* Slot2 = TestWorld->SpawnActor<AActor>();
	TestNotNull(TEXT("First notice slot spawned"), Slot0);
	TestNotNull(TEXT("Second notice slot spawned"), Slot1);
	TestNotNull(TEXT("Third notice slot spawned"), Slot2);
	if (!Slot0 || !Slot1 || !Slot2)
	{
		return false;
	}

	Board->QuestNoticeActors = { Slot0, Slot1, Slot2 };

	FNoticeQuest Quest;
	Quest.QuestID = TEXT("MerchantMissing");
	Quest.Title = FText::FromString(TEXT("Find the missing merchant"));
	Quest.Description = FText::FromString(TEXT("The merchant did not return."));
	Quest.QuestMeta = FText::FromString(TEXT("Innkeeper / North Forest / 20 coins"));
	Quest.State = EQuestState::Available;

	TestFalse(TEXT("Negative slot is rejected"), Board->SetQuestSlotData(-1, Quest));
	TestFalse(TEXT("Fourth slot is rejected"), Board->SetQuestSlotData(3, Quest));
	TestTrue(TEXT("Third fixed slot accepts quest data"), Board->SetQuestSlotData(2, Quest));
	TestEqual(TEXT("Board exposes three fixed slots"), Board->QuestList.Num(), 3);
	TestEqual(TEXT("Slot stores quest ID"), Board->QuestList[2].QuestID, Quest.QuestID);
	TestEqual(TEXT("Slot stores quest meta"), Board->QuestList[2].QuestMeta.ToString(), Quest.QuestMeta.ToString());
	TestTrue(TEXT("Available slot refreshes board availability"), Board->HasAvailableQuest());
	TestTrue(TEXT("First empty notice actor remains hidden"), Slot0->IsHidden());
	TestTrue(TEXT("Second empty notice actor remains hidden"), Slot1->IsHidden());
	TestFalse(TEXT("Populated notice actor is visible"), Slot2->IsHidden());
	TestFalse(TEXT("First empty notice actor has collision disabled"), Slot0->GetActorEnableCollision());
	TestFalse(TEXT("Second empty notice actor has collision disabled"), Slot1->GetActorEnableCollision());
	TestTrue(TEXT("Populated notice actor has collision enabled"), Slot2->GetActorEnableCollision());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNoticeBoardQuestIDPresentationDataTest,
	"Dispatch.Items.NoticeBoard.QuestIDPresentationData",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNoticeBoardQuestIDPresentationDataTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ANoticeBoard* Board = TestWorld->SpawnActor<ANoticeBoard>();
	TestNotNull(TEXT("Notice board spawned"), Board);
	if (!Board)
	{
		return false;
	}

	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UQuestContentSubsystem* ContentSubsystem = NewObject<UQuestContentSubsystem>(GameInstance);
	ContentSubsystem->SetTablesForTesting(
		NoticeBoardTests::MakeQuestTable(),
		NoticeBoardTests::MakeDocumentTable(),
		NoticeBoardTests::MakeClueTable());
	Board->SetQuestContentSubsystemForTesting(ContentSubsystem);

	TestTrue(
		TEXT("Quest ID resolves presentation data into the notice slot"),
		Board->SetQuestSlotByID(0, TEXT("Quest.Notebook"), EQuestState::Accepted));
	TestTrue(TEXT("Resolved notice slot exists"), Board->QuestList.IsValidIndex(0));
	if (!Board->QuestList.IsValidIndex(0))
	{
		return false;
	}

	const FNoticeQuest& NoticeQuest = Board->QuestList[0];
	TestEqual(TEXT("Notice keeps summary"), NoticeQuest.QuestSummary.ToString(), FString(TEXT("Trace the missing merchant.")));
	TestEqual(TEXT("Notice keeps location"), NoticeQuest.QuestLocation.ToString(), FString(TEXT("North Forest")));
	TestEqual(TEXT("Notice keeps list icon"), NoticeQuest.QuestListIcon.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_List.T_List")));
	TestEqual(TEXT("Notice keeps detail image"), NoticeQuest.QuestDetailImage.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_Detail.T_Detail")));
	TestEqual(TEXT("Notice keeps map image"), NoticeQuest.QuestMapImage.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_Map.T_Map")));

	const FQuestInfo QuestInfo = ANoticeBoard::MakeQuestInfoFromNoticeQuest(NoticeQuest);
	TestEqual(TEXT("Quest info keeps quest ID"), QuestInfo.QuestID, FName(TEXT("Quest.Notebook")));
	TestEqual(TEXT("Quest info keeps title"), QuestInfo.QuestTitle.ToString(), FString(TEXT("Find the missing merchant")));
	TestEqual(TEXT("Quest info keeps summary"), QuestInfo.QuestSummary.ToString(), FString(TEXT("Trace the missing merchant.")));
	TestEqual(TEXT("Quest info keeps description"), QuestInfo.QuestDescription.ToString(), FString(TEXT("The merchant did not return.")));
	TestEqual(TEXT("Quest info keeps meta"), QuestInfo.QuestMeta.ToString(), FString(TEXT("Innkeeper / 20 coins")));
	TestEqual(TEXT("Quest info keeps location"), QuestInfo.QuestLocation.ToString(), FString(TEXT("North Forest")));
	TestEqual(TEXT("Accepted notice maps to accepted notebook state"), QuestInfo.QuestState, EQuestRuntimeState::Accepted);
	TestEqual(TEXT("Quest info keeps list icon"), QuestInfo.QuestListIcon.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_List.T_List")));
	TestEqual(TEXT("Quest info keeps detail image"), QuestInfo.QuestDetailImage.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_Detail.T_Detail")));
	TestEqual(TEXT("Quest info keeps map image"), QuestInfo.QuestMapImage.ToSoftObjectPath().ToString(), FString(TEXT("/Game/Test/T_Map.T_Map")));

	FNoticeQuest StateProbe = NoticeQuest;
	StateProbe.State = EQuestState::Locked;
	TestEqual(TEXT("Locked notice maps to no notebook state"), ANoticeBoard::MakeQuestInfoFromNoticeQuest(StateProbe).QuestState, EQuestRuntimeState::None);
	StateProbe.State = EQuestState::Available;
	TestEqual(TEXT("Available notice maps to available notebook state"), ANoticeBoard::MakeQuestInfoFromNoticeQuest(StateProbe).QuestState, EQuestRuntimeState::Available);
	StateProbe.State = EQuestState::Completed;
	TestEqual(TEXT("Completed notice maps to sealed notebook state"), ANoticeBoard::MakeQuestInfoFromNoticeQuest(StateProbe).QuestState, EQuestRuntimeState::Sealed);
	StateProbe.State = EQuestState::TurnedIn;
	TestEqual(TEXT("Turned-in notice maps to sealed notebook state"), ANoticeBoard::MakeQuestInfoFromNoticeQuest(StateProbe).QuestState, EQuestRuntimeState::Sealed);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerCharacterInspectModeApiTest, "Dispatch.Player.InspectMode.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPlayerCharacterInspectModeApiTest::RunTest(const FString& Parameters)
{
	APlayerCharacter* PlayerDefaults = GetMutableDefault<APlayerCharacter>();
	ANoticeBoard* NoticeBoardDefaults = GetMutableDefault<ANoticeBoard>();

	TestNotNull(TEXT("Player character exposes an EscapeAction input property"), FindFProperty<FObjectPropertyBase>(APlayerCharacter::StaticClass(), TEXT("EscapeAction")));
	FBoolProperty* BlockInputProperty = FindFProperty<FBoolProperty>(APlayerCharacter::StaticClass(), TEXT("bBlockPlayerInput"));
	TestNotNull(TEXT("Player character stores bBlockPlayerInput"), BlockInputProperty);
	if (BlockInputProperty)
	{
		TestTrue(TEXT("bBlockPlayerInput is blueprint visible"), BlockInputProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
	}

	FBoolProperty* NPCDialogueProperty = FindFProperty<FBoolProperty>(APlayerCharacter::StaticClass(), TEXT("bIsInNPCDialogue"));
	TestNotNull(TEXT("Player character stores bIsInNPCDialogue"), NPCDialogueProperty);
	if (NPCDialogueProperty)
	{
		TestTrue(TEXT("bIsInNPCDialogue is blueprint visible"), NPCDialogueProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
	}
	UFunction* SetBlockInputFunction = APlayerCharacter::StaticClass()->FindFunctionByName(TEXT("SetBlockPlayerInput"));
	TestNotNull(TEXT("Player character exposes SetBlockPlayerInput"), SetBlockInputFunction);
	if (SetBlockInputFunction)
	{
		TestTrue(TEXT("SetBlockPlayerInput is blueprint callable"), SetBlockInputFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	UFunction* IsInputBlockedFunction = APlayerCharacter::StaticClass()->FindFunctionByName(TEXT("IsPlayerInputBlocked"));
	TestNotNull(TEXT("Player character exposes IsPlayerInputBlocked"), IsInputBlockedFunction);
	if (IsInputBlockedFunction)
	{
		TestTrue(TEXT("IsPlayerInputBlocked is blueprint pure"), IsInputBlockedFunction->HasAnyFunctionFlags(FUNC_BlueprintPure));
	}

	const TArray<FName> NPCDialogueModeFunctionNames = {
		TEXT("EnterNPCDialogueMode"),
		TEXT("ExitNPCDialogueMode"),
		TEXT("IsInNPCDialogueMode")
	};
	for (const FName FunctionName : NPCDialogueModeFunctionNames)
	{
		UFunction* Function = APlayerCharacter::StaticClass()->FindFunctionByName(FunctionName);
		TestNotNull(FString::Printf(TEXT("Player character exposes %s"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint callable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}
	TestNotNull(TEXT("Player character stores CurrentInteractActor"), FindFProperty<FObjectPropertyBase>(APlayerCharacter::StaticClass(), TEXT("CurrentInteractActor")));
	FObjectPropertyBase* QuestDetailProperty = FindFProperty<FObjectPropertyBase>(APlayerCharacter::StaticClass(), TEXT("CurrentQuestDetailUI"));
	TestNotNull(TEXT("Player character stores CurrentQuestDetailUI"), QuestDetailProperty);
	if (QuestDetailProperty)
	{
		TestTrue(TEXT("CurrentQuestDetailUI is blueprint visible"), QuestDetailProperty->HasAnyPropertyFlags(CPF_BlueprintVisible));
	}

	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists for overlap candidate fallback"), TestWorld);
	if (TestWorld)
	{
		APlayerController* TestPlayerController = TestWorld->SpawnActor<APlayerController>();
		APlayerCharacter* TestPlayer = TestWorld->SpawnActor<APlayerCharacter>(APlayerCharacter::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
		AItem* TestItem = TestWorld->SpawnActor<AItem>(AItem::StaticClass(), FVector(100.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		ADoorTeleportActor* TestDoor = TestWorld->SpawnActor<ADoorTeleportActor>(ADoorTeleportActor::StaticClass(), FVector(50.0f, 0.0f, 0.0f), FRotator::ZeroRotator);

		TestNotNull(TEXT("Test player controller spawned"), TestPlayerController);
		TestNotNull(TEXT("Test player spawned"), TestPlayer);
		TestNotNull(TEXT("Test item spawned"), TestItem);
		TestNotNull(TEXT("Test door spawned"), TestDoor);

		if (TestPlayerController && TestPlayer && TestItem && TestDoor)
		{
			TestPlayerController->Possess(TestPlayer);
			TestFalse(TEXT("Player input is unblocked by default"), TestPlayer->IsPlayerInputBlocked());
			TestPlayer->SetBlockPlayerInput(true);
			TestTrue(TEXT("Player input can be blocked"), TestPlayer->IsPlayerInputBlocked());
			TestPlayer->SetBlockPlayerInput(false);
			TestFalse(TEXT("Player input can be unblocked"), TestPlayer->IsPlayerInputBlocked());

			UUserWidget* FocusWidget = NewObject<UDispatchTestUserWidget>(TestPlayer);
			TestFalse(TEXT("Player is not in NPC dialogue by default"), TestPlayer->IsInNPCDialogueMode());
			TestPlayer->EnterNPCDialogueMode(FocusWidget);
			TestTrue(TEXT("Entering NPC dialogue marks player dialogue mode"), TestPlayer->IsInNPCDialogueMode());
			TestTrue(TEXT("NPC dialogue ignores movement input"), TestPlayerController->IsMoveInputIgnored());
			TestTrue(TEXT("NPC dialogue ignores look input"), TestPlayerController->IsLookInputIgnored());
			TestTrue(TEXT("NPC dialogue shows mouse cursor"), TestPlayerController->bShowMouseCursor);
			TestPlayer->ExitNPCDialogueMode();
			TestFalse(TEXT("Exiting NPC dialogue clears player dialogue mode"), TestPlayer->IsInNPCDialogueMode());
			TestFalse(TEXT("NPC dialogue exit restores movement input"), TestPlayerController->IsMoveInputIgnored());
			TestFalse(TEXT("NPC dialogue exit restores look input"), TestPlayerController->IsLookInputIgnored());
			TestFalse(TEXT("NPC dialogue exit hides mouse cursor"), TestPlayerController->bShowMouseCursor);
			TScriptInterface<IInteractInterface> ItemInteractable;
			ItemInteractable.SetObject(TestItem);
			ItemInteractable.SetInterface(Cast<IInteractInterface>(TestItem));
			TestPlayer->SetCurrentInteractable(ItemInteractable);

			TScriptInterface<IInteractInterface> DoorInteractable;
			DoorInteractable.SetObject(TestDoor);
			DoorInteractable.SetInterface(Cast<IInteractInterface>(TestDoor));
			TestPlayer->SetCurrentInteractable(DoorInteractable);

			TestEqual(TEXT("Nearest overlap candidate is current"), TestPlayer->GetCurrentInteractableActor(), Cast<AActor>(TestDoor));
			TestPlayer->ClearCurrentInteractable(TestDoor);
			TestEqual(TEXT("Clearing current overlap falls back to another overlap candidate"), TestPlayer->GetCurrentInteractableActor(), Cast<AActor>(TestItem));

			if (QuestDetailProperty)
			{
				UUserWidget* DetailWidget = NewObject<UDispatchTestUserWidget>(TestPlayer);
				TestPlayer->SetCurrentQuestDetailUI(DetailWidget);
				TestTrue(TEXT("Quest detail UI can be stored by blueprints"), QuestDetailProperty->GetObjectPropertyValue_InContainer(TestPlayer) == DetailWidget);

				TestPlayer->ClearCurrentQuestDetailUI();
				TestNull(TEXT("Quest detail UI can be cleared by blueprints"), QuestDetailProperty->GetObjectPropertyValue_InContainer(TestPlayer));

				ANoticeBoard* TestBoard = TestWorld->SpawnActor<ANoticeBoard>(ANoticeBoard::StaticClass(), FVector(150.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
				TestNotNull(TEXT("Test notice board spawned"), TestBoard);
				if (TestBoard)
				{
					UUserWidget* ExitDetailWidget = NewObject<UDispatchTestUserWidget>(TestPlayer);
					TestPlayer->SetCurrentQuestDetailUI(ExitDetailWidget);
					TestPlayer->EnterInspectMode(TestBoard);
					TestPlayer->ExitInspectMode();
					TestNull(TEXT("Exit inspect mode clears quest detail UI"), QuestDetailProperty->GetObjectPropertyValue_InContainer(TestPlayer));
				}
			}
		}
	}

	PlayerDefaults->EnterInspectMode(NoticeBoardDefaults);
	PlayerDefaults->ExitInspectMode();

	TestFalse(TEXT("Default player is not left inspecting"), PlayerDefaults->IsInspecting());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInteractTextDefaultsTest, "Dispatch.Interaction.InteractTextDefaults", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInteractTextDefaultsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Base item interact prompt"), GetDefault<AItem>()->GetInteractText_Implementation().ToString(), FString(TEXT("E \u62FE\u53D6")));
	TestEqual(TEXT("Pickup item interact prompt"), GetDefault<APickupItems>()->GetInteractText_Implementation().ToString(), FString(TEXT("E \u62FE\u53D6")));
	TestEqual(TEXT("Door interact prompt"), GetDefault<ADoorTeleportActor>()->GetInteractText_Implementation().ToString(), FString(TEXT("E \u5F00\u95E8")));
	TestEqual(TEXT("Notice board interact prompt"), GetDefault<ANoticeBoard>()->GetInteractText_Implementation().ToString(), FString(TEXT("E \u67E5\u770B\u544A\u793A\u724C")));

	return true;
}

#endif

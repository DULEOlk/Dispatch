#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Component/NPCCommissionComponent.h"
#include "Component/NPCDialogueComponent.h"
#include "Component/NPCInfoComponent.h"
#include "Component/NPCRoutineComponent.h"
#include "Component/NPCStoryMemoryComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/TextBlock.h"
#include "Controller/DispatchPlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interface/InteractInterface.h"
#include "Quest/QuestTypes.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"
#include "Widget/PlayerHUDWidget.h"

namespace Dispatch::NPCTests
{
static UTextBlock* AssignInteractPromptTextBlock(UPlayerHUDWidget* Widget)
{
	FObjectPropertyBase* PromptProperty = FindFProperty<FObjectPropertyBase>(Widget->GetClass(), TEXT("Text_InteractPrompt"));
	if (!PromptProperty || !PromptProperty->PropertyClass->IsChildOf(UTextBlock::StaticClass()))
	{
		return nullptr;
	}

	UTextBlock* PromptTextBlock = NewObject<UTextBlock>(Widget);
	PromptProperty->SetObjectPropertyValue_InContainer(Widget, PromptTextBlock);
	return PromptTextBlock;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPCComponentsApiTest, "Dispatch.NPC.Components.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCComponentsApiTest::RunTest(const FString& Parameters)
{
	TestNotNull(TEXT("NPCInfo property exists"), FindFProperty<FStructProperty>(UNPCInfoComponent::StaticClass(), TEXT("NPCInfo")));
	TestNotNull(TEXT("DialogueLines property exists"), FindFProperty<FArrayProperty>(UNPCDialogueComponent::StaticClass(), TEXT("DialogueLines")));
	TestNotNull(TEXT("CommissionState property exists"), FindFProperty<FEnumProperty>(UNPCCommissionComponent::StaticClass(), TEXT("CommissionState")));
	TestNotNull(TEXT("CurrentCommissionID property exists"), FindFProperty<FNameProperty>(UNPCCommissionComponent::StaticClass(), TEXT("CurrentCommissionID")));
	TestNotNull(TEXT("Has active commission property exists"), FindFProperty<FBoolProperty>(UNPCCommissionComponent::StaticClass(), TEXT("bHasActiveCommission")));
	TestNotNull(TEXT("Active commission property exists"), FindFProperty<FStructProperty>(UNPCCommissionComponent::StaticClass(), TEXT("ActiveCommission")));
	TestNotNull(TEXT("Commission tags property exists"), FindFProperty<FStructProperty>(UNPCCommissionComponent::StaticClass(), TEXT("CommissionTags")));
	TestNotNull(TEXT("Active instance ID property exists"), FindFProperty<FStructProperty>(UNPCCommissionComponent::StaticClass(), TEXT("ActiveCommissionInstanceID")));
	TestNotNull(TEXT("Active instance snapshot property exists"), FindFProperty<FStructProperty>(UNPCCommissionComponent::StaticClass(), TEXT("ActiveCommissionInstance")));
	TestNotNull(TEXT("RoutineState property exists"), FindFProperty<FEnumProperty>(UNPCRoutineComponent::StaticClass(), TEXT("RoutineState")));
	TestNotNull(TEXT("KnownStories property exists"), FindFProperty<FArrayProperty>(UNPCStoryMemoryComponent::StaticClass(), TEXT("KnownStories")));
	TestNotNull(TEXT("Story hook property exists"), FindFProperty<FTextProperty>(FNPCStoryMemory::StaticStruct(), TEXT("HookText")));
	TestNotNull(TEXT("NPC interaction box property exists"), FindFProperty<FObjectProperty>(ANPCCharacter::StaticClass(), TEXT("InteractionBox")));
	TestNotNull(TEXT("NPC vision sphere property exists"), FindFProperty<FObjectProperty>(ANPCCharacter::StaticClass(), TEXT("VisionSphere")));
	TestNotNull(TEXT("NPC behavior mode property exists"), FindFProperty<FEnumProperty>(ANPCCharacter::StaticClass(), TEXT("BehaviorMode")));
	TestNotNull(TEXT("NPC proximity talk state property exists"), FindFProperty<FEnumProperty>(ANPCCharacter::StaticClass(), TEXT("ProximityTalkState")));
	TestNotNull(TEXT("NPC story memory component property exists"), FindFProperty<FObjectProperty>(ANPCCharacter::StaticClass(), TEXT("NPCStoryMemoryComponent")));

	const TArray<UClass*> ApiClasses = {
		UNPCInfoComponent::StaticClass(),
		UNPCDialogueComponent::StaticClass(),
		UNPCCommissionComponent::StaticClass(),
		UNPCRoutineComponent::StaticClass(),
		UNPCStoryMemoryComponent::StaticClass(),
		ANPCCharacter::StaticClass()
	};

	const TArray<FName> RequiredBlueprintCallableNames = {
		TEXT("GetNPCInfo"),
		TEXT("GetDialogueLine"),
		TEXT("CanAcceptCommission"),
		TEXT("AssignCommission"),
		TEXT("ClearCommission"),
		TEXT("GetCommissionState"),
		TEXT("SetCommissionState"),
		TEXT("IsAvailable"),
		TEXT("GetRoutineState"),
		TEXT("SetRoutineState"),
		TEXT("GetAvailableHook"),
		TEXT("GetAvailableStory"),
		TEXT("EnterConversation"),
		TEXT("StartProactiveStoryOffer"),
		TEXT("SetBehaviorMode"),
		TEXT("TryNoticePlayer"),
		TEXT("AbortProximityTalk"),
		TEXT("ExitConversation"),
		TEXT("AcceptStoryOffer"),
		TEXT("DeclineStoryOffer"),
		TEXT("AskRecentEvent"),
		TEXT("RequestCommissionUI"),
		TEXT("TryAssignCommissionInstance"),
		TEXT("GetCommissionOpinion"),
		TEXT("GetSupplyResponse")
	};

	for (const FName FunctionName : RequiredBlueprintCallableNames)
	{
		bool bFound = false;
		for (const UClass* ApiClass : ApiClasses)
		{
			if (const UFunction* Function = ApiClass->FindFunctionByName(FunctionName))
			{
				TestTrue(FString::Printf(TEXT("%s is blueprint callable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
				bFound = true;
				break;
			}
		}

		TestTrue(FString::Printf(TEXT("%s exists"), *FunctionName.ToString()), bFound);
	}

	const TArray<FName> RequiredEventNames = {
		TEXT("OnShowStoryOfferChoices"),
		TEXT("OnHideStoryOfferChoices"),
		TEXT("OnShowManualChoices"),
		TEXT("OnRequestCommissionUI"),
		TEXT("OnExitConversation"),
		TEXT("OnNPCSubtitleRequested")
	};

	for (const FName EventName : RequiredEventNames)
	{
		const UFunction* Function = ANPCCharacter::StaticClass()->FindFunctionByName(EventName);
		TestNotNull(FString::Printf(TEXT("%s event exists"), *EventName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint event"), *EventName.ToString()), Function->HasAnyFunctionFlags(FUNC_Event));
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPCComponentsBehaviorTest, "Dispatch.NPC.Components.Behavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCComponentsBehaviorTest::RunTest(const FString& Parameters)
{
	UNPCInfoComponent* InfoComponent = NewObject<UNPCInfoComponent>();
	TestNotNull(TEXT("Info component created"), InfoComponent);
	if (!InfoComponent)
	{
		return false;
	}

	InfoComponent->NPCInfo.NPCID = TEXT("Mara");
	TestEqual(TEXT("GetNPCInfo returns the stored NPC ID"), InfoComponent->GetNPCInfo().NPCID, FName(TEXT("Mara")));

	UNPCDialogueComponent* DialogueComponent = NewObject<UNPCDialogueComponent>();
	DialogueComponent->DialogueLines.Add({ENPCDialogueContext::ProactiveHook, FText::FromString(TEXT("Something happened outside."))});
	DialogueComponent->DialogueLines.Add({ENPCDialogueContext::StoryDeclined, FText::FromString(TEXT("Maybe later."))});
	DialogueComponent->DialogueLines.Add({ENPCDialogueContext::CommissionIntro, FText::FromString(TEXT("Pick the job carefully."))});
	DialogueComponent->DialogueLines.Add({ENPCDialogueContext::CommissionOpinion, FText::FromString(TEXT("I can handle this road."))});
	TestEqual(TEXT("Dialogue lookup supports proactive hook context"), DialogueComponent->GetDialogueLine(ENPCDialogueContext::ProactiveHook).ToString(), FString(TEXT("Something happened outside.")));
	TestEqual(TEXT("Dialogue lookup supports declined context"), DialogueComponent->GetDialogueLine(ENPCDialogueContext::StoryDeclined).ToString(), FString(TEXT("Maybe later.")));
	TestEqual(TEXT("Dialogue lookup supports commission intro context"), DialogueComponent->GetDialogueLine(ENPCDialogueContext::CommissionIntro).ToString(), FString(TEXT("Pick the job carefully.")));
	TestEqual(TEXT("Dialogue lookup returns default fallback"), DialogueComponent->GetDialogueLine(ENPCDialogueContext::Busy).ToString(), FString(TEXT("...")));

	UNPCStoryMemoryComponent* StoryMemoryComponent = NewObject<UNPCStoryMemoryComponent>();
	StoryMemoryComponent->KnownStories.Add({TEXT("LowTrust"), FText::FromString(TEXT("Smoke near the old bridge. Want to hear it?")), FText::FromString(TEXT("The bridge patrol has gone missing.")), 0, {TEXT("Road")}});
	StoryMemoryComponent->KnownStories.Add({TEXT("HighTrust"), FText::FromString(TEXT("I heard the patrol names.")), FText::FromString(TEXT("Mara and Holt never came back.")), 20, {TEXT("Danger")}});
	TestEqual(TEXT("Story memory returns first available hook"), StoryMemoryComponent->GetAvailableHook(10).ToString(), FString(TEXT("Smoke near the old bridge. Want to hear it?")));
	TestEqual(TEXT("Story memory returns first available story"), StoryMemoryComponent->GetAvailableStory(10).ToString(), FString(TEXT("The bridge patrol has gone missing.")));
	TestEqual(TEXT("Story memory returns fallback hook without available story"), StoryMemoryComponent->GetAvailableHook(-1).ToString(), FString(TEXT("\u6211\u6709\u4E9B\u4E8B\u60F3\u544A\u8BC9\u4F60\u3002")));
	TestEqual(TEXT("Story memory returns fallback story without available story"), StoryMemoryComponent->GetAvailableStory(-1).ToString(), FString(TEXT("\u6211\u73B0\u5728\u8FD8\u6CA1\u6709\u66F4\u591A\u6D88\u606F\u3002")));

	UNPCCommissionComponent* CommissionComponent = NewObject<UNPCCommissionComponent>();
	TestTrue(TEXT("Commission starts available"), CommissionComponent->IsAvailable());
	TestTrue(TEXT("Available NPC can accept commission"), CommissionComponent->CanAcceptCommission(TEXT("Delivery")));
	TestTrue(TEXT("Assign commission succeeds when available"), CommissionComponent->AssignCommission(TEXT("Delivery")));
	TestEqual(TEXT("Commission id is stored"), CommissionComponent->CurrentCommissionID, FName(TEXT("Delivery")));
	TestEqual(TEXT("State changes to on commission"), CommissionComponent->GetCommissionState(), ENPCCommissionState::OnCommission);
	TestFalse(TEXT("NPC on commission cannot accept another commission"), CommissionComponent->CanAcceptCommission(TEXT("Escort")));
	CommissionComponent->ClearCommission();
	TestEqual(TEXT("Clear commission empties id"), CommissionComponent->CurrentCommissionID, NAME_None);
	TestEqual(TEXT("Clear commission restores availability"), CommissionComponent->GetCommissionState(), ENPCCommissionState::Available);
	TestFalse(TEXT("Clear commission removes active commission flag"), CommissionComponent->bHasActiveCommission);

	FCommissionInstance Instance;
	Instance.InstanceID = FGuid::NewGuid();
	Instance.CommissionID = TEXT("Quest.Unified");
	Instance.NPCID = TEXT("NPC.Mara");
	Instance.ResolvedOutcomeID = TEXT("Outcome.Unified.Success");
	Instance.State = ECommissionInstanceState::Active;
	FCommissionPreparationRef Preparation;
	Preparation.Type = ECommissionPreparationType::Evidence;
	Preparation.ContentID = TEXT("Evidence.Seal");
	Instance.Preparations.Add(Preparation);
	TestTrue(TEXT("Available NPC accepts unified instance"), CommissionComponent->AssignCommission(Instance));
	TestEqual(TEXT("Unified assignment stores instance GUID"), CommissionComponent->ActiveCommissionInstanceID, Instance.InstanceID);
	TestEqual(TEXT("Unified assignment stores locked outcome"), CommissionComponent->ActiveCommissionInstance.ResolvedOutcomeID, Instance.ResolvedOutcomeID);
	TestEqual(TEXT("Unified assignment stores preparation snapshot"), CommissionComponent->ActiveCommissionInstance.Preparations, Instance.Preparations);
	TestEqual(TEXT("Unified assignment updates legacy ID"), CommissionComponent->CurrentCommissionID, Instance.CommissionID);
	TestFalse(TEXT("Occupied NPC rejects a second unified instance"), CommissionComponent->AssignCommission(Instance));
	CommissionComponent->ClearCommission();
	TestFalse(TEXT("Clear removes unified instance GUID"), CommissionComponent->ActiveCommissionInstanceID.IsValid());
	TestTrue(TEXT("Clear resets unified instance snapshot"), CommissionComponent->ActiveCommissionInstance.CommissionID.IsNone());

	FQuestInfo EmptyQuest;
	TestFalse(TEXT("Quest without id cannot be accepted"), CommissionComponent->CanAcceptCommission(EmptyQuest));

	FQuestInfo QuestInfo;
	QuestInfo.QuestID = TEXT("BridgeRun");
	QuestInfo.QuestTitle = FText::FromString(TEXT("Bridge Run"));
	TestTrue(TEXT("Quest info can be accepted when no active commission exists"), CommissionComponent->CanAcceptCommission(QuestInfo));
	TestTrue(TEXT("Assign quest info succeeds when no active commission exists"), CommissionComponent->AssignCommission(QuestInfo));
	TestTrue(TEXT("Assign quest info marks active commission"), CommissionComponent->bHasActiveCommission);
	TestEqual(TEXT("Assign quest info stores active quest id"), CommissionComponent->ActiveCommission.QuestID, FName(TEXT("BridgeRun")));
	TestEqual(TEXT("Assign quest info keeps legacy id in sync"), CommissionComponent->CurrentCommissionID, FName(TEXT("BridgeRun")));
	TestEqual(TEXT("Assign quest info keeps legacy state in sync"), CommissionComponent->GetCommissionState(), ENPCCommissionState::OnCommission);
	TestFalse(TEXT("Active commission blocks another quest info"), CommissionComponent->CanAcceptCommission(QuestInfo));

	UNPCRoutineComponent* RoutineComponent = NewObject<UNPCRoutineComponent>();
	TestEqual(TEXT("Routine starts idle"), RoutineComponent->GetRoutineState(), ENPCRoutineState::Idle);
	RoutineComponent->SetRoutineState(ENPCRoutineState::Working);
	TestEqual(TEXT("Routine state can be changed"), RoutineComponent->GetRoutineState(), ENPCRoutineState::Working);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPCCharacterCompositionTest, "Dispatch.NPC.Character.Composition", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCCharacterCompositionTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ANPCCharacter* NPC = TestWorld->SpawnActor<ANPCCharacter>();
	TestNotNull(TEXT("NPC spawned"), NPC);
	if (!NPC)
	{
		return false;
	}

	TestNotNull(TEXT("NPC has info component"), NPC->NPCInfoComponent);
	TestNotNull(TEXT("NPC has dialogue component"), NPC->NPCDialogueComponent);
	TestNotNull(TEXT("NPC has commission component"), NPC->NPCCommissionComponent);
	TestNotNull(TEXT("NPC has routine component"), NPC->NPCRoutineComponent);
	TestNotNull(TEXT("NPC has story memory component"), NPC->NPCStoryMemoryComponent);
	TestNotNull(TEXT("NPC has interaction box"), NPC->InteractionBox);
	TestNotNull(TEXT("NPC has vision sphere"), NPC->VisionSphere);
	TestEqual(TEXT("NPC starts story locked"), NPC->BehaviorMode, ENPCBehaviorMode::StoryLocked);
	TestEqual(TEXT("NPC proximity talk starts idle"), NPC->ProximityTalkState, ENPCProximityTalkState::Idle);
	if (NPC->VisionSphere)
	{
		TestEqual(TEXT("NPC vision sphere overlaps pawns"), NPC->VisionSphere->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
	}
	if (NPC->InteractionBox)
	{
		TestEqual(TEXT("NPC interaction box overlaps pawns"), NPC->InteractionBox->GetCollisionResponseToChannel(ECC_Pawn), ECR_Overlap);
	}
	TestTrue(TEXT("NPC implements interact interface"), NPC->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()));
	TestEqual(TEXT("NPC interact prompt asks player to talk"), NPC->GetInteractText_Implementation().ToString(), FString(TEXT("E \u8BF4\u8BDD")));

	TestTrue(TEXT("TryAssignCommission succeeds while available"), NPC->TryAssignCommission(TEXT("Courier")));
	TestEqual(TEXT("Commission component stores assigned id"), NPC->NPCCommissionComponent->CurrentCommissionID, FName(TEXT("Courier")));
	TestEqual(TEXT("Routine state changes to on commission"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::OnCommission);

	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPCProximityConversationTest, "Dispatch.NPC.Character.ProximityConversation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCProximityConversationTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADispatchPlayerController* PlayerController = TestWorld->SpawnActor<ADispatchPlayerController>();
	APlayerCharacter* Player = TestWorld->SpawnActor<APlayerCharacter>(FVector(120.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	ANPCCharacter* NPC = TestWorld->SpawnActor<ANPCCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	TestNotNull(TEXT("Player controller spawned"), PlayerController);
	TestNotNull(TEXT("Player spawned"), Player);
	TestNotNull(TEXT("NPC spawned"), NPC);
	if (!PlayerController || !Player || !NPC)
	{
		return false;
	}

	const FVector InteractionExtent = NPC->InteractionBox->GetUnscaledBoxExtent();
	TestEqual(TEXT("NPC interaction range uses a 250 cm X extent"), InteractionExtent.X, 250.0);
	TestEqual(TEXT("NPC interaction range uses a 250 cm Y extent"), InteractionExtent.Y, 250.0);

	PlayerController->Possess(Player);
	NPC->NPCInfoComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Mara"));
	NPC->NPCStoryMemoryComponent->KnownStories.Add({TEXT("Proximity01"), FText::FromString(TEXT("Wait, I need to tell you something.")), FText::FromString(TEXT("The bridge patrol is missing.")), 0, {TEXT("Road")}});

	TestFalse(TEXT("Story locked NPC does not start proximity talk"), NPC->TryNoticePlayer(Player));
	TestEqual(TEXT("Story locked NPC stays idle"), NPC->ProximityTalkState, ENPCProximityTalkState::Idle);
	TestFalse(TEXT("Story locked NPC does not lock player"), Player->IsInNPCDialogueMode());

	NPC->SetBehaviorMode(ENPCBehaviorMode::FreeRoam);
	TestTrue(TEXT("Free roam NPC notices visible nearby player"), NPC->TryNoticePlayer(Player));
	TestEqual(TEXT("Notice starts approach state"), NPC->ProximityTalkState, ENPCProximityTalkState::ApproachingPlayer);
	TestFalse(TEXT("Noticing player does not immediately lock player"), Player->IsInNPCDialogueMode());

	NPC->Tick(0.0f);
	TestEqual(TEXT("Nearby target opens choice state"), NPC->ProximityTalkState, ENPCProximityTalkState::WaitingForChoice);
	TestEqual(TEXT("Choice state marks NPC in conversation"), NPC->BehaviorMode, ENPCBehaviorMode::InConversation);
	TestTrue(TEXT("Choice state enters NPC dialogue mode"), Player->IsInNPCDialogueMode());
	TestTrue(TEXT("Choice state ignores movement"), PlayerController->IsMoveInputIgnored());

	NPC->ExitConversation();
	TestFalse(TEXT("Exit proximity conversation restores player dialogue mode"), Player->IsInNPCDialogueMode());
	TestEqual(TEXT("Exit proximity conversation returns NPC to free roam"), NPC->BehaviorMode, ENPCBehaviorMode::FreeRoam);

	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPCDialogueInteractPromptTest, "Dispatch.NPC.Character.DialogueInteractPrompt", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCDialogueInteractPromptTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADispatchPlayerController* PlayerController = TestWorld->SpawnActor<ADispatchPlayerController>();
	APlayerCharacter* Player = TestWorld->SpawnActor<APlayerCharacter>();
	ANPCCharacter* NPC = TestWorld->SpawnActor<ANPCCharacter>();
	TestNotNull(TEXT("Player controller spawned"), PlayerController);
	TestNotNull(TEXT("Player spawned"), Player);
	TestNotNull(TEXT("NPC spawned"), NPC);
	if (!PlayerController || !Player || !NPC)
	{
		return false;
	}

	PlayerController->Possess(Player);
	UPlayerHUDWidget* PlayerHUD = NewObject<UPlayerHUDWidget>(TestWorld);
	TestNotNull(TEXT("Player HUD created"), PlayerHUD);
	if (!PlayerHUD)
	{
		return false;
	}

	UTextBlock* PromptTextBlock = Dispatch::NPCTests::AssignInteractPromptTextBlock(PlayerHUD);
	TestNotNull(TEXT("Interaction prompt text block assigned"), PromptTextBlock);
	if (!PromptTextBlock)
	{
		return false;
	}

	TScriptInterface<IInteractInterface> NPCInteractable;
	NPCInteractable.SetObject(NPC);
	NPCInteractable.SetInterface(Cast<IInteractInterface>(NPC));
	Player->SetCurrentInteractable(NPCInteractable);
	TestEqual(TEXT("NPC in range shows interaction prompt"), PromptTextBlock->GetVisibility(), ESlateVisibility::HitTestInvisible);
	Player->Tick(0.0f);
	TestEqual(TEXT("NPC in range remains interactable when the visibility trace misses"), PromptTextBlock->GetVisibility(), ESlateVisibility::HitTestInvisible);

	NPC->InteractWithPlayer(Player);
	TestEqual(TEXT("Manual conversation hides interaction prompt"), PromptTextBlock->GetVisibility(), ESlateVisibility::Collapsed);
	NPC->ExitConversation();
	TestEqual(TEXT("Leaving manual conversation restores prompt while NPC remains in range"), PromptTextBlock->GetVisibility(), ESlateVisibility::HitTestInvisible);

	NPC->StartProactiveStoryOffer(Player);
	TestEqual(TEXT("Proactive conversation hides interaction prompt"), PromptTextBlock->GetVisibility(), ESlateVisibility::Collapsed);
	NPC->DeclineStoryOffer();
	TestEqual(TEXT("Leaving proactive conversation restores prompt while NPC remains in range"), PromptTextBlock->GetVisibility(), ESlateVisibility::HitTestInvisible);

	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNPCCharacterProactiveConversationTest, "Dispatch.NPC.Character.ProactiveConversation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCCharacterProactiveConversationTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}

	ADispatchPlayerController* PlayerController = TestWorld->SpawnActor<ADispatchPlayerController>();
	APlayerCharacter* Player = TestWorld->SpawnActor<APlayerCharacter>();
	ANPCCharacter* NPC = TestWorld->SpawnActor<ANPCCharacter>();
	TestNotNull(TEXT("Player controller spawned"), PlayerController);
	TestNotNull(TEXT("Player spawned"), Player);
	TestNotNull(TEXT("NPC spawned"), NPC);
	if (!PlayerController || !Player || !NPC)
	{
		return false;
	}

	PlayerController->Possess(Player);
	NPC->NPCInfoComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Mara"));
	NPC->NPCDialogueComponent->DialogueLines.Add({ENPCDialogueContext::StoryDeclined, FText::FromString(TEXT("No hurry."))});
	NPC->NPCDialogueComponent->DialogueLines.Add({ENPCDialogueContext::CommissionIntro, FText::FromString(TEXT("Show me the commission."))});
	NPC->NPCDialogueComponent->DialogueLines.Add({ENPCDialogueContext::CommissionOpinion, FText::FromString(TEXT("I know that route."))});
	NPC->NPCStoryMemoryComponent->KnownStories.Add({TEXT("Outside01"), FText::FromString(TEXT("Smoke beyond the bridge. Want to hear it?")), FText::FromString(TEXT("Smoke beyond the bridge.")), 5, {TEXT("Outside")}});

	NPC->StartProactiveStoryOffer(Player);
	TestEqual(TEXT("Proactive story offer enters talking routine"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Talking);
	TestTrue(TEXT("Proactive story offer enters NPC dialogue mode"), Player->IsInNPCDialogueMode());
	TestTrue(TEXT("Proactive story offer ignores movement"), PlayerController->IsMoveInputIgnored());
	TestTrue(TEXT("Proactive story offer ignores look"), PlayerController->IsLookInputIgnored());
	TestTrue(TEXT("Proactive story offer shows mouse cursor"), PlayerController->bShowMouseCursor);
	NPC->AcceptStoryOffer();
	TestFalse(TEXT("Accepting story offer exits NPC dialogue mode"), Player->IsInNPCDialogueMode());
	TestFalse(TEXT("Accepting story offer restores movement input"), PlayerController->IsMoveInputIgnored());
	TestFalse(TEXT("Accepting story offer restores look input"), PlayerController->IsLookInputIgnored());

	NPC->StartProactiveStoryOffer(Player);
	NPC->DeclineStoryOffer();
	TestFalse(TEXT("Declining story offer exits NPC dialogue mode"), Player->IsInNPCDialogueMode());

	NPC->InteractWithPlayer(Player);
	TestEqual(TEXT("Manual conversation enters talking routine"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Talking);
	TestTrue(TEXT("Manual conversation enters NPC dialogue mode"), Player->IsInNPCDialogueMode());
	NPC->AskRecentEvent();
	NPC->RequestCommissionUI();
	TestEqual(TEXT("Available energetic NPC returns commission opinion"), NPC->GetCommissionOpinion(TEXT("BridgeRun")).ToString(), FString(TEXT("I know that route.")));
	TestEqual(TEXT("Medicine supply gets medicine response"), NPC->GetSupplyResponse(TEXT("BridgeRun"), TArray<FName>{TEXT("Medicine")}).ToString(), FString(TEXT("\u6709\u836F\u7684\u8BDD\uFF0C\u6211\u4F1A\u5B89\u5FC3\u5F88\u591A\u3002")));
	TestEqual(TEXT("Food supply gets food response"), NPC->GetSupplyResponse(TEXT("BridgeRun"), TArray<FName>{TEXT("Food")}).ToString(), FString(TEXT("\u8DEF\u4E0A\u81F3\u5C11\u4E0D\u7528\u6D6A\u8D39\u65F6\u95F4\u627E\u5403\u7684\u3002")));
	TestEqual(TEXT("Empty supply gets caution response"), NPC->GetSupplyResponse(TEXT("BridgeRun"), TArray<FName>{}).ToString(), FString(TEXT("\u5C31\u8FD9\u6837\u51FA\u53D1\uFF1F\u8FD9\u53EF\u4E0D\u7B97\u7A33\u59A5\u3002")));

	NPC->NPCCommissionComponent->SetCommissionState(ENPCCommissionState::Busy);
	TestEqual(TEXT("Unavailable NPC refuses new commission"), NPC->GetCommissionOpinion(TEXT("BridgeRun")).ToString(), FString(TEXT("\u6211\u73B0\u5728\u6CA1\u529E\u6CD5\u63A5\u65B0\u7684\u59D4\u6258\u3002")));

	NPC->NPCCommissionComponent->SetCommissionState(ENPCCommissionState::OnCommission);
	NPC->ExitConversation();
	TestEqual(TEXT("Exit restores on commission routine"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::OnCommission);
	TestFalse(TEXT("Exit conversation exits NPC dialogue mode"), Player->IsInNPCDialogueMode());

	NPC->NPCCommissionComponent->SetCommissionState(ENPCCommissionState::Available);
	NPC->InteractWithPlayer(Player);
	NPC->ExitConversation();
	TestEqual(TEXT("Exit restores idle routine when not on commission"), NPC->NPCRoutineComponent->GetRoutineState(), ENPCRoutineState::Idle);
	TestFalse(TEXT("Exit idle conversation exits NPC dialogue mode"), Player->IsInNPCDialogueMode());

	return true;
}

#endif

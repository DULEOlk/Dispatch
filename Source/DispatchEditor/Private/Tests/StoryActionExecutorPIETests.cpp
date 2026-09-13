#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Characters/NPCCharacter.h"
#include "Characters/PlayerCharacter.h"
#include "Commission/CommissionDefinition.h"
#include "Commission/CommissionSubsystem.h"
#include "Component/NPCInfoComponent.h"
#include "Components/StateTreeComponent.h"
#include "Editor/UnrealEdEngine.h"
#include "Engine/Engine.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/Mailbox.h"
#include "Items/WritingDesk.h"
#include "Items/NoticeBoard.h"
#include "Kismet/GameplayStatics.h"
#include "NPC/NPCDefinition.h"
#include "NPC/NPCSceneAnchor.h"
#include "NPC/NPCSceneSubsystem.h"
#include "NPC/NPCSceneTypes.h"
#include "PlayInEditorDataTypes.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/DialogueSubsystem.h"
#include "Quest/LetterDefinition.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Flow/DayFlowManager.h"
#include "Story/Narrative/NarrativeRuntimeSubsystem.h"
#include "Story/Narrative/StoryActionExecutorComponent.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "Story/StoryDirector.h"
#include "StateTree.h"
#include "StateTreeExecutionTypes.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectIterator.h"
#include "UnrealEdGlobals.h"
#include "Widget/LetterWidgetBase.h"
#include "Widget/DialogueUIControllerSubsystem.h"
#include "Widget/DialogueScreenWidget.h"
#include "Widget/UCommissionUIBase.h"
#include "Writing/DailyWritingSubsystem.h"

namespace Dispatch::StoryActionExecutorPIETests
{
constexpr double TimeoutSeconds = 60.0;

struct FPlayablePIEContext
{
	UGameInstance* GameInstance = nullptr;
	APlayerController* PlayerController = nullptr;
};

struct FWritingOwnershipContext
{
	bool bSubmitWriting = false;
	bool bRemovePresentation = false;
	TWeakObjectPtr<APlayerCharacter> Player;
	TWeakObjectPtr<UUserWidget> ReplacementWidget;
	TWeakObjectPtr<UStoryActionExecutorComponent> Executor;
	TWeakObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
	TWeakObjectPtr<UDailyWritingSubsystem> Writing;
	TWeakObjectPtr<UStoryEpisodeDefinition> Episode;
};

struct FLetterPresentationContext
{
	bool bCompleteReading = true;
	TWeakObjectPtr<APlayerCharacter> Player;
	TWeakObjectPtr<AMailbox> Mailbox;
	TWeakObjectPtr<ULetterWidgetBase> Widget;
	TWeakObjectPtr<UStoryActionExecutorComponent> Executor;
	TWeakObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
};

enum class EDialoguePresentationOutcome : uint8
{
	Complete,
	Cancel,
	RemovePresentation
};

struct FDialoguePresentationContext
{
	EDialoguePresentationOutcome Outcome = EDialoguePresentationOutcome::Complete;
	TWeakObjectPtr<APlayerCharacter> Player;
	TWeakObjectPtr<UDialogueScreenWidget> Widget;
	TWeakObjectPtr<UDialogueSubsystem> Dialogue;
	TWeakObjectPtr<UStoryActionExecutorComponent> Executor;
	TWeakObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
	TWeakObjectPtr<UStoryEpisodeDefinition> Episode;
};

enum class ECommissionPresentationOutcome : uint8
{
	Dispatch,
	Cancel,
	RemovePresentation
};

struct FCommissionPresentationContext
{
	ECommissionPresentationOutcome Outcome = ECommissionPresentationOutcome::Dispatch;
	TWeakObjectPtr<APlayerCharacter> Player;
	TWeakObjectPtr<UCommissionUIBase> Widget;
	TWeakObjectPtr<UCommissionSubsystem> Commissions;
	TWeakObjectPtr<UStoryActionExecutorComponent> Executor;
	TWeakObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
	TWeakObjectPtr<UStoryEpisodeDefinition> Episode;
};

enum class ESceneRequestOutcome : uint8
{
	Active,
	Failed,
	TargetLost
};

struct FSceneRequestContext
{
	ESceneRequestOutcome Outcome = ESceneRequestOutcome::Active;
	FName NPCID = NAME_None;
	FName SceneID = NAME_None;
	TWeakObjectPtr<UNPCSceneSubsystem> Scenes;
	TWeakObjectPtr<UStoryActionExecutorComponent> Executor;
	TWeakObjectPtr<UNarrativeRuntimeSubsystem> Runtime;
	TWeakObjectPtr<UStoryEpisodeDefinition> Episode;
};

FPlayablePIEContext FindPlayablePIEContext()
{
	if (GEngine == nullptr)
	{
		return {};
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
				return {GameInstance, PlayerController};
			}
		}
	}
	return {};
}

bool IsEditorPlaySessionIdle()
{
	return GUnrealEd == nullptr
		|| (!GUnrealEd->IsPlaySessionInProgress()
			&& !GUnrealEd->IsPlaySessionRequestQueued()
			&& !GUnrealEd->GetPlayInEditorSessionInfo().IsSet()
			&& FindPlayablePIEContext().GameInstance == nullptr);
}

void MakeValidDay(UDayDefinition* Day)
{
	Day->DayNumber = 1;
	for (const FName SectionID : {FName(TEXT("Event")), FName(TEXT("People")), FName(TEXT("Judgement"))})
	{
		FDailyWritingSection Section;
		Section.SectionID = SectionID;
		FDailyWritingOption Option;
		Option.OptionID = FName(*(SectionID.ToString() + TEXT(".Default")));
		Option.bDefaultOption = true;
		Section.Options.Add(Option);
		Day->DailyWriting.Sections.Add(Section);
	}
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FStartPIECommand, FAutomationTestBase*, Test);
bool FStartPIECommand::Update()
{
	if (GUnrealEd == nullptr || !IsEditorPlaySessionIdle())
	{
		Test->AddError(TEXT("Writing ownership test requires an idle editor play session."));
		return true;
	}

	ULevelEditorPlaySettings* Settings = NewObject<ULevelEditorPlaySettings>(GetTransientPackage());
	Settings->SetPlayNetMode(EPlayNetMode::PIE_Standalone);
	Settings->SetRunUnderOneProcess(true);
	Settings->SetPlayNumberOfClients(1);
	Settings->bLaunchSeparateServer = false;
	FRequestPlaySessionParams Params;
	Params.SessionDestination = EPlaySessionDestinationType::InProcess;
	Params.WorldType = EPlaySessionWorldType::PlayInEditor;
	Params.GlobalMapOverride = TEXT("/Game/Developers/StoryPreview/L_StoryUIPreview");
	Params.bAllowOnlineSubsystem = false;
	Params.EditorPlaySettings = Settings;
	GUnrealEd->RequestPlaySession(Params);
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FRunWritingOwnershipCommand,
	TSharedRef<FWritingOwnershipContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunWritingOwnershipCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr || PIE.PlayerController == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	AWritingDesk* Desk = World->SpawnActor<AWritingDesk>();
	AActor* Owner = World->SpawnActor<AActor>();
	if (!Test->TestNotNull(TEXT("PIE player"), Player)
		|| !Test->TestNotNull(TEXT("PIE writing desk"), Desk)
		|| !Test->TestNotNull(TEXT("PIE executor owner"), Owner))
	{
		return true;
	}
	PIE.PlayerController->Possess(Player);
	FClassProperty* WidgetClassProperty = FindFProperty<FClassProperty>(
		APlayerCharacter::StaticClass(), TEXT("WritingWidgetClass"));
	if (!Test->TestNotNull(TEXT("Writing widget class property"), WidgetClassProperty))
	{
		return true;
	}
	WidgetClassProperty->SetPropertyValue_InContainer(Player, ULetterWidgetBase::StaticClass());

	UDayDefinition* Day = NewObject<UDayDefinition>(PIE.GameInstance);
	MakeValidDay(Day);
	UDailyWritingSubsystem* Writing = PIE.GameInstance->GetSubsystem<UDailyWritingSubsystem>();
	Test->TestTrue(TEXT("Writing day begins"), Writing != nullptr && Writing->BeginDay(Day));

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("WritingOwnership");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->ContentCatalog->Days.Add(Day);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("WritingOwnership");
	Episode->DayNumber = 1;
	Episode->DefaultEntryID = TEXT("Write");
	FNarrativeNodeDefinition Write;
	Write.NodeID = TEXT("Write");
	Write.Action.Type = ENarrativeActionType::OpenWriting;
	Write.Action.ContentAsset = Day;
	Write.FailureNodeID = TEXT("FailureEnd");
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Finish");
	Next.NextNodeID = TEXT("SuccessEnd");
	Next.bDefault = true;
	Write.Transitions.Add(Next);
	FNarrativeNodeDefinition SuccessEnd;
	SuccessEnd.NodeID = TEXT("SuccessEnd");
	SuccessEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	FNarrativeNodeDefinition FailureEnd;
	FailureEnd.NodeID = TEXT("FailureEnd");
	FailureEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {Write, SuccessEnd, FailureEnd};
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);

	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>(Owner);
	Owner->AddInstanceComponent(Executor);
	Executor->RegisterComponent();
	Executor->WritingDesk = Desk;
	UNarrativeRuntimeSubsystem* Runtime = PIE.GameInstance->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Test->TestTrue(TEXT("Executor binds"), Executor->StartExecutor(Runtime));
	FText Error;
	Test->TestTrue(TEXT("Campaign opens writing presentation"), Runtime->StartCampaign(Campaign, Error));
	Test->TestTrue(TEXT("Executor owns an active writing session"), Player->IsWriting());
	UUserWidget* OriginalWidget = Player->GetActiveWritingWidget();
	Test->TestNotNull(TEXT("Original writing widget"), OriginalWidget);
	if (Context->bSubmitWriting)
	{
		for (const FDailyWritingSection& Section : Day->DailyWriting.Sections)
		{
			Test->TestTrue(TEXT("Default writing option can be selected"),
				Writing->SelectOption(Section.SectionID, Section.Options[0].OptionID));
		}
		Test->TestTrue(TEXT("Selected writing draft is complete"), Writing->CanSubmitCurrentDay());
		FSubmittedDailyRecord SubmittedRecord;
		Test->TestTrue(TEXT("Complete writing draft submits"), Writing->SubmitCurrentDay(SubmittedRecord));
		Test->TestEqual(TEXT("Submitted record retains the source Day"),
			SubmittedRecord.SourceDay.Get(), Day);
		Context->Player = Player;
		Context->ReplacementWidget = OriginalWidget;
		Context->Executor = Executor;
		Context->Runtime = Runtime;
		Context->Writing = Writing;
		Context->Episode = Episode;
		return true;
	}
	if (Context->bRemovePresentation)
	{
		OriginalWidget->RemoveFromParent();
		Test->TestTrue(TEXT("Removing only the widget leaves writing mode active until Executor cleanup"),
			Player->IsWriting());
		Context->Player = Player;
		Context->ReplacementWidget = OriginalWidget;
		Context->Executor = Executor;
		Context->Runtime = Runtime;
		Context->Writing = Writing;
		Context->Episode = Episode;
		return true;
	}
	Player->ExitWritingMode();
	Test->TestTrue(TEXT("Player can open a replacement session at the same desk"),
		Player->TryEnterWritingMode(Desk));
	UUserWidget* ReplacementWidget = Player->GetActiveWritingWidget();
	Test->TestNotNull(TEXT("Replacement writing widget"), ReplacementWidget);
	Test->TestTrue(TEXT("Replacement session has a distinct widget"), ReplacementWidget != OriginalWidget);
	Context->Player = Player;
	Context->ReplacementWidget = ReplacementWidget;
	Context->Executor = Executor;
	Context->Runtime = Runtime;
	Context->Writing = Writing;
	Context->Episode = Episode;
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForWritingCancellationCommand,
	TSharedRef<FWritingOwnershipContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FWaitForWritingCancellationCommand::Update()
{
	if (!Context->Player.IsValid() || !Context->ReplacementWidget.IsValid()
		|| !Context->Executor.IsValid() || !Context->Runtime.IsValid() || !Context->Writing.IsValid()
		|| !Context->Episode.IsValid())
	{
		Test->AddError(TEXT("Writing ownership fixture was destroyed before deferred cancellation completed."));
		return true;
	}
	if (Context->Runtime->IsWaitingForAction())
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for deferred writing cancellation to cross a frame."));
		return true;
	}

	if (Context->bSubmitWriting)
	{
	Test->TestEqual(TEXT("Writing submission advances the episode"),
			Context->Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
		Test->TestTrue(TEXT("Writing subsystem retains the submitted day"),
			Context->Writing->HasSubmittedDay(1));
		Test->TestFalse(TEXT("Successful request cleanup exits the owned writing session"),
			Context->Player->IsWriting());
		Test->TestFalse(TEXT("Successful request cleanup removes the owned writing widget"),
			Context->ReplacementWidget->IsInViewport());
		FStoryFactKey SuccessEnd;
		SuccessEnd.Type = EStoryFactType::NodeCompleted;
		SuccessEnd.SourceAsset = Context->Episode.Get();
		SuccessEnd.SubID = TEXT("SuccessEnd");
		Test->TestTrue(TEXT("Writing submission selects the success branch"),
			Context->Runtime->GetFactLedger().HasFact(SuccessEnd));
		Context->Executor->StopExecutor();
		Context->Runtime->StopCampaign();
		return true;
	}
	if (Context->bRemovePresentation)
	{
		Test->TestEqual(TEXT("Removed writing presentation advances through the failure path"),
			Context->Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
		FStoryFactKey FailureEnd;
		FailureEnd.Type = EStoryFactType::NodeCompleted;
		FailureEnd.SourceAsset = Context->Episode.Get();
		FailureEnd.SubID = TEXT("FailureEnd");
		Test->TestTrue(TEXT("Removed writing presentation selects the failure branch"),
			Context->Runtime->GetFactLedger().HasFact(FailureEnd));
		Test->TestFalse(TEXT("Removed writing presentation cleanup exits writing mode"),
			Context->Player->IsWriting());
		Test->TestFalse(TEXT("Removed writing presentation stays out of the viewport"),
			Context->ReplacementWidget->IsInViewport());
		Test->TestFalse(TEXT("Removed writing presentation does not submit the day"),
			Context->Writing->HasSubmittedDay(1));
		Context->Executor->StopExecutor();
		Context->Runtime->StopCampaign();
		return true;
	}

	Test->TestTrue(TEXT("Deferred old request cleanup preserves replacement writing session"),
		Context->Player->IsWriting());
	Test->TestEqual(TEXT("Deferred old request cleanup preserves replacement widget"),
		Context->Player->GetActiveWritingWidget(), Context->ReplacementWidget.Get());
	Context->Executor->StopExecutor();
	Test->TestTrue(TEXT("Stopping completed executor preserves replacement writing session"),
		Context->Player->IsWriting());
	Context->Player->ExitWritingMode();
	Context->Runtime->StopCampaign();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FRunLetterPresentationCommand,
	TSharedRef<FLetterPresentationContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunLetterPresentationCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr || PIE.PlayerController == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	AMailbox* Mailbox = World->SpawnActor<AMailbox>();
	AActor* Owner = World->SpawnActor<AActor>();
	if (!Test->TestNotNull(TEXT("PIE player"), Player)
		|| !Test->TestNotNull(TEXT("PIE mailbox"), Mailbox)
		|| !Test->TestNotNull(TEXT("PIE executor owner"), Owner))
	{
		return true;
	}
	PIE.PlayerController->Possess(Player);
	Mailbox->LetterWidgetClass = ULetterWidgetBase::StaticClass();

	ULetterDefinition* Letter = NewObject<ULetterDefinition>(PIE.GameInstance);
	Letter->LetterID = TEXT("Letter.Executor.PIE");
	Letter->Title = FText::FromString(TEXT("Executor PIE letter"));
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("LetterPresentation");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->ContentCatalog->Letters.Add(Letter);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("LetterPresentation");
	Episode->DefaultEntryID = TEXT("Letter");
	FNarrativeNodeDefinition LetterNode;
	LetterNode.NodeID = TEXT("Letter");
	LetterNode.Action.Type = ENarrativeActionType::PresentLetter;
	LetterNode.Action.ContentAsset = Letter;
	LetterNode.FailureNodeID = TEXT("End");
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Finish");
	Next.NextNodeID = TEXT("End");
	Next.bDefault = true;
	LetterNode.Transitions.Add(Next);
	FNarrativeNodeDefinition End;
	End.NodeID = TEXT("End");
	End.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {LetterNode, End};
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);

	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>(Owner);
	Owner->AddInstanceComponent(Executor);
	Executor->RegisterComponent();
	Executor->Mailbox = Mailbox;
	UNarrativeRuntimeSubsystem* Runtime = PIE.GameInstance->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Test->TestTrue(TEXT("Executor binds"), Executor->StartExecutor(Runtime));
	FText Error;
	Test->TestTrue(TEXT("Campaign opens letter presentation"), Runtime->StartCampaign(Campaign, Error));
	Test->TestTrue(TEXT("Executor delivers letter to mailbox"), Mailbox->bHasLetter);
	Test->TestEqual(TEXT("Mailbox retains the requested letter"), Mailbox->CurrentLetter.Get(), Letter);

	ULetterWidgetBase* LetterWidget = nullptr;
	for (TObjectIterator<ULetterWidgetBase> It; It; ++It)
	{
		if (It->GetWorld() == World && It->GetCurrentLetter() == Letter && It->IsInViewport())
		{
			LetterWidget = *It;
			break;
		}
	}
	if (!Test->TestNotNull(TEXT("Executor creates a real letter widget in the PIE viewport"), LetterWidget))
	{
		return true;
	}
	if (Context->bCompleteReading)
	{
		Test->TestTrue(TEXT("Player closes and collects the delivered letter"), LetterWidget->CloseLetter());
		Test->TestFalse(TEXT("Completed reading clears mailbox state"), Mailbox->bHasLetter);
		Test->TestNull(TEXT("Completed reading clears mailbox letter"), Mailbox->CurrentLetter.Get());
	}
	else
	{
		LetterWidget->RemoveFromParent();
		Test->TestTrue(TEXT("Cancelled reading retains mailbox state"), Mailbox->bHasLetter);
		Test->TestEqual(TEXT("Cancelled reading retains the delivered letter"), Mailbox->CurrentLetter.Get(), Letter);
	}
	Test->TestFalse(TEXT("Closed letter widget leaves the viewport"), LetterWidget->IsInViewport());

	Context->Player = Player;
	Context->Mailbox = Mailbox;
	Context->Widget = LetterWidget;
	Context->Executor = Executor;
	Context->Runtime = Runtime;
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForLetterCompletionCommand,
	TSharedRef<FLetterPresentationContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FWaitForLetterCompletionCommand::Update()
{
	if (!Context->Player.IsValid() || !Context->Mailbox.IsValid() || !Context->Widget.IsValid()
		|| !Context->Executor.IsValid() || !Context->Runtime.IsValid())
	{
		Test->AddError(TEXT("Letter presentation fixture was destroyed before deferred completion."));
		return true;
	}
	if (Context->Runtime->IsWaitingForAction())
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for deferred letter completion to cross a frame."));
		return true;
	}

	Test->TestEqual(TEXT("Letter result advances the episode"),
		Context->Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	Test->TestEqual(TEXT("Deferred cleanup preserves the expected mailbox occupancy"),
		Context->Mailbox->bHasLetter, !Context->bCompleteReading);
	Test->TestFalse(TEXT("Deferred cleanup leaves the completed widget out of the viewport"),
		Context->Widget->IsInViewport());
	Context->Executor->StopExecutor();
	Context->Runtime->StopCampaign();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FRunDialoguePresentationCommand,
	TSharedRef<FDialoguePresentationContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunDialoguePresentationCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr || PIE.PlayerController == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	AActor* Owner = World->SpawnActor<AActor>();
	if (!Test->TestNotNull(TEXT("PIE player"), Player)
		|| !Test->TestNotNull(TEXT("PIE executor owner"), Owner))
	{
		return true;
	}
	PIE.PlayerController->Possess(Player);

	UDialogueDefinition* Definition = NewObject<UDialogueDefinition>(PIE.GameInstance);
	Definition->DialogueID = TEXT("Dialogue.Executor.PIE");
	Definition->StartNodeID = TEXT("Opening");
	FDialogueNodeDefinition Opening;
	Opening.NodeID = TEXT("Opening");
	Opening.Node.NodeType = EDialogueNodeType::LineNode;
	Opening.Node.SpeakerName = FText::FromString(TEXT("Executor"));
	Opening.Node.LineText = FText::FromString(TEXT("Continue to finish."));
	Opening.Node.NextNodeID = TEXT("DialogueExit");
	FDialogueNodeDefinition DialogueExit;
	DialogueExit.NodeID = TEXT("DialogueExit");
	DialogueExit.Node.NodeType = EDialogueNodeType::ExitNode;
	Definition->Nodes = {Opening, DialogueExit};

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("DialoguePresentation");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->ContentCatalog->Dialogues.Add(Definition);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("DialoguePresentation");
	Episode->DefaultEntryID = TEXT("Dialogue");
	FNarrativeNodeDefinition DialogueNode;
	DialogueNode.NodeID = TEXT("Dialogue");
	DialogueNode.Action.Type = ENarrativeActionType::StartDialogue;
	DialogueNode.Action.ContentAsset = Definition;
	DialogueNode.FailureNodeID = TEXT("FailureEnd");
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Finish");
	Next.NextNodeID = TEXT("SuccessEnd");
	Next.bDefault = true;
	DialogueNode.Transitions.Add(Next);
	FNarrativeNodeDefinition SuccessEnd;
	SuccessEnd.NodeID = TEXT("SuccessEnd");
	SuccessEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	FNarrativeNodeDefinition FailureEnd;
	FailureEnd.NodeID = TEXT("FailureEnd");
	FailureEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {DialogueNode, SuccessEnd, FailureEnd};
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);
	TArray<FText> CampaignErrors;
	if (!Campaign->ValidateDefinition(CampaignErrors))
	{
		TArray<FString> Messages;
		for (const FText& CampaignError : CampaignErrors)
		{
			Messages.Add(CampaignError.ToString());
		}
		Test->AddError(TEXT("Invalid dialogue presentation fixture: ")
			+ FString::Join(Messages, TEXT(" | ")));
		return true;
	}

	UDialogueUIControllerSubsystem* DialogueUI = PIE.PlayerController->GetLocalPlayer()
		? PIE.PlayerController->GetLocalPlayer()->GetSubsystem<UDialogueUIControllerSubsystem>()
		: nullptr;
	UDialogueSubsystem* Dialogue = PIE.GameInstance->GetSubsystem<UDialogueSubsystem>();
	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>(Owner);
	Owner->AddInstanceComponent(Executor);
	Executor->RegisterComponent();
	UNarrativeRuntimeSubsystem* Runtime = PIE.GameInstance->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Test->TestNotNull(TEXT("Dialogue UI controller"), DialogueUI);
	Test->TestNotNull(TEXT("Dialogue subsystem"), Dialogue);
	Test->TestTrue(TEXT("Executor binds"), Executor->StartExecutor(Runtime));
	FText Error;
	Test->TestTrue(TEXT("Campaign opens dialogue presentation"), Runtime->StartCampaign(Campaign, Error));
	Test->TestTrue(TEXT("Narrative waits for the dialogue result"), Runtime->IsWaitingForAction());
	Test->TestTrue(TEXT("Executor starts a real dialogue session"),
		Dialogue && Dialogue->IsDialogueSessionActive());
	UDialogueScreenWidget* DialogueWidget = DialogueUI ? DialogueUI->GetDialogueWidget() : nullptr;
	if (!Test->TestNotNull(TEXT("Executor creates the configured dialogue widget"), DialogueWidget))
	{
		return true;
	}
	Test->TestTrue(TEXT("Dialogue widget enters the PIE viewport"), DialogueWidget->IsInViewport());
	Test->TestTrue(TEXT("Dialogue presentation owns player UI input"), Player->IsInNPCDialogueMode());

	switch (Context->Outcome)
	{
	case EDialoguePresentationOutcome::Complete:
		Test->TestTrue(TEXT("Continuing the authored line reaches its Exit node"),
			Dialogue->ContinueDialogue());
		break;
	case EDialoguePresentationOutcome::Cancel:
		Dialogue->CloseDialogueSession();
		break;
	case EDialoguePresentationOutcome::RemovePresentation:
		DialogueWidget->RemoveFromParent();
		Test->TestTrue(TEXT("Removing only the widget leaves the source dialogue active until Executor cleanup"),
			Dialogue->IsDialogueSessionActive());
		break;
	}

	Context->Player = Player;
	Context->Widget = DialogueWidget;
	Context->Dialogue = Dialogue;
	Context->Executor = Executor;
	Context->Runtime = Runtime;
	Context->Episode = Episode;
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForDialogueCompletionCommand,
	TSharedRef<FDialoguePresentationContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FWaitForDialogueCompletionCommand::Update()
{
	if (!Context->Player.IsValid() || !Context->Widget.IsValid() || !Context->Dialogue.IsValid()
		|| !Context->Executor.IsValid() || !Context->Runtime.IsValid() || !Context->Episode.IsValid())
	{
		Test->AddError(TEXT("Dialogue presentation fixture was destroyed before deferred completion."));
		return true;
	}
	if (Context->Runtime->IsWaitingForAction())
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for deferred dialogue completion to cross a frame."));
		return true;
	}

	Test->TestEqual(TEXT("Dialogue result advances the episode"),
		Context->Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	FStoryFactKey ExpectedEnd;
	ExpectedEnd.Type = EStoryFactType::NodeCompleted;
	ExpectedEnd.SourceAsset = Context->Episode.Get();
	ExpectedEnd.SubID = Context->Outcome == EDialoguePresentationOutcome::Complete
		? FName(TEXT("SuccessEnd")) : FName(TEXT("FailureEnd"));
	Test->TestTrue(TEXT("Dialogue result selects the expected narrative branch"),
		Context->Runtime->GetFactLedger().HasFact(ExpectedEnd));
	Test->TestFalse(TEXT("Deferred result cleanup closes the Executor-owned dialogue session"),
		Context->Dialogue->IsDialogueSessionActive());
	Test->TestFalse(TEXT("Deferred result cleanup releases player dialogue input"),
		Context->Player->IsInNPCDialogueMode());
	Test->TestFalse(TEXT("Deferred result cleanup leaves no dialogue widget in the viewport"),
		Context->Widget->IsInViewport());
	Context->Executor->StopExecutor();
	Context->Runtime->StopCampaign();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FRunCommissionPresentationCommand,
	TSharedRef<FCommissionPresentationContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunCommissionPresentationCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr || PIE.PlayerController == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	ANPCCharacter* NPC = World->SpawnActor<ANPCCharacter>();
	AActor* Owner = World->SpawnActor<AActor>();
	if (!Test->TestNotNull(TEXT("PIE player"), Player)
		|| !Test->TestNotNull(TEXT("PIE NPC"), NPC)
		|| !Test->TestNotNull(TEXT("PIE executor owner"), Owner))
	{
		return true;
	}
	PIE.PlayerController->Possess(Player);
	const FName NPCID(TEXT("NPC.CommissionPresentation"));
	NPC->NPCInfoComponent->NPCInfo.NPCID = NPCID;
	NPC->NPCInfoComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Commission presentation NPC"));
	UNPCDefinition* NPCDefinition = NewObject<UNPCDefinition>(PIE.GameInstance);
	NPCDefinition->NPCID = NPCID;
	NPCDefinition->DisplayName = FText::FromString(TEXT("Commission presentation NPC"));
	UCommissionDefinition* Commission = NewObject<UCommissionDefinition>(PIE.GameInstance);
	Commission->CommissionID = TEXT("Commission.Executor.PIE");
	Commission->AllowedPreparationTypes = {ECommissionPreparationType::Item};
	Commission->DefaultOutcomeID = TEXT("Outcome.Default");
	FCommissionBranchRule DefaultBranch;
	DefaultBranch.OutcomeID = Commission->DefaultOutcomeID;
	DefaultBranch.Outcome.OutcomeID = Commission->DefaultOutcomeID;
	Commission->Branches.Add(DefaultBranch);

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("CommissionPresentation");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->ContentCatalog->Commissions.Add(Commission);
	Campaign->ContentCatalog->NPCs.Add(NPCDefinition);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("CommissionPresentation");
	Episode->DefaultEntryID = TEXT("Commission");
	FNarrativeNodeDefinition CommissionNode;
	CommissionNode.NodeID = TEXT("Commission");
	CommissionNode.Action.Type = ENarrativeActionType::OpenCommission;
	CommissionNode.Action.ContentAsset = Commission;
	CommissionNode.Action.TargetAsset = NPCDefinition;
	CommissionNode.FailureNodeID = TEXT("FailureEnd");
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Finish");
	Next.NextNodeID = TEXT("SuccessEnd");
	Next.bDefault = true;
	CommissionNode.Transitions.Add(Next);
	FNarrativeNodeDefinition SuccessEnd;
	SuccessEnd.NodeID = TEXT("SuccessEnd");
	SuccessEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	FNarrativeNodeDefinition FailureEnd;
	FailureEnd.NodeID = TEXT("FailureEnd");
	FailureEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {CommissionNode, SuccessEnd, FailureEnd};
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);
	TArray<FText> CampaignErrors;
	if (!Campaign->ValidateDefinition(CampaignErrors))
	{
		TArray<FString> Messages;
		for (const FText& CampaignError : CampaignErrors)
		{
			Messages.Add(CampaignError.ToString());
		}
		Test->AddError(TEXT("Invalid commission presentation fixture: ")
			+ FString::Join(Messages, TEXT(" | ")));
		return true;
	}

	UDispatchContentSettings* Settings = GetMutableDefault<UDispatchContentSettings>();
	const TSoftClassPtr<UCommissionUIBase> OriginalCommissionWidgetClass = Settings->CommissionWidgetClass;
	Settings->CommissionWidgetClass = UCommissionUIBase::StaticClass();
	UDialogueUIControllerSubsystem* CommissionUI = PIE.PlayerController->GetLocalPlayer()
		? PIE.PlayerController->GetLocalPlayer()->GetSubsystem<UDialogueUIControllerSubsystem>()
		: nullptr;
	UCommissionSubsystem* Commissions = PIE.GameInstance->GetSubsystem<UCommissionSubsystem>();
	ADayFlowManager* DayFlow = Cast<ADayFlowManager>(
		UGameplayStatics::GetActorOfClass(World, ADayFlowManager::StaticClass()));
	if (!DayFlow)
	{
		DayFlow = World->SpawnActor<ADayFlowManager>();
	}
	AStoryDirector* StoryDirector = Cast<AStoryDirector>(
		UGameplayStatics::GetActorOfClass(World, AStoryDirector::StaticClass()));
	if (!StoryDirector)
	{
		StoryDirector = World->SpawnActorDeferred<AStoryDirector>(
			AStoryDirector::StaticClass(), FTransform::Identity);
		if (StoryDirector)
		{
			StoryDirector->bStartStoryFlowAutomatically = false;
			UGameplayStatics::FinishSpawningActor(StoryDirector, FTransform::Identity);
		}
	}
	if (DayFlow)
	{
		DayFlow->CurrentDay = 1;
		DayFlow->Phase = EStoryDayPhase::PlayingDay;
		DayFlow->MaxDays = 7;
	}
	if (Commissions)
	{
		Commissions->SetOutcomeDependenciesForTesting(nullptr, nullptr, StoryDirector);
	}
	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>(Owner);
	Owner->AddInstanceComponent(Executor);
	Executor->RegisterComponent();
	UNarrativeRuntimeSubsystem* Runtime = PIE.GameInstance->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Test->TestNotNull(TEXT("Commission UI controller"), CommissionUI);
	Test->TestNotNull(TEXT("Commission subsystem"), Commissions);
	Test->TestNotNull(TEXT("Commission presentation DayFlow"), DayFlow);
	Test->TestNotNull(TEXT("Commission presentation StoryDirector"), StoryDirector);
	Test->TestTrue(TEXT("Executor binds"), Executor->StartExecutor(Runtime));
	FText Error;
	const bool bStarted = Runtime->StartCampaign(Campaign, Error);
	Settings->CommissionWidgetClass = OriginalCommissionWidgetClass;
	Test->TestTrue(TEXT("Campaign opens commission presentation"), bStarted);
	Test->TestTrue(TEXT("Narrative waits for the commission result"), Runtime->IsWaitingForAction());
	UCommissionUIBase* CommissionWidget = CommissionUI ? CommissionUI->GetCommissionWidget() : nullptr;
	if (!Test->TestNotNull(TEXT("Executor creates a real commission widget"), CommissionWidget))
	{
		return true;
	}
	Test->TestTrue(TEXT("Commission widget enters the PIE viewport"), CommissionWidget->IsInViewport());
	Test->TestTrue(TEXT("Commission presentation owns player UI input"), Player->IsInNPCDialogueMode());
	Test->TestTrue(TEXT("Commission presentation creates a real draft"),
		Commissions && Commissions->HasCurrentDraft());
	Test->TestEqual(TEXT("Commission draft uses the requested definition"),
		CommissionWidget->CurrentDefinition.Definition.Get(), Commission);

	switch (Context->Outcome)
	{
	case ECommissionPresentationOutcome::Dispatch:
		Test->TestTrue(TEXT("Commission UI confirms the real dispatch transaction"),
			CommissionWidget->ConfirmCommission());
		break;
	case ECommissionPresentationOutcome::Cancel:
		CommissionWidget->CancelCommission();
		break;
	case ECommissionPresentationOutcome::RemovePresentation:
		CommissionWidget->RemoveFromParent();
		Test->TestTrue(TEXT("Removing only the widget preserves the draft until Executor cleanup"),
			Commissions->HasCurrentDraft());
		break;
	}

	Context->Player = Player;
	Context->Widget = CommissionWidget;
	Context->Commissions = Commissions;
	Context->Executor = Executor;
	Context->Runtime = Runtime;
	Context->Episode = Episode;
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForCommissionCompletionCommand,
	TSharedRef<FCommissionPresentationContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FWaitForCommissionCompletionCommand::Update()
{
	if (!Context->Player.IsValid() || !Context->Widget.IsValid() || !Context->Commissions.IsValid()
		|| !Context->Executor.IsValid() || !Context->Runtime.IsValid() || !Context->Episode.IsValid())
	{
		Test->AddError(TEXT("Commission presentation fixture was destroyed before deferred completion."));
		return true;
	}
	if (Context->Runtime->IsWaitingForAction())
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for deferred commission completion to cross a frame."));
		return true;
	}

	Test->TestEqual(TEXT("Commission result advances the episode"),
		Context->Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	FStoryFactKey ExpectedEnd;
	ExpectedEnd.Type = EStoryFactType::NodeCompleted;
	ExpectedEnd.SourceAsset = Context->Episode.Get();
	ExpectedEnd.SubID = Context->Outcome == ECommissionPresentationOutcome::Dispatch
		? FName(TEXT("SuccessEnd")) : FName(TEXT("FailureEnd"));
	Test->TestTrue(TEXT("Commission result selects the expected narrative branch"),
		Context->Runtime->GetFactLedger().HasFact(ExpectedEnd));
	Test->TestEqual(TEXT("Only a confirmed dispatch creates a committed instance"),
		Context->Commissions->GetCommissionInstances().Num(),
		Context->Outcome == ECommissionPresentationOutcome::Dispatch ? 1 : 0);
	Test->TestFalse(TEXT("Deferred result cleanup leaves no mutable commission draft"),
		Context->Commissions->HasCurrentDraft());
	Test->TestFalse(TEXT("Deferred result cleanup releases player dialogue input"),
		Context->Player->IsInNPCDialogueMode());
	Test->TestFalse(TEXT("Deferred result cleanup leaves no commission widget in the viewport"),
		Context->Widget->IsInViewport());
	Context->Executor->StopExecutor();
	Context->Runtime->StopCampaign();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FRunSceneRequestCommand,
	TSharedRef<FSceneRequestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunSceneRequestCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr || PIE.PlayerController == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	ANPCCharacter* NPC = World->SpawnActor<ANPCCharacter>();
	AActor* Owner = World->SpawnActor<AActor>();
	if (!Test->TestNotNull(TEXT("PIE player"), Player)
		|| !Test->TestNotNull(TEXT("PIE NPC"), NPC)
		|| !Test->TestNotNull(TEXT("PIE executor owner"), Owner))
	{
		return true;
	}
	PIE.PlayerController->Possess(Player);
	UNPCSceneSubsystem* Scenes = World->GetSubsystem<UNPCSceneSubsystem>();
	if (!Test->TestNotNull(TEXT("NPC scene subsystem"), Scenes))
	{
		return true;
	}
	Context->NPCID = TEXT("NPC.SceneRequest");
	Context->SceneID = TEXT("Scene.Executor.PIE");
	NPC->NPCInfoComponent->NPCInfo.NPCID = Context->NPCID;
	UNPCDefinition* NPCDefinition = NewObject<UNPCDefinition>(PIE.GameInstance);
	NPCDefinition->NPCID = Context->NPCID;
	NPCDefinition->DisplayName = FText::FromString(TEXT("Scene request NPC"));
	UDataTable* SceneTable = NewObject<UDataTable>(PIE.GameInstance);
	SceneTable->RowStruct = FNPCSceneRow::StaticStruct();
	FNPCSceneRow SceneRow;
	SceneRow.NPCID = Context->NPCID;
	SceneRow.ArrivalMode = Context->Outcome == ESceneRequestOutcome::Active
		? ENPCSceneArrivalMode::KeepPosition : ENPCSceneArrivalMode::Move;
	SceneRow.ExitPolicy = ENPCSceneExitPolicy::RestorePrevious;
	if (SceneRow.ArrivalMode == ENPCSceneArrivalMode::Move)
	{
		SceneRow.AnchorID = TEXT("Anchor.SceneRequest");
		ANPCSceneAnchor* Anchor = World->SpawnActor<ANPCSceneAnchor>();
		if (!Test->TestNotNull(TEXT("PIE scene anchor"), Anchor))
		{
			return true;
		}
		Anchor->AnchorID = SceneRow.AnchorID;
		Scenes->RegisterAnchor(Anchor);
		Scenes->SetDeferMovesForTesting(true);
	}
	SceneTable->AddRow(Context->SceneID, SceneRow);
	Scenes->SetNPCSceneTableForTesting(SceneTable);

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("SceneRequest");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->ContentCatalog->NPCs.Add(NPCDefinition);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("SceneRequest");
	Episode->DefaultEntryID = TEXT("Scene");
	FNarrativeNodeDefinition SceneNode;
	SceneNode.NodeID = TEXT("Scene");
	SceneNode.Action.Type = ENarrativeActionType::RequestScene;
	SceneNode.Action.TargetAsset = NPCDefinition;
	SceneNode.Action.ContextID = Context->SceneID;
	SceneNode.FailureNodeID = TEXT("FailureEnd");
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Finish");
	Next.NextNodeID = TEXT("SuccessEnd");
	Next.bDefault = true;
	SceneNode.Transitions.Add(Next);
	FNarrativeNodeDefinition SuccessEnd;
	SuccessEnd.NodeID = TEXT("SuccessEnd");
	SuccessEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	FNarrativeNodeDefinition FailureEnd;
	FailureEnd.NodeID = TEXT("FailureEnd");
	FailureEnd.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {SceneNode, SuccessEnd, FailureEnd};
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);
	TArray<FText> CampaignErrors;
	if (!Campaign->ValidateDefinition(CampaignErrors))
	{
		TArray<FString> Messages;
		for (const FText& CampaignError : CampaignErrors)
		{
			Messages.Add(CampaignError.ToString());
		}
		Test->AddError(TEXT("Invalid scene request fixture: ")
			+ FString::Join(Messages, TEXT(" | ")));
		return true;
	}

	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>(Owner);
	Owner->AddInstanceComponent(Executor);
	Executor->RegisterComponent();
	UNarrativeRuntimeSubsystem* Runtime = PIE.GameInstance->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Test->TestTrue(TEXT("Executor binds"), Executor->StartExecutor(Runtime));
	FText Error;
	Test->TestTrue(TEXT("Campaign accepts the scene action"), Runtime->StartCampaign(Campaign, Error));
	Test->TestTrue(TEXT("Narrative waits for the scene result"), Runtime->IsWaitingForAction());
	Test->TestEqual(TEXT("Executor starts the requested configured scene"),
		Scenes->GetActiveSceneID(Context->NPCID), Context->SceneID);
	const ENPCSceneStatus ExpectedInitialStatus = Context->Outcome == ESceneRequestOutcome::Active
		? ENPCSceneStatus::Active : ENPCSceneStatus::Moving;
	Test->TestEqual(TEXT("Scene enters the expected initial status"),
		Scenes->GetNPCSceneStatus(Context->NPCID), ExpectedInitialStatus);
	if (Context->Outcome == ESceneRequestOutcome::Failed)
	{
		Scenes->CompleteMoveForTesting(Context->NPCID, false);
		Test->TestEqual(TEXT("Failed move exposes Failed before Executor handles it"),
			Scenes->GetNPCSceneStatus(Context->NPCID), ENPCSceneStatus::Failed);
	}
	else if (Context->Outcome == ESceneRequestOutcome::TargetLost)
	{
		NPC->Destroy();
		Test->TestFalse(TEXT("Destroyed scene target becomes invalid before Executor handles it"),
			IsValid(NPC));
	}

	Context->Scenes = Scenes;
	Context->Executor = Executor;
	Context->Runtime = Runtime;
	Context->Episode = Episode;
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_THREE_PARAMETER(
	FWaitForSceneRequestCommand,
	TSharedRef<FSceneRequestContext>, Context,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FWaitForSceneRequestCommand::Update()
{
	if (!Context->Scenes.IsValid() || !Context->Executor.IsValid()
		|| !Context->Runtime.IsValid() || !Context->Episode.IsValid())
	{
		Test->AddError(TEXT("Scene request fixture was destroyed before deferred completion."));
		return true;
	}
	if (Context->Runtime->IsWaitingForAction())
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for deferred scene completion to cross a frame."));
		return true;
	}

	Test->TestEqual(TEXT("Scene result advances the episode"),
		Context->Runtime->GetRunState(), ENarrativeNodeRunState::EpisodeCompleted);
	FStoryFactKey ExpectedEnd;
	ExpectedEnd.Type = EStoryFactType::NodeCompleted;
	ExpectedEnd.SourceAsset = Context->Episode.Get();
	ExpectedEnd.SubID = Context->Outcome == ESceneRequestOutcome::Active
		? FName(TEXT("SuccessEnd")) : FName(TEXT("FailureEnd"));
	Test->TestTrue(TEXT("Scene result selects the expected narrative branch"),
		Context->Runtime->GetFactLedger().HasFact(ExpectedEnd));
	if (Context->Outcome == ESceneRequestOutcome::Active)
	{
		Test->TestEqual(TEXT("Successful request leaves the activated scene running"),
			Context->Scenes->GetActiveSceneID(Context->NPCID), Context->SceneID);
	}
	else
	{
		Test->TestTrue(TEXT("Failed request removes the Executor-owned scene record"),
			Context->Scenes->GetActiveSceneID(Context->NPCID).IsNone());
	}
	Context->Executor->StopExecutor();
	if (Context->Outcome == ESceneRequestOutcome::Active)
	{
		Context->Scenes->StopNPCScene(Context->NPCID, true);
	}
	else if (!Context->Scenes->GetActiveSceneID(Context->NPCID).IsNone())
	{
		Context->Scenes->StopNPCScene(Context->NPCID, true);
	}
	Context->Runtime->StopCampaign();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FRunCommissionInspectInterlockCommand,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunCommissionInspectInterlockCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr || PIE.PlayerController == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	APlayerCharacter* Player = World->SpawnActor<APlayerCharacter>();
	ANoticeBoard* Board = World->SpawnActor<ANoticeBoard>();
	ANPCCharacter* NPC = World->SpawnActor<ANPCCharacter>();
	AActor* Owner = World->SpawnActor<AActor>();
	if (!Test->TestNotNull(TEXT("PIE player"), Player)
		|| !Test->TestNotNull(TEXT("PIE notice board"), Board)
		|| !Test->TestNotNull(TEXT("PIE NPC"), NPC)
		|| !Test->TestNotNull(TEXT("PIE executor owner"), Owner))
	{
		return true;
	}
	PIE.PlayerController->Possess(Player);
	FClassProperty* InspectWidgetClassProperty = FindFProperty<FClassProperty>(
		APlayerCharacter::StaticClass(), TEXT("BoardInspectWidgetClass"));
	if (!Test->TestNotNull(TEXT("Inspect widget class property"), InspectWidgetClassProperty))
	{
		return true;
	}
	InspectWidgetClassProperty->SetPropertyValue_InContainer(Player, UCommissionUIBase::StaticClass());
	Player->EnterInspectMode(Board);
	Test->TestTrue(TEXT("Player begins in inspect mode"), Player->IsInspecting());

	const FName NPCID(TEXT("NPC.InspectInterlock"));
	NPC->NPCInfoComponent->NPCInfo.NPCID = NPCID;
	UNPCDefinition* NPCDefinition = NewObject<UNPCDefinition>(PIE.GameInstance);
	NPCDefinition->NPCID = NPCID;
	NPCDefinition->DisplayName = FText::FromString(TEXT("Inspect interlock NPC"));
	UCommissionDefinition* Commission = NewObject<UCommissionDefinition>(PIE.GameInstance);
	Commission->CommissionID = TEXT("Commission.InspectInterlock");
	Commission->AllowedPreparationTypes = {ECommissionPreparationType::Item};
	Commission->DefaultOutcomeID = TEXT("Outcome.Default");
	FCommissionBranchRule DefaultBranch;
	DefaultBranch.OutcomeID = Commission->DefaultOutcomeID;
	DefaultBranch.Outcome.OutcomeID = Commission->DefaultOutcomeID;
	Commission->Branches.Add(DefaultBranch);

	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("CommissionInspectInterlock");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->ContentCatalog->Commissions.Add(Commission);
	Campaign->ContentCatalog->NPCs.Add(NPCDefinition);
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("CommissionInspectInterlock");
	Episode->DefaultEntryID = TEXT("Commission");
	FNarrativeNodeDefinition CommissionNode;
	CommissionNode.NodeID = TEXT("Commission");
	CommissionNode.Action.Type = ENarrativeActionType::OpenCommission;
	CommissionNode.Action.ContentAsset = Commission;
	CommissionNode.Action.TargetAsset = NPCDefinition;
	FNarrativeTransitionDefinition Next;
	Next.TransitionID = TEXT("Finish");
	Next.NextNodeID = TEXT("End");
	Next.bDefault = true;
	CommissionNode.Transitions.Add(Next);
	FNarrativeNodeDefinition End;
	End.NodeID = TEXT("End");
	End.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes = {CommissionNode, End};
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);
	TArray<FText> CampaignErrors;
	if (!Campaign->ValidateDefinition(CampaignErrors))
	{
		TArray<FString> Messages;
		for (const FText& CampaignError : CampaignErrors)
		{
			Messages.Add(CampaignError.ToString());
		}
		Test->AddError(TEXT("Invalid commission interlock fixture: ")
			+ FString::Join(Messages, TEXT(" | ")));
		return true;
	}

	UStoryActionExecutorComponent* Executor = NewObject<UStoryActionExecutorComponent>(Owner);
	Owner->AddInstanceComponent(Executor);
	Executor->RegisterComponent();
	UNarrativeRuntimeSubsystem* Runtime = PIE.GameInstance->GetSubsystem<UNarrativeRuntimeSubsystem>();
	Test->TestTrue(TEXT("Executor binds"), Executor->StartExecutor(Runtime));
	UDispatchContentSettings* Settings = GetMutableDefault<UDispatchContentSettings>();
	const TSoftClassPtr<UCommissionUIBase> OriginalCommissionWidgetClass = Settings->CommissionWidgetClass;
	Settings->CommissionWidgetClass = UCommissionUIBase::StaticClass();
	FText Error;
	Test->TestTrue(TEXT("Campaign accepts the commission action"), Runtime->StartCampaign(Campaign, Error));
	Settings->CommissionWidgetClass = OriginalCommissionWidgetClass;

	UDialogueUIControllerSubsystem* CommissionUI = PIE.PlayerController->GetLocalPlayer()
		? PIE.PlayerController->GetLocalPlayer()->GetSubsystem<UDialogueUIControllerSubsystem>()
		: nullptr;
	UCommissionSubsystem* Commissions = PIE.GameInstance->GetSubsystem<UCommissionSubsystem>();
	Test->TestTrue(TEXT("Rejected commission leaves inspect mode active"), Player->IsInspecting());
	Test->TestFalse(TEXT("Inspect mode cannot overlap NPC dialogue input mode"),
		Player->IsInNPCDialogueMode());
	Test->TestNull(TEXT("Inspect mode prevents commission UI creation"),
		CommissionUI ? CommissionUI->GetCommissionWidget() : nullptr);
	Test->TestFalse(TEXT("Inspect mode prevents commission draft creation"),
		Commissions && Commissions->HasCurrentDraft());

	Executor->StopExecutor();
	Player->ExitInspectMode();
	Runtime->StopCampaign();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FRunCampaignRootStateTreeCommand,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FRunCampaignRootStateTreeCommand::Update()
{
	const FPlayablePIEContext PIE = FindPlayablePIEContext();
	if (PIE.GameInstance == nullptr)
	{
		if (FPlatformTime::Seconds() - StartTime < TimeoutSeconds)
		{
			return false;
		}
		Test->AddError(TEXT("Timed out waiting for a playable PIE context."));
		return true;
	}

	UWorld* World = PIE.GameInstance->GetWorld();
	for (TActorIterator<AStoryDirector> It(World); It; ++It)
	{
		It->StopStoryFlow();
	}

	UStateTree* Root = LoadObject<UStateTree>(
		nullptr, TEXT("/Game/BluePrints/Story/StateTree/ST_DemoStory.ST_DemoStory"));
	UClass* DirectorClass = LoadClass<AStoryDirector>(
		nullptr, TEXT("/Game/BluePrints/Story/BP_StoryDirector.BP_StoryDirector_C"));
	UStoryCampaignDefinition* Campaign = NewObject<UStoryCampaignDefinition>(PIE.GameInstance);
	Campaign->CampaignID = TEXT("CampaignRootPIE");
	Campaign->ContentCatalog = NewObject<UStoryContentCatalog>(Campaign);
	Campaign->RootStateTree = Root;
	UStoryEpisodeDefinition* Episode = NewObject<UStoryEpisodeDefinition>(Campaign);
	Episode->EpisodeID = TEXT("CampaignRootPIE");
	Episode->DayNumber = 1;
	Episode->DefaultEntryID = TEXT("End");
	FNarrativeNodeDefinition End;
	End.NodeID = TEXT("End");
	End.Action.Type = ENarrativeActionType::CompleteEpisode;
	Episode->Nodes.Add(End);
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("Done");
	Exit.bDefault = true;
	Episode->Exits.Add(Exit);
	Campaign->StartingEpisode = Episode;
	Campaign->Episodes.Add(Episode);

	AStoryDirector* Director = DirectorClass
		? World->SpawnActorDeferred<AStoryDirector>(DirectorClass, FTransform::Identity)
		: nullptr;
	Test->TestNotNull(TEXT("Campaign root StateTree asset loads"), Root);
	Test->TestNotNull(TEXT("Project StoryDirector Blueprint class loads"), DirectorClass);
	if (!Test->TestNotNull(TEXT("PIE StoryDirector spawns deferred"), Director) || Root == nullptr)
	{
		return true;
	}
	Director->bStartStoryFlowAutomatically = false;
	Director->Campaign = Campaign;
	UGameplayStatics::FinishSpawningActor(Director, FTransform::Identity);
	Test->TestTrue(TEXT("PIE Director starts the Campaign session"), Director->StartStoryFlow());
	const EStateTreeRunStatus RootStatus = Director->StoryStateTreeComponent->GetStateTreeRunStatus();
	Test->TestTrue(TEXT("PIE Director starts the Campaign root StateTree"),
		RootStatus == EStateTreeRunStatus::Running || RootStatus == EStateTreeRunStatus::Succeeded);
	Director->StopStoryFlow();
	Director->Destroy();
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FEndPIECommand, FAutomationTestBase*, Test);
bool FEndPIECommand::Update()
{
	if (GUnrealEd != nullptr && GUnrealEd->IsPlayingSessionInEditor())
	{
		GUnrealEd->RequestEndPlayMap();
	}
	else
	{
		Test->AddError(TEXT("Writing ownership test could not find its active PIE session for cleanup."));
	}
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_TWO_PARAMETER(
	FWaitForPIEIdleCommand,
	FAutomationTestBase*, Test,
	double, StartTime);
bool FWaitForPIEIdleCommand::Update()
{
	if (IsEditorPlaySessionIdle())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime >= TimeoutSeconds)
	{
		Test->AddError(TEXT("Timed out waiting for PIE cleanup."));
		return true;
	}
	return false;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWritingSessionOwnershipTest,
	"Dispatch.Editor.Narrative.ActionExecutor.WritingSessionOwnership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWritingSessionOwnershipTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FWritingOwnershipContext> Context = MakeShared<FWritingOwnershipContext>();
	AddExpectedError(
		TEXT("InputMode:UIOnly - Attempting to focus Non-Focusable widget"),
		EAutomationExpectedErrorFlags::Contains,
		2);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunWritingOwnershipCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForWritingCancellationCommand(
		Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWritingSubmissionPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.WritingSubmission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWritingSubmissionPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FWritingOwnershipContext> Context = MakeShared<FWritingOwnershipContext>();
	Context->bSubmitWriting = true;
	AddExpectedError(
		TEXT("InputMode:UIOnly - Attempting to focus Non-Focusable widget"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunWritingOwnershipCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForWritingCancellationCommand(
		Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryWritingPresentationRemovalPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.WritingPresentationRemoval",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryWritingPresentationRemovalPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FWritingOwnershipContext> Context = MakeShared<FWritingOwnershipContext>();
	Context->bRemovePresentation = true;
	AddExpectedError(
		TEXT("InputMode:UIOnly - Attempting to focus Non-Focusable widget"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunWritingOwnershipCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForWritingCancellationCommand(
		Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCommissionInspectInterlockTest,
	"Dispatch.Editor.Narrative.ActionExecutor.CommissionInspectInterlock",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCommissionInspectInterlockTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunCommissionInspectInterlockCommand(this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDialogueCompletionPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.DialogueCompletion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDialogueCompletionPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FDialoguePresentationContext> Context = MakeShared<FDialoguePresentationContext>();
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunDialoguePresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForDialogueCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDialogueCancellationPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.DialogueCancellation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDialogueCancellationPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FDialoguePresentationContext> Context = MakeShared<FDialoguePresentationContext>();
	Context->Outcome = EDialoguePresentationOutcome::Cancel;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunDialoguePresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForDialogueCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDialoguePresentationRemovalPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.DialoguePresentationRemoval",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDialoguePresentationRemovalPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FDialoguePresentationContext> Context = MakeShared<FDialoguePresentationContext>();
	Context->Outcome = EDialoguePresentationOutcome::RemovePresentation;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunDialoguePresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForDialogueCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCommissionDispatchPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.CommissionFlow.Dispatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCommissionDispatchPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FCommissionPresentationContext> Context = MakeShared<FCommissionPresentationContext>();
	AddExpectedError(
		TEXT("UStateTreeComponent::ValidateStateTreeReference: The State Tree asset is not set."),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunCommissionPresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForCommissionCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCommissionCancellationPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.CommissionFlow.Cancellation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCommissionCancellationPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FCommissionPresentationContext> Context = MakeShared<FCommissionPresentationContext>();
	Context->Outcome = ECommissionPresentationOutcome::Cancel;
	AddExpectedError(
		TEXT("UStateTreeComponent::ValidateStateTreeReference: The State Tree asset is not set."),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunCommissionPresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForCommissionCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCommissionPresentationRemovalPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.CommissionFlow.PresentationRemoval",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCommissionPresentationRemovalPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FCommissionPresentationContext> Context = MakeShared<FCommissionPresentationContext>();
	Context->Outcome = ECommissionPresentationOutcome::RemovePresentation;
	AddExpectedError(
		TEXT("UStateTreeComponent::ValidateStateTreeReference: The State Tree asset is not set."),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunCommissionPresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForCommissionCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStorySceneRequestActivePIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.SceneRequest.Active",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStorySceneRequestActivePIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FSceneRequestContext> Context = MakeShared<FSceneRequestContext>();
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunSceneRequestCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSceneRequestCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStorySceneRequestFailedPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.SceneRequest.Failed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStorySceneRequestFailedPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FSceneRequestContext> Context = MakeShared<FSceneRequestContext>();
	Context->Outcome = ESceneRequestOutcome::Failed;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunSceneRequestCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSceneRequestCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStorySceneRequestTargetLostPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.SceneRequest.TargetLost",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStorySceneRequestTargetLostPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FSceneRequestContext> Context = MakeShared<FSceneRequestContext>();
	Context->Outcome = ESceneRequestOutcome::TargetLost;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunSceneRequestCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForSceneRequestCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLetterPresentationPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.LetterPresentation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLetterPresentationPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FLetterPresentationContext> Context = MakeShared<FLetterPresentationContext>();
	AddExpectedError(
		TEXT("InputMode:UIOnly - Attempting to focus Non-Focusable widget"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunLetterPresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForLetterCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryLetterCancellationRetentionPIETest,
	"Dispatch.Editor.Narrative.ActionExecutor.LetterCancellationRetention",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryLetterCancellationRetentionPIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	const TSharedRef<FLetterPresentationContext> Context = MakeShared<FLetterPresentationContext>();
	Context->bCompleteReading = false;
	AddExpectedError(
		TEXT("InputMode:UIOnly - Attempting to focus Non-Focusable widget"),
		EAutomationExpectedErrorFlags::Contains,
		1);
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunLetterPresentationCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForLetterCompletionCommand(Context, this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCampaignRootStateTreePIETest,
	"Dispatch.Editor.Story.Flow.CampaignRootStateTree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCampaignRootStateTreePIETest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryActionExecutorPIETests;
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FRunCampaignRootStateTreeCommand(this, FPlatformTime::Seconds()));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPIECommand(this));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitForPIEIdleCommand(this, FPlatformTime::Seconds()));
	return true;
}

#endif

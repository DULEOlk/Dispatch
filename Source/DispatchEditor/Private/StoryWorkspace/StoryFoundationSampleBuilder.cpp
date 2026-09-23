#include "StoryWorkspace/StoryFoundationSampleBuilder.h"

#include "AssetToolsModule.h"
#include "Commission/CommissionDefinition.h"
#include "Factories/DataAssetFactory.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NPC/NPCDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Narrative/StoryEpisodeDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryWorkspaceBootstrap.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogStoryFoundationSampleBuilder, Log, All);
const TCHAR* DefaultSampleRoot = TEXT("/Game/Developers/StoryDataFoundationSample");
const TCHAR* DryRunCommand = TEXT("StoryWorkspace.DryRunFoundationSample");
const TCHAR* DryRunCommandHelpText = TEXT("Validate the development-only Foundation sample destinations and graph without saving assets [owned-marker]");
const TCHAR* ApplyCommand = TEXT("StoryWorkspace.ApplyFoundationSample");
const TCHAR* ApplyCommandHelpText = TEXT("Create the development-only Foundation sample once; refuses every destination collision [owned-marker]");

template <typename AssetType>
AssetType* MakeTransientAsset(const TCHAR* BaseName)
{
	return NewObject<AssetType>(
		GetTransientPackage(),
		MakeUniqueObjectName(GetTransientPackage(), AssetType::StaticClass(), FName(BaseName)),
		RF_Transient);
}

FSoftObjectPath MakeObjectPath(
	const FString& Root,
	const TCHAR* Folder,
	const TCHAR* AssetName)
{
	const FString PackageName = Root / Folder / AssetName;
	return FSoftObjectPath(PackageName + TEXT(".") + AssetName);
}

void AddSpec(
	TArray<FStoryFoundationSampleAssetSpec>& Specs,
	const FString& Root,
	const TCHAR* Folder,
	const TCHAR* AssetName,
	UClass* AssetClass)
{
	Specs.Add({MakeObjectPath(Root, Folder, AssetName), AssetClass});
}

TArray<FStoryFoundationSampleAssetSpec> MakeSpecs(const FString& Root)
{
	TArray<FStoryFoundationSampleAssetSpec> Specs;
	AddSpec(Specs, Root, TEXT("Campaign"), TEXT("DA_Campaign_FoundationSample"), UStoryCampaignDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Catalog"), TEXT("DA_Catalog_FoundationSample"), UStoryContentCatalog::StaticClass());
	AddSpec(Specs, Root, TEXT("Episode"), TEXT("DA_Episode_FoundationSample"), UStoryEpisodeDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Day"), TEXT("DA_Day_FoundationSample"), UDayDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("NPC"), TEXT("DA_NPC_FoundationScout"), UNPCDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("NPC"), TEXT("DA_NPC_FoundationDiplomat"), UNPCDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Commission"), TEXT("DA_Commission_FoundationSample"), UCommissionDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Clue"), TEXT("DA_Clue_FoundationTrail"), UClueDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Clue"), TEXT("DA_Clue_FoundationSeal"), UClueDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Inference"), TEXT("DA_Inference_FoundationRoute"), UInferenceDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Dialogue"), TEXT("DA_Dialogue_FoundationDefaultReport"), UDialogueDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Dialogue"), TEXT("DA_Dialogue_FoundationPreparedReport"), UDialogueDefinition::StaticClass());
	AddSpec(Specs, Root, TEXT("Letter"), TEXT("DA_Letter_FoundationRequest"), ULetterDefinition::StaticClass());
	return Specs;
}

UDialogueDefinition* MakeResultDialogue(
	const TCHAR* ObjectName,
	const FName DialogueID,
	const TCHAR* ReportText)
{
	UDialogueDefinition* Dialogue = MakeTransientAsset<UDialogueDefinition>(ObjectName);
	Dialogue->DialogueID = DialogueID;
	Dialogue->StartNodeID = TEXT("Report");

	FDialogueNodeDefinition Report;
	Report.NodeID = TEXT("Report");
	Report.Node.NodeType = EDialogueNodeType::LineNode;
	Report.Node.SpeakerName = FText::FromString(TEXT("[Replaceable Sample NPC]"));
	Report.Node.LineText = FText::FromString(ReportText);
	Report.Node.NextNodeID = TEXT("Exit");
	Dialogue->Nodes.Add(Report);

	FDialogueNodeDefinition Exit;
	Exit.NodeID = TEXT("Exit");
	Exit.Node.NodeType = EDialogueNodeType::ExitNode;
	Dialogue->Nodes.Add(Exit);
	return Dialogue;
}

FCommissionBranchRule MakeOutcomeBranch(
	const FName OutcomeID,
	const ECommissionResultGrade Grade,
	const TCHAR* Title,
	const TCHAR* Summary,
	UDialogueDefinition* Dialogue)
{
	FCommissionBranchRule Branch;
	Branch.OutcomeID = OutcomeID;
	Branch.Outcome.OutcomeID = OutcomeID;
	Branch.Outcome.ResultGrade = Grade;
	Branch.Outcome.ResultTitle = FText::FromString(Title);
	Branch.Outcome.ResultSummary = FText::FromString(Summary);
	Branch.Outcome.ReturnDialogueReference = Dialogue;
	return Branch;
}

FDailyWritingSection MakeWritingSection(
	const TCHAR* SectionID,
	const TCHAR* Heading,
	const TCHAR* DefaultID,
	const TCHAR* DefaultText)
{
	FDailyWritingSection Section;
	Section.SectionID = FName(SectionID);
	Section.Heading = FText::FromString(Heading);
	FDailyWritingOption Default;
	Default.OptionID = FName(DefaultID);
	Default.Text = FText::FromString(DefaultText);
	Default.bDefaultOption = true;
	Default.CredibilityGrade = EWritingCredibilityGrade::Doubtful;
	Section.Options.Add(Default);
	return Section;
}

void CreateTransientGraph(FStoryFoundationSampleGraph& Graph)
{
	Graph.Campaign = MakeTransientAsset<UStoryCampaignDefinition>(TEXT("DA_Campaign_FoundationSample_Transient"));
	Graph.Catalog = MakeTransientAsset<UStoryContentCatalog>(TEXT("DA_Catalog_FoundationSample_Transient"));
	Graph.Episode = MakeTransientAsset<UStoryEpisodeDefinition>(TEXT("DA_Episode_FoundationSample_Transient"));
	Graph.Day = MakeTransientAsset<UDayDefinition>(TEXT("DA_Day_FoundationSample_Transient"));
	Graph.NPCs = {
		MakeTransientAsset<UNPCDefinition>(TEXT("DA_NPC_FoundationScout_Transient")),
		MakeTransientAsset<UNPCDefinition>(TEXT("DA_NPC_FoundationDiplomat_Transient"))};
	Graph.Commission = MakeTransientAsset<UCommissionDefinition>(TEXT("DA_Commission_FoundationSample_Transient"));
	Graph.Clues = {
		MakeTransientAsset<UClueDefinition>(TEXT("DA_Clue_FoundationTrail_Transient")),
		MakeTransientAsset<UClueDefinition>(TEXT("DA_Clue_FoundationSeal_Transient"))};
	Graph.Inference = MakeTransientAsset<UInferenceDefinition>(TEXT("DA_Inference_FoundationRoute_Transient"));
	Graph.ResultDialogues = {
		MakeResultDialogue(TEXT("DA_Dialogue_FoundationDefaultReport_Transient"),
			TEXT("Dialogue.Foundation.DefaultReport"), TEXT("[Replaceable] The search returned with incomplete information.")),
		MakeResultDialogue(TEXT("DA_Dialogue_FoundationPreparedReport_Transient"),
			TEXT("Dialogue.Foundation.PreparedReport"), TEXT("[Replaceable] The connected clues revealed a safer route."))};
	Graph.Letter = MakeTransientAsset<ULetterDefinition>(TEXT("DA_Letter_FoundationRequest_Transient"));
}

void PopulateGraph(FStoryFoundationSampleGraph& Graph)
{
	check(Graph.Campaign && Graph.Catalog && Graph.Episode && Graph.Day);
	check(Graph.NPCs.Num() == 2 && Graph.Commission && Graph.Clues.Num() == 2);
	check(Graph.Inference && Graph.ResultDialogues.Num() == 2 && Graph.Letter);

	// Apply may provide blank persistent assets rather than the transient dialogue fixtures.
	for (int32 Index = 0; Index < Graph.ResultDialogues.Num(); ++Index)
	{
		UDialogueDefinition* Dialogue = Graph.ResultDialogues[Index];
		Dialogue->DialogueID = Index == 0
			? FName(TEXT("Dialogue.Foundation.DefaultReport"))
			: FName(TEXT("Dialogue.Foundation.PreparedReport"));
		Dialogue->StartNodeID = TEXT("Report");
		Dialogue->Nodes.Reset();
		FDialogueNodeDefinition Report;
		Report.NodeID = TEXT("Report");
		Report.Node.NodeType = EDialogueNodeType::LineNode;
		Report.Node.SpeakerName = FText::FromString(TEXT("[Replaceable Sample NPC]"));
		Report.Node.LineText = FText::FromString(Index == 0
			? TEXT("[Replaceable] The search returned with incomplete information.")
			: TEXT("[Replaceable] The connected clues revealed a safer route."));
		Report.Node.NextNodeID = TEXT("Exit");
		Dialogue->Nodes.Add(Report);
		FDialogueNodeDefinition DialogueExit;
		DialogueExit.NodeID = TEXT("Exit");
		DialogueExit.Node.NodeType = EDialogueNodeType::ExitNode;
		Dialogue->Nodes.Add(DialogueExit);
	}

	Graph.NPCs[0]->NPCID = TEXT("NPC.Foundation.Scout");
	Graph.NPCs[0]->DisplayName = FText::FromString(TEXT("[Replaceable] Scout"));
	Graph.NPCs[0]->Profession = FText::FromString(TEXT("[Replaceable] Tracker"));
	Graph.NPCs[0]->Description = FText::FromString(TEXT("[Replaceable] Strong at reading terrain; direct under pressure."));
	Graph.NPCs[0]->InitialTrustLevel = ENPCTrustLevel::Friendly;
	Graph.NPCs[1]->NPCID = TEXT("NPC.Foundation.Diplomat");
	Graph.NPCs[1]->DisplayName = FText::FromString(TEXT("[Replaceable] Diplomat"));
	Graph.NPCs[1]->Profession = FText::FromString(TEXT("[Replaceable] Local liaison"));
	Graph.NPCs[1]->Description = FText::FromString(TEXT("[Replaceable] Less experienced outdoors; trusted by local witnesses."));
	Graph.NPCs[1]->InitialTrustLevel = ENPCTrustLevel::Neutral;

	Graph.Clues[0]->ClueID = TEXT("Clue.Foundation.Trail");
	Graph.Clues[0]->Title = FText::FromString(TEXT("[Replaceable] Broken Trail Marker"));
	Graph.Clues[0]->Description = FText::FromString(TEXT("[Replaceable] The marker points away from the obvious road."));
	Graph.Clues[0]->SubjectID = TEXT("Subject.Foundation.Route");
	Graph.Clues[0]->CategoryID = TEXT("Category.Foundation.FieldNote");
	Graph.Clues[1]->ClueID = TEXT("Clue.Foundation.Seal");
	Graph.Clues[1]->Title = FText::FromString(TEXT("[Replaceable] Wax Seal Fragment"));
	Graph.Clues[1]->Description = FText::FromString(TEXT("[Replaceable] The fragment matches a supply cache notice."));
	Graph.Clues[1]->SubjectID = TEXT("Subject.Foundation.Route");
	Graph.Clues[1]->CategoryID = TEXT("Category.Foundation.Document");

	Graph.Inference->InferenceID = TEXT("Inference.Foundation.Route");
	Graph.Inference->Title = FText::FromString(TEXT("[Replaceable] Hidden Supply Route"));
	Graph.Inference->MarginNote = FText::FromString(TEXT("[Replaceable] The two signs refer to the same detour."));
	Graph.Inference->InferenceText = FText::FromString(TEXT("[Replaceable] A prepared team can avoid the exposed road."));
	Graph.Inference->InvestigationDirection = FText::FromString(TEXT("[Replaceable] Tell the dispatched NPC about the detour."));
	Graph.Inference->RequiredClues = {Graph.Clues[0], Graph.Clues[1]};

	Graph.Letter->LetterID = TEXT("Letter.Foundation.Request");
	Graph.Letter->Title = FText::FromString(TEXT("[Replaceable] Request from the Outpost"));
	Graph.Letter->Sender = FText::FromString(TEXT("[Replaceable] Outpost Keeper"));
	Graph.Letter->InventorySummary = FText::FromString(TEXT("[Replaceable] A request that introduces the sample commission."));
	FLetterContentSegment LetterSegment;
	LetterSegment.Text = FText::FromString(TEXT("[Replaceable] Supplies vanished between the marker and the old road."));
	LetterSegment.bIsClue = true;
	LetterSegment.Clue = Graph.Clues[0];
	LetterSegment.WritingText = FText::FromString(TEXT("[Replaceable] The request mentioned a damaged marker."));
	LetterSegment.WritingSectionID = TEXT("Writing.Foundation.Facts");
	Graph.Letter->ContentSegments.Add(LetterSegment);

	Graph.Commission->CommissionID = TEXT("Commission.Foundation.Sample");
	Graph.Commission->Presentation.Title = FText::FromString(TEXT("[Replaceable] Missing Outpost Supplies"));
	Graph.Commission->Presentation.Summary = FText::FromString(TEXT("[Replaceable] Send someone to trace a missing delivery."));
	Graph.Commission->Presentation.Description = FText::FromString(TEXT("[Replaceable] This development-only commission demonstrates default and informed outcomes."));
	Graph.Commission->Presentation.Meta = FText::FromString(TEXT("DEVELOPMENT SAMPLE — REPLACE ALL PROSE"));
	Graph.Commission->Presentation.Location = FText::FromString(TEXT("[Replaceable] North Road"));
	Graph.Commission->SpecialRequirements = FText::FromString(TEXT("[Replaceable] The dispatch is legal without investigation; information changes the result."));
	Graph.Commission->ExecutionDays = 1;
	Graph.Commission->EarliestDispatchDay = 1;
	Graph.Commission->AllowedPreparationTypes = {ECommissionPreparationType::Clue};
	Graph.Commission->DefaultOutcomeID = TEXT("Outcome.Foundation.Default");
	Graph.Commission->DefaultPreviewReactionText = FText::FromString(TEXT("[Replaceable] I can leave now, but I may miss something."));

	FCommissionBranchRule Default = MakeOutcomeBranch(
		Graph.Commission->DefaultOutcomeID,
		ECommissionResultGrade::Partial,
		TEXT("[Replaceable] Partial recovery"),
		TEXT("[Replaceable] Some supplies return, but the route remains unclear."),
		Graph.ResultDialogues[0]);
	Default.Outcome.ResultLetterReference = Graph.Letter;
	Graph.Commission->Branches.Add(Default);

	FCommissionBranchRule Prepared = MakeOutcomeBranch(
		TEXT("Outcome.Foundation.Prepared"),
		ECommissionResultGrade::Excellent,
		TEXT("[Replaceable] Safe route confirmed"),
		TEXT("[Replaceable] The inference and preparation reveal the hidden cache."),
		Graph.ResultDialogues[1]);
	Prepared.Priority = 100;
	Prepared.PreviewReactionText = FText::FromString(TEXT("[Replaceable] With this route, I know where to look."));
	Prepared.Conditions.RequiredClueIDs = {Graph.Clues[0]->ClueID, Graph.Clues[1]->ClueID};
	Prepared.Conditions.RequiredLeadIDs = {Graph.Inference->InferenceID};
	FCommissionPreparationRef RequiredInference;
	RequiredInference.Type = ECommissionPreparationType::Clue;
	RequiredInference.ContentID = Graph.Inference->InferenceID;
	Prepared.Conditions.RequiredPreparations.Add(RequiredInference);
	Prepared.Outcome.GrantedClues.Add(Graph.Clues[1]);
	FCommissionNamedResult PreparedResult;
	PreparedResult.Key = TEXT("Foundation.SampleRoute");
	PreparedResult.Value = TEXT("Prepared");
	Prepared.Outcome.NamedResults.Add(PreparedResult);
	Graph.Commission->Branches.Add(Prepared);

	FCommissionBranchRule Diplomat = MakeOutcomeBranch(
		TEXT("Outcome.Foundation.Diplomat"),
		ECommissionResultGrade::Success,
		TEXT("[Replaceable] Witness cooperation"),
		TEXT("[Replaceable] Local trust produces a different account."),
		Graph.ResultDialogues[1]);
	Diplomat.Priority = 50;
	Diplomat.Conditions.AllowedNPCIDs.Add(Graph.NPCs[1]->NPCID);
	Diplomat.PreviewReactionText = FText::FromString(TEXT("[Replaceable] They may speak to me even without the full route."));
	Graph.Commission->Branches.Add(Diplomat);

	FCommissionLeadDefinition Lead;
	Lead.LeadID = Graph.Inference->InferenceID;
	Lead.FirstClueID = Graph.Clues[0]->ClueID;
	Lead.SecondClueID = Graph.Clues[1]->ClueID;
	Lead.MarginNote = Graph.Inference->MarginNote;
	Lead.InvestigationText = Graph.Inference->InvestigationDirection;
	Graph.Commission->Leads.Add(Lead);

	Graph.Day->DayNumber = 1;
	Graph.Day->DayTitle = FText::FromString(TEXT("[Replaceable] Foundation Sample Day"));
	Graph.Day->NotebookLocation = FText::FromString(TEXT("[Replaceable] North Road"));
	Graph.Day->NotebookMarginNote = FText::FromString(TEXT("DEVELOPMENT SAMPLE — replace text, images, and references."));
	Graph.Day->NotebookCommissionReferences.Add(Graph.Commission);
	Graph.Day->bAllowLegacyDayWithoutWriting = false;
	Graph.Day->DailyWriting.Sections.Add(MakeWritingSection(
		TEXT("Writing.Foundation.Facts"), TEXT("[Replaceable] What happened?"),
		TEXT("Writing.Foundation.Facts.Default"), TEXT("[Replaceable] The facts remain incomplete.")));
	Graph.Day->DailyWriting.Sections.Add(MakeWritingSection(
		TEXT("Writing.Foundation.Judgment"), TEXT("[Replaceable] What do I believe?"),
		TEXT("Writing.Foundation.Judgment.Default"), TEXT("[Replaceable] I cannot decide yet.")));
	Graph.Day->DailyWriting.Sections.Add(MakeWritingSection(
		TEXT("Writing.Foundation.Record"), TEXT("[Replaceable] What will I record?"),
		TEXT("Writing.Foundation.Record.Default"), TEXT("[Replaceable] I will record only the dispatch.")));

	FDailyWritingOption PreparedWriting;
	PreparedWriting.OptionID = TEXT("Writing.Foundation.Facts.Prepared");
	PreparedWriting.Text = FText::FromString(TEXT("[Replaceable] The linked clues exposed the hidden route."));
	PreparedWriting.Conditions.RequiredCommissionOutcomes.Add(
		{Graph.Commission->CommissionID, Prepared.OutcomeID});
	PreparedWriting.CredibilityGrade = EWritingCredibilityGrade::Strong;
	PreparedWriting.HiddenStance = EWritingStance::Truthful;
	Graph.Day->DailyWriting.Sections[0].Options.Add(PreparedWriting);

	FDailyWritingOption ClueWriting;
	ClueWriting.OptionID = TEXT("Writing.Foundation.Judgment.Clue");
	ClueWriting.Text = FText::FromString(TEXT("[Replaceable] The marker and seal probably describe one detour."));
	ClueWriting.Conditions.RequiredClues = {Graph.Clues[0], Graph.Clues[1]};
	ClueWriting.CredibilityGrade = EWritingCredibilityGrade::Plausible;
	ClueWriting.HiddenStance = EWritingStance::Cautious;
	Graph.Day->DailyWriting.Sections[1].Options.Add(ClueWriting);

	FDailyWritingOption InferenceWriting;
	InferenceWriting.OptionID = TEXT("Writing.Foundation.Record.Inference");
	InferenceWriting.Text = FText::FromString(TEXT("[Replaceable] I will preserve the inferred route for tomorrow."));
	InferenceWriting.Conditions.RequiredLeads.Add(
		{Graph.Commission->CommissionID, Graph.Inference->InferenceID});
	InferenceWriting.CredibilityGrade = EWritingCredibilityGrade::Plausible;
	InferenceWriting.HiddenStance = EWritingStance::Official;
	Graph.Day->DailyWriting.Sections[2].Options.Add(InferenceWriting);

	Graph.Catalog->Letters.Add(Graph.Letter);
	Graph.Catalog->Dialogues.Append(Graph.ResultDialogues);
	Graph.Catalog->NPCs.Append(Graph.NPCs);
	Graph.Catalog->Clues.Append(Graph.Clues);
	Graph.Catalog->Inferences.Add(Graph.Inference);
	Graph.Catalog->Commissions.Add(Graph.Commission);
	Graph.Catalog->Days.Add(Graph.Day);

	Graph.Episode->EpisodeID = TEXT("Episode.Foundation.Sample");
	Graph.Episode->DayNumber = 1;
	Graph.Episode->DefaultEntryID = TEXT("Dispatch");
	FNarrativeNodeDefinition DispatchNode;
	DispatchNode.NodeID = TEXT("Dispatch");
	DispatchNode.DisplayName = FText::FromString(TEXT("[Replaceable] Open sample dispatch"));
	DispatchNode.Action.Type = ENarrativeActionType::OpenCommission;
	DispatchNode.Action.ContentAsset = Graph.Commission;
	DispatchNode.Action.TargetAsset = Graph.NPCs[0];
	FNarrativeTransitionDefinition Continue;
	Continue.TransitionID = TEXT("AfterDispatch");
	Continue.NextNodeID = TEXT("Complete");
	Continue.bDefault = true;
	DispatchNode.Transitions.Add(Continue);
	Graph.Episode->Nodes.Add(DispatchNode);
	FNarrativeNodeDefinition CompleteNode;
	CompleteNode.NodeID = TEXT("Complete");
	CompleteNode.DisplayName = FText::FromString(TEXT("[Replaceable] Complete sample episode"));
	CompleteNode.Action.Type = ENarrativeActionType::CompleteEpisode;
	CompleteNode.Action.ContextID = TEXT("SampleComplete");
	Graph.Episode->Nodes.Add(CompleteNode);
	FNarrativeEpisodeExitDefinition Exit;
	Exit.ExitID = TEXT("SampleComplete");
	Exit.bDefault = true;
	Graph.Episode->Exits.Add(Exit);

	Graph.Campaign->CampaignID = TEXT("Campaign.Foundation.Sample");
	Graph.Campaign->MaxDays = 1;
	Graph.Campaign->ContentCatalog = Graph.Catalog;
	Graph.Campaign->StartingEpisode = Graph.Episode;
	Graph.Campaign->Episodes.Add(Graph.Episode);
}

bool DefaultDestinationExists(const FSoftObjectPath& ObjectPath)
{
	return FPackageName::DoesPackageExist(ObjectPath.GetLongPackageName())
		|| FindPackage(nullptr, *ObjectPath.GetLongPackageName()) != nullptr
		|| StaticFindObject(UObject::StaticClass(), nullptr, *ObjectPath.ToString()) != nullptr;
}

UObject* DefaultCreateAsset(const FStoryFoundationSampleAssetSpec& Spec, FText& OutError)
{
	UDataAssetFactory* Factory = NewObject<UDataAssetFactory>();
	Factory->DataAssetClass = Spec.AssetClass;
	UObject* Asset = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"))
		.Get()
		.CreateAsset(
			Spec.ObjectPath.GetAssetName(),
			FPackageName::GetLongPackagePath(Spec.ObjectPath.GetLongPackageName()),
			Spec.AssetClass,
			Factory);
	if (Asset == nullptr || !Asset->IsA(Spec.AssetClass))
	{
		OutError = FText::FromString(FString::Printf(
			TEXT("Could not create Foundation sample asset %s as %s."),
			*Spec.ObjectPath.ToString(),
			*GetNameSafe(Spec.AssetClass)));
		return nullptr;
	}
	return Asset;
}

bool DefaultSaveAsset(UObject* Asset, FText& OutError)
{
	if (Asset == nullptr || Asset->GetPackage() == nullptr)
	{
		OutError = FText::FromString(TEXT("Cannot save a missing Foundation sample asset."));
		return false;
	}
	const FString Filename = FPackageName::LongPackageNameToFilename(
		Asset->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	const FSavePackageResultStruct SaveResult = UPackage::Save(
		Asset->GetPackage(), Asset, *Filename, SaveArgs);
	if (!IsSuccessful(SaveResult.Result))
	{
		OutError = FText::FromString(FString::Printf(
			TEXT("Could not save Foundation sample package %s."),
			*Asset->GetPackage()->GetName()));
		return false;
	}
	return true;
}

bool DefaultRollbackCreatedAsset(UObject* Asset, const bool bWasSaved, FText& OutError)
{
	if (Asset == nullptr)
	{
		return true;
	}
	const FString Filename = Asset->GetPackage() != nullptr
		? FPackageName::LongPackageNameToFilename(
			Asset->GetPackage()->GetName(), FPackageName::GetAssetPackageExtension())
		: FString();
	FStoryWorkspaceBootstrap::CleanupCreatedAssetForTesting(Asset, bWasSaved);
	if (bWasSaved && !Filename.IsEmpty() && FPaths::FileExists(Filename))
	{
		OutError = FText::FromString(FString::Printf(
			TEXT("Could not roll back exact Foundation sample package %s."), *Filename));
		return false;
	}
	return true;
}

bool AssignCreatedGraph(
	const TArray<UObject*>& Created,
	FStoryFoundationSampleGraph& Graph,
	FText& OutError)
{
	if (Created.Num() != 13)
	{
		OutError = FText::FromString(TEXT("Foundation sample apply did not create all thirteen planned assets."));
		return false;
	}
	Graph.Campaign = Cast<UStoryCampaignDefinition>(Created[0]);
	Graph.Catalog = Cast<UStoryContentCatalog>(Created[1]);
	Graph.Episode = Cast<UStoryEpisodeDefinition>(Created[2]);
	Graph.Day = Cast<UDayDefinition>(Created[3]);
	Graph.NPCs = {Cast<UNPCDefinition>(Created[4]), Cast<UNPCDefinition>(Created[5])};
	Graph.Commission = Cast<UCommissionDefinition>(Created[6]);
	Graph.Clues = {Cast<UClueDefinition>(Created[7]), Cast<UClueDefinition>(Created[8])};
	Graph.Inference = Cast<UInferenceDefinition>(Created[9]);
	Graph.ResultDialogues = {Cast<UDialogueDefinition>(Created[10]), Cast<UDialogueDefinition>(Created[11])};
	Graph.Letter = Cast<ULetterDefinition>(Created[12]);
	if (!Graph.Campaign || !Graph.Catalog || !Graph.Episode || !Graph.Day
		|| Graph.NPCs.Contains(nullptr) || !Graph.Commission || Graph.Clues.Contains(nullptr)
		|| !Graph.Inference || Graph.ResultDialogues.Contains(nullptr) || !Graph.Letter)
	{
		OutError = FText::FromString(TEXT("Foundation sample apply created an unexpected asset class."));
		Graph = {};
		return false;
	}
	return true;
}
}

const TCHAR* FStoryFoundationSampleBuilder::DefaultRootPackagePath()
{
	return DefaultSampleRoot;
}

const TCHAR* FStoryFoundationSampleBuilder::DryRunCommandName()
{
	return DryRunCommand;
}

const TCHAR* FStoryFoundationSampleBuilder::DryRunCommandHelp()
{
	return DryRunCommandHelpText;
}

const TCHAR* FStoryFoundationSampleBuilder::ApplyCommandName()
{
	return ApplyCommand;
}

const TCHAR* FStoryFoundationSampleBuilder::ApplyCommandHelp()
{
	return ApplyCommandHelpText;
}

bool FStoryFoundationSampleBuilder::NormalizeDeferredCommand(
	TArray<FString>& InOutCommands,
	const TCHAR* CommandName)
{
	bool bNormalized = false;
	const FString Combined = FString(CommandName) + TEXT(";Quit");
	for (int32 Index = 0; Index < InOutCommands.Num(); ++Index)
	{
		if (InOutCommands[Index].Equals(Combined, ESearchCase::IgnoreCase))
		{
			bNormalized = true;
			InOutCommands[Index] = CommandName;
			InOutCommands.Insert(TEXT("Quit"), Index + 1);
			++Index;
		}
	}
	return bNormalized;
}

FStoryFoundationSampleBuildResult FStoryFoundationSampleBuilder::DryRun(
	const FStoryFoundationSampleBuildOptions& Options)
{
	FStoryFoundationSampleBuildResult Result;
	const FString Root = Options.RootPackagePath.IsEmpty()
		? FString(DefaultSampleRoot)
		: Options.RootPackagePath;
	if (!Root.StartsWith(TEXT("/Game/Developers/"))
		|| !FPackageName::IsValidLongPackageName(Root))
	{
		Result.Error = FText::FromString(FString::Printf(
			TEXT("Foundation sample root '%s' must be a valid /Game/Developers package path."),
			*Root));
		return Result;
	}

	Result.Assets = MakeSpecs(Root);
	const TFunction<bool(const FSoftObjectPath&)> Exists = Options.DestinationExists
		? Options.DestinationExists
		: TFunction<bool(const FSoftObjectPath&)>(DefaultDestinationExists);
	for (const FStoryFoundationSampleAssetSpec& Asset : Result.Assets)
	{
		if (Exists(Asset.ObjectPath))
		{
			Result.Error = FText::FromString(FString::Printf(
				TEXT("Foundation sample destination collision at %s; no asset was created or replaced."),
				*Asset.ObjectPath.ToString()));
			return Result;
		}
	}

	CreateTransientGraph(Result.Graph);
	PopulateGraph(Result.Graph);
	TArray<FText> Errors;
	if (!Result.Graph.Catalog->ValidateDefinition(Errors)
		|| !Result.Graph.Campaign->ValidateDefinition(Errors))
	{
		Result.Error = Errors.IsEmpty()
			? FText::FromString(TEXT("Foundation sample graph validation failed."))
			: Errors[0];
		Result.Graph = {};
		return Result;
	}

	Result.bSuccess = true;
	return Result;
}

FStoryFoundationSampleBuildResult FStoryFoundationSampleBuilder::Apply(
	const FStoryFoundationSampleBuildOptions& Options,
	const FStoryFoundationSampleApplyOperations& InOperations)
{
	const FStoryFoundationSampleBuildResult DryRunResult = DryRun(Options);
	if (!DryRunResult.bSuccess)
	{
		return DryRunResult;
	}

	FStoryFoundationSampleBuildResult Result;
	Result.Assets = DryRunResult.Assets;
	FStoryFoundationSampleApplyOperations Operations = InOperations;
	if (!Operations.CreateAsset) Operations.CreateAsset = DefaultCreateAsset;
	if (!Operations.SaveAsset) Operations.SaveAsset = DefaultSaveAsset;
	if (!Operations.RollbackCreatedAsset) Operations.RollbackCreatedAsset = DefaultRollbackCreatedAsset;

	TArray<UObject*> Created;
	TArray<bool> Saved;
	const auto Rollback = [&]()
	{
		FText FirstRollbackError;
		for (int32 Index = Created.Num() - 1; Index >= 0; --Index)
		{
			FText RollbackError;
			if (!Operations.RollbackCreatedAsset(Created[Index], Saved.IsValidIndex(Index) && Saved[Index], RollbackError)
				&& FirstRollbackError.IsEmpty())
			{
				FirstRollbackError = RollbackError;
			}
		}
		if (!FirstRollbackError.IsEmpty())
		{
			Result.Error = FText::FromString(Result.Error.ToString()
				+ TEXT(" Rollback: ") + FirstRollbackError.ToString());
		}
		Result.Graph = {};
	};

	for (const FStoryFoundationSampleAssetSpec& Spec : Result.Assets)
	{
		FText Error;
		UObject* Asset = Operations.CreateAsset(Spec, Error);
		if (Asset == nullptr || !Asset->IsA(Spec.AssetClass))
		{
			Result.Error = Error.IsEmpty()
				? FText::FromString(FString::Printf(TEXT("Could not create %s."), *Spec.ObjectPath.ToString()))
				: Error;
			Rollback();
			return Result;
		}
		Created.Add(Asset);
		Saved.Add(false);
	}

	if (!AssignCreatedGraph(Created, Result.Graph, Result.Error))
	{
		Rollback();
		return Result;
	}
	PopulateGraph(Result.Graph);
	TArray<FText> ValidationErrors;
	if (!Result.Graph.Catalog->ValidateDefinition(ValidationErrors)
		|| !Result.Graph.Campaign->ValidateDefinition(ValidationErrors))
	{
		Result.Error = ValidationErrors.IsEmpty()
			? FText::FromString(TEXT("Created Foundation sample graph failed validation."))
			: ValidationErrors[0];
		Rollback();
		return Result;
	}

	for (int32 Index = 0; Index < Created.Num(); ++Index)
	{
		FText Error;
		if (!Operations.SaveAsset(Created[Index], Error))
		{
			Result.Error = Error.IsEmpty()
				? FText::FromString(FString::Printf(TEXT("Could not save %s."), *Result.Assets[Index].ObjectPath.ToString()))
				: Error;
			Rollback();
			return Result;
		}
		Saved[Index] = true;
	}

	Result.bSuccess = true;
	return Result;
}

void FStoryFoundationSampleBuilder::ExecuteDryRunCommand()
{
	const FStoryFoundationSampleBuildResult Result = DryRun();
	if (Result.bSuccess)
	{
		UE_LOG(LogStoryFoundationSampleBuilder, Display,
			TEXT("Foundation sample dry run succeeded: Root=%s Assets=%d No packages were saved."),
			DefaultSampleRoot, Result.Assets.Num());
	}
	else
	{
		UE_LOG(LogStoryFoundationSampleBuilder, Error,
			TEXT("Foundation sample dry run failed: %s"), *Result.Error.ToString());
	}
}

void FStoryFoundationSampleBuilder::ExecuteApplyCommand()
{
	const FStoryFoundationSampleBuildResult Result = Apply();
	if (Result.bSuccess)
	{
		UE_LOG(LogStoryFoundationSampleBuilder, Display,
			TEXT("Foundation sample apply succeeded: Root=%s Assets=%d Campaign=%s"),
			DefaultSampleRoot,
			Result.Assets.Num(),
			Result.Graph.Campaign ? *Result.Graph.Campaign->GetPathName() : TEXT("<none>"));
	}
	else
	{
		UE_LOG(LogStoryFoundationSampleBuilder, Error,
			TEXT("Foundation sample apply failed: %s"), *Result.Error.ToString());
	}
}

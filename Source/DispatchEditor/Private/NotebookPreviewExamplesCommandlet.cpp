#include "NotebookPreviewExamplesCommandlet.h"
#include "Commission/CommissionDefinition.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"

int32 UNotebookPreviewExamplesCommandlet::Main(const FString& Params)
{
    // The old hard-coded sample generator is retired. The six saved assets are the source of truth.
    if(FParse::Param(*Params,TEXT("Create")))
        UE_LOG(LogTemp,Warning,TEXT("NotebookExamples: legacy Create is retired; verifying existing authored content without overwriting it."));
    const auto* Settings=GetDefault<UStoryWorkspaceEditorSettings>();
    FStoryNotebookPreviewRequest Request;Request.Quests=Settings->NotebookPreviewQuests;
    Request.NotebookWidgetClass=Settings->NotebookWidgetClass;Request.PreviewMap=Settings->PreviewMap;
    TArray<FText> Errors;TArray<FNotebookCommissionRecord> Records;
    if(!Request.Validate(Errors) || !Request.BuildAssociatedRecords(Records,Errors) || Records.Num()!=6)
    {for(const auto& E:Errors)UE_LOG(LogTemp,Error,TEXT("NotebookExamples: %s"),*E.ToString());return 1;}
    for(const auto& Record:Records)
    {
        const auto* DA=Record.Commission.LoadSynchronous();FString Error;
        if(!DA || !DA->ValidateDefinition(Error)){UE_LOG(LogTemp,Error,TEXT("NotebookExamples: %s"),*Error);return 1;}
        UE_LOG(LogTemp,Display,TEXT("NotebookExamples: %s | %s | stage=%d | awaiting=%d"),*DA->GetPathName(),*DA->GetResolvedPresentation().Title.ToString(),int32(Record.Stage),Record.bAwaitingReport);
    }
    UE_LOG(LogTemp,Display,TEXT("NotebookExamples: verified 6 saved authored definitions; NPC/images may be empty; no writes"));return 0;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StoryWorkspace/StoryCommissionPreviewSession.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "UObject/UnrealType.h"
#include "UObject/StrongObjectPtr.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Components/HorizontalBox.h"
#include "Widget/PreparationSelectionWidgetBase.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Engine.h"
#include "Tests/AutomationEditorCommon.h"
#include "Slate/WidgetRenderer.h"
#include "Input/HittestGrid.h"
#include "Widgets/SVirtualWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "AssetCompilingManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionIndependentAssessmentTest,
    "Dispatch.Editor.StoryWorkspace.CommissionReuse.IndependentAssessment",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCommissionIndependentAssessmentTest::RunTest(const FString&)
{
    FStoryCommissionPreviewAssetEntry Entry;
    auto* Enabled=FindFProperty<FBoolProperty>(Entry.StaticStruct(),TEXT("bPreviewAssessmentEnabled"));
    auto* Rating=FindFProperty<FEnumProperty>(Entry.StaticStruct(),TEXT("PreviewAssessment"));
    if(!TestNotNull(TEXT("Dispatch preview has an independent optional assessment"),Enabled)
        || !TestNotNull(TEXT("Dispatch preview uses the established assessment enum"),Rating))return false;
    Enabled->SetPropertyValue_InContainer(&Entry,true);
    auto* Reaction=FindFProperty<FTextProperty>(Entry.StaticStruct(),TEXT("PreviewReactionText"));
    if(!TestNotNull(TEXT("Preview reaction can be authored independently of source assets"),Reaction))return false;
    Reaction->SetPropertyValue_InContainer(&Entry,FText::FromString(TEXT("独立出发反应样例。")));
    Rating->GetUnderlyingProperty()->SetIntPropertyValue(Rating->ContainerPtrToValuePtr<void>(&Entry),static_cast<int64>(ENPCCommissionAssessment::Unsuitable));
    auto* Commission=NewObject<UCommissionDefinition>();Commission->CommissionID=TEXT("PreviewIndependent");Commission->MaxPreparationSlots=3;
    auto* NPC=NewObject<UNPCDefinition>();NPC->NPCID=TEXT("PreviewIndependentNPC");
    Entry.Commission=Commission;Entry.NPC=NPC;
    TStrongObjectPtr<UStoryCommissionPreviewSession> SessionOwner(NewObject<UStoryCommissionPreviewSession>());
    auto* Session=SessionOwner.Get();FText Error;
    if(!TestTrue(TEXT("Independent preview starts"),Session->Initialize(true,{Entry},Error)))return false;
    auto* Desk=NewObject<UCommissionDispatchUIBase>();
    TestTrue(TEXT("Presentation succeeds"),Session->Present(Session->GetCommissions()[0],Desk));
    const auto Expected=StaticEnum<ENPCCommissionAssessment>()->GetDisplayNameTextByValue(static_cast<int64>(ENPCCommissionAssessment::Unsuitable)).ToString();
    TestEqual(TEXT("Preview supplies chosen assessment without health inference"),Desk->Presentation.NPCBody.ToString(),Expected);
    TestEqual(TEXT("Preview reaction override displayed"),Desk->Presentation.NPCReaction.ToString(),FString(TEXT("独立出发反应样例。")));
    TestTrue(TEXT("Preview reaction never writes source commission"),Commission->DefaultPreviewReactionText.IsEmpty());
    TestTrue(TEXT("Draft initialization preserves independent assessment"),Session->InitializeDraft(Session->GetCommissions()[0],Desk));
    TestEqual(TEXT("Draft retains chosen assessment"),Desk->Presentation.NPCBody.ToString(),Expected);
    TestEqual(TEXT("Draft retains reaction override"),Desk->Presentation.NPCReaction.ToString(),FString(TEXT("独立出发反应样例。")));
    Enabled->SetPropertyValue_InContainer(&Entry,false);
    TestTrue(TEXT("Disabled preview restarts"),Session->Initialize(true,{Entry},Error));
    Session->Present(Session->GetCommissions()[0],Desk);
    TestTrue(TEXT("Disabled override clears previous sample"),Desk->Presentation.NPCBody.IsEmpty());
    Desk->InitializeFromDefinitions(Commission,NPC);
    TestTrue(TEXT("Formal definition mapping never inherits preview assessment"),Desk->Presentation.NPCBody.IsEmpty());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSavedReuseRenderTest,
    "Dispatch.Editor.StoryWorkspace.CommissionReuse.SavedDataRender",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCommissionSavedReuseRenderTest::RunTest(const FString&)
{
    const auto* Settings=GetDefault<UStoryWorkspaceEditorSettings>();
    const auto& Entries=Settings->CommissionPreviewAssets;
    if(!TestEqual(TEXT("Three dispatch choices"),Entries.Num(),3))return false;
    TStrongObjectPtr<UStoryCommissionPreviewSession> SessionOwner(NewObject<UStoryCommissionPreviewSession>());
    auto* Session=SessionOwner.Get();FText Error;
    if(!TestTrue(*Error.ToString(),Session->Initialize(true,Entries,Error)))return false;
    const auto Choices=Session->GetCommissions();
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();auto* Controller=World->SpawnActor<APlayerController>();World->AddController(Controller);
    auto* Player=NewObject<ULocalPlayer>(GEngine);Player->PlayerController=Controller;Controller->Player=Player;
    auto* Selection=CreateWidget<UCommissionSelectionUIBase>(Controller,Settings->CommissionSelectionWidgetClass.LoadSynchronous());
    Selection->CardWidgetClass=Settings->CommissionCardWidgetClass.LoadSynchronous();
    auto* Desk=Cast<UCommissionDispatchUIBase>(CreateWidget<UUserWidget>(Controller,Settings->CommissionDispatchWidgetClass.LoadSynchronous()));
    if(!TestNotNull(TEXT("Real dispatch widget"),Desk)||!TestNotNull(TEXT("Real selection widget"),Selection))return false;
    auto Window=SNew(SVirtualWindow).Size(FVector2D(1920,1080));FSlateApplication::Get().RegisterVirtualWindow(Window);
    FWidgetRenderer Renderer(true);FHittestGrid Grid;const FVector2D Size(1920,1080);auto* Target=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,true);
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Automation/DispatchReuse");IFileManager::Get().MakeDirectory(*Folder,true);
    auto Draw=[&](){FAssetCompilingManager::Get().FinishAllCompilation();for(int32 N=0;N<12;++N)Renderer.DrawWindow(Target,Grid,Window,1.f,Size,.05f);FlushRenderingCommands();};
    auto Capture=[&](const FString& Name){Draw();TArray<FColor> Pixels;Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);TestTrue(TEXT("Rendered configured preview"),FFileHelper::CreateBitmap(*(Folder/(Name+TEXT(".bmp"))),1920,1080,Pixels.GetData()));};
    Window->SetContent(Selection->TakeWidget());TestTrue(TEXT("Cards use the configured session"),Selection->InitializeCommissionSelection(Choices));Capture(TEXT("Selection"));
    auto* Cards=Cast<UHorizontalBox>(Selection->GetWidgetFromName(TEXT("Box_CommissionCards")));
    if(TestNotNull(TEXT("Real card row"),Cards))for(auto* Child:Cards->GetAllChildren())
        if(auto* Card=Cast<UCommissionCardWidgetBase>(Child))
            if(auto* Title=Cast<UTextBlock>(Card->GetWidgetFromName(TEXT("Text_Title"))))
                TestTrue(TEXT("Long card title fits its authored width without wrapping into ornaments"),Title->GetDesiredSize().X<=Title->GetCachedGeometry().GetLocalSize().X+1.f);
    for(int32 I=0;I<3;++I)
    {
        TestEqual(TEXT("Commission reference shared without notebook state"),Entries[I].Commission.ToSoftObjectPath(),Settings->NotebookPreviewQuests[I+3].Commission.ToSoftObjectPath());
        auto* NPC=Entries[I].NPC.LoadSynchronous();
        TestTrue(TEXT("Roland is used for every commission"),NPC && NPC->GetName()==TEXT("DA_NPC_003_RolandGraeve"));
        TestEqual(TEXT("All nine shared items available"),Entries[I].PreviewPreparations.Num(),9);
        for(const auto& Item:Entries[I].PreviewPreparations)
        {
            TestTrue(TEXT("Every item has a name and description"),!Item.DisplayName.IsEmpty()&&!Item.Description.IsEmpty());
            TestNotNull(TEXT("Every supplied icon resolves"),Item.Icon.Get());
        }
        Window->SetContent(Desk->TakeWidget());
        TestTrue(TEXT("Independent draft opens"),Session->InitializeDraft(Choices[I],Desk));
        TestEqual(TEXT("No profession appended to NPC name"),Desk->Presentation.NPCName.ToString(),NPC->DisplayName.ToString());
        TestNotNull(TEXT("Roland portrait resolves"),Desk->Presentation.NPCPortrait.Get());
        TestEqual(TEXT("Body sample is unsuitable"),Desk->Presentation.NPCBody.ToString(),StaticEnum<ENPCCommissionAssessment>()->GetDisplayNameTextByValue(static_cast<int64>(ENPCCommissionAssessment::Unsuitable)).ToString());
        Capture(FString::Printf(TEXT("Dossier_%d"),I+1));
        if(auto* ReactionText=Cast<UTextBlock>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Text_NPCReaction"))))
        {
            TestEqual(TEXT("Configured preview reaction is preserved verbatim"),ReactionText->GetText().ToString(),Entries[I].PreviewReactionText.ToString());
            TestTrue(TEXT("Reaction fits its authored rectangle"),ReactionText->GetDesiredSize().Y<=ReactionText->GetCachedGeometry().GetLocalSize().Y+1.f);
        }
        if(auto* Biography=Cast<UTextBlock>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Text_NPCDescription"))))
        {
            TestEqual(TEXT("Roland biography is preserved in full"),Biography->GetText().ToString(),NPC->Description.ToString());
            TestTrue(TEXT("Full biography fits the existing rectangle"),Biography->GetDesiredSize().Y<=Biography->GetCachedGeometry().GetLocalSize().Y+1.f);
        }
        if(I==0)
        {
            TestTrue(TEXT("Delivery sheet opens independently"),Desk->OpenPreparationPageForSlot(0));Draw();
            auto* Sheet=Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
            if(TestNotNull(TEXT("Real delivery sheet"),Sheet))
            {
                auto* Rows=Cast<UScrollBox>(Sheet->GetWidgetFromName(TEXT("Scroll_Preparations")));
                if(TestNotNull(TEXT("Nine-item scroll container"),Rows))TestEqual(TEXT("All nine rows are built"),Rows->GetChildrenCount(),9);
                for(int32 J=0;J<Entries[I].PreviewPreparations.Num();++J)
                {
                    Sheet->SelectPreparation(J);Draw();
                    auto* Description=Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_DetailDescription")));
                    if(TestNotNull(TEXT("Item details"),Description))TestEqual(TEXT("Selected description comes from preview data"),Description->GetText().ToString(),Entries[I].PreviewPreparations[J].Description.ToString());
                }
                Sheet->SelectPreparation(0);Capture(TEXT("Delivery_First"));
                if(Rows)Rows->ScrollToEnd();Sheet->SelectPreparation(8);Capture(TEXT("Delivery_Last"));
            }
            Desk->ClosePreparationPage();TestTrue(TEXT("A supplied item can fill the preview slot"),Desk->SelectPreparationSlot(0)&&Desk->ChoosePreviewPreparation(0));
        }
    }
    FSlateApplication::Get().UnregisterVirtualWindow(Window);
    return true;
}
#endif

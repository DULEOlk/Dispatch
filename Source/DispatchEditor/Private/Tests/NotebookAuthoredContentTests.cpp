#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/NotebookCommissionData.h"
#include "Widget/PlayerNotebookWidget.h"
#include "NPC/NPCDefinition.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/RelatedObservationRowBase.h"
#include "Widget/ObservationRichTextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Widget/QuestListItemWidget.h"
#include "Commission/CommissionDefinition.h"
#include "StoryWorkspace/StoryUIPreviewRequest.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "UObject/UnrealType.h"
#include "Tests/AutomationEditorCommon.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/CommandLine.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/RichTextBlock.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"
#include "Input/HittestGrid.h"
#include "Widgets/SVirtualWindow.h"
#include "Framework/Application/SlateApplication.h"
#include "AssetCompilingManager.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookReviewedReportTest,"Dispatch.Widget.Notebook.AuthoredContent.ReviewedReport",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookReviewedReportTest::RunTest(const FString&)
{
    auto* DA=NewObject<UCommissionDefinition>();DA->CommissionID=TEXT("ReportBoundary");
    auto& Branch=DA->Branches.AddDefaulted_GetRef();Branch.OutcomeID=TEXT("Known");Branch.Outcome.ResultSummary=FText::FromString(TEXT("已经听取的报告"));
    FNotebookCommissionRecord Record;Record.Commission=DA;Record.Stage=EQuestNotebookStage::Active;Record.bAwaitingReport=true;Record.ReviewedOutcomeID=Branch.OutcomeID;
    FQuestInfo Quest;FCommissionDispatchPresentation Page;
    TestTrue(TEXT("Active read remains valid"),UNotebookCommissionData::ReadRecord(Record,Quest,Page));
    TestTrue(TEXT("Even an explicit result cannot reveal report while awaiting"),Page.ReportText.IsEmpty());
    Record.Stage=EQuestNotebookStage::Completed;
    TestTrue(TEXT("Completed reviewed result read"),UNotebookCommissionData::ReadRecord(Record,Quest,Page));
    TestEqual(TEXT("Report comes from the asset result"),Page.ReportText.ToString(),Branch.Outcome.ResultSummary.ToString());
    Record.ReviewedOutcomeID=TEXT("Missing");TestFalse(TEXT("Unknown result cannot silently show another report"),UNotebookCommissionData::ReadRecord(Record,Quest,Page));
    TestTrue(TEXT("Failed result read clears old report"),Page.ReportText.IsEmpty());return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookSixSavedContentTest,"Dispatch.Widget.Notebook.AuthoredContent.SixSavedDefinitions",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookSixSavedContentTest::RunTest(const FString&)
{
    const auto* Settings=GetDefault<UStoryWorkspaceEditorSettings>();FStoryNotebookPreviewRequest Request;Request.Quests=Settings->NotebookPreviewQuests;
    TArray<FNotebookCommissionRecord> Records;TArray<FText> Errors;
    if(!TestTrue(TEXT("Saved preview associations build"),Request.BuildAssociatedRecords(Records,Errors)) || !TestEqual(TEXT("Exactly six replacements, no duplicate legacy set"),Records.Num(),6))return false;
    const TCHAR* Titles[]={TEXT("失踪的信使"),TEXT("不能敲响的钟"),TEXT("无心脏的鹿"),TEXT("消失的商队"),TEXT("被墨水涂掉的村庄"),TEXT("修复北路路标")};
    const TCHAR* Requesters[]={TEXT("王都驿务署"),TEXT("北境礼拜堂"),TEXT("东境猎人协会"),TEXT("南境商会"),TEXT("王家测绘署"),TEXT("北路驿站长")};
    const TCHAR* Rewards[]={TEXT("25银币"),TEXT("20银币"),TEXT("18银币"),TEXT("30银币"),TEXT("35银币"),TEXT("6银币")};const int32 Days[]={3,2,2,3,3,1};
    const TCHAR* MainImages[]={TEXT("MissingMessenger"),TEXT("SilentBell"),TEXT("HeartlessDeer"),TEXT("VanishedCaravan"),TEXT("InkedVillage"),TEXT("RoadMarkers")};
    for(int32 I=0;I<Records.Num();++I)
    {
        FQuestInfo Quest;FCommissionDispatchPresentation Page;TestTrue(TEXT("Unified reader uses saved references"),UNotebookCommissionData::ReadRecord(Records[I],Quest,Page));
        TestEqual(TEXT("Approved title"),Quest.QuestTitle.ToString(),FString(Titles[I]));
        TestEqual(TEXT("Approved requester"),Quest.QuestRequester.ToString(),FString(Requesters[I]));
        TestEqual(TEXT("Approved reward text"),Quest.QuestReward.ToString(),FString(Rewards[I]));TestEqual(TEXT("Approved duration"),Page.ExpectedDurationDays,Days[I]);
        TestTrue(TEXT("Old metadata remains empty"),Quest.QuestMeta.IsEmpty());
        TestEqual(TEXT("Saved inset matches the approved commission"),Quest.QuestMapImage.ToSoftObjectPath().GetLongPackageName(),FString::Printf(TEXT("/Game/UI/Notebook/CommissionInsets/T_CommissionInsets_%02d_%s"),I+1,MainImages[I]));
        TestNotNull(TEXT("Saved inset texture resolves"),Quest.QuestMapImage.LoadSynchronous());
        TestEqual(TEXT("Saved card image matches the approved commission"),Quest.QuestListIcon.ToSoftObjectPath().GetLongPackageName(),FString::Printf(TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards_%02d_%s"),I+1,MainImages[I]));
        TestNotNull(TEXT("Saved card texture resolves"),Quest.QuestListIcon.LoadSynchronous());
        TestEqual(TEXT("Saved main image matches the approved commission"),Quest.QuestDetailImage.ToSoftObjectPath().GetLongPackageName(),FString::Printf(TEXT("/Game/UI/Notebook/CommissionMain/T_CommissionMain_%02d_%s"),I+1,MainImages[I]));
        TestTrue(TEXT("Notebook and dossier share the saved main image"),Page.CommissionImage && Page.CommissionImage==Quest.QuestDetailImage.LoadSynchronous());
        const TCHAR* ExpectedExecutorIDs[]={TEXT(""),TEXT(""),TEXT(""),TEXT("NPC_001"),TEXT("NPC_002"),TEXT("NPC_003")};
        if (I < 3)
            TestTrue(TEXT("Pending commission remains unassigned"),Records[I].Executor.IsNull() && Page.NPCName.IsEmpty());
        else
        {
            auto* Executor=Records[I].Executor.LoadSynchronous();
            TestTrue(TEXT("Dispatched commission uses its approved NPC association"),Executor && Executor->NPCID==FName(ExpectedExecutorIDs[I]) && !Page.NPCName.IsEmpty());
            TestNotNull(TEXT("Associated NPC portrait resolves"),Executor ? Executor->Portrait.LoadSynchronous() : nullptr);
            const ENPCMoodState ExpectedMoods[]={ENPCMoodState::Alert,ENPCMoodState::Calm,ENPCMoodState::Alert};
            TestEqual(TEXT("Associated NPC initial mood is authored"),Executor->InitialMoodState,ExpectedMoods[I-3]);
            TestEqual(TEXT("Notebook status reads NPC mood"),Page.NPCState.ToString(),StaticEnum<ENPCMoodState>()->GetDisplayNameTextByValue(static_cast<int64>(ExpectedMoods[I-3])).ToString());
            const TCHAR* PreviewRatings[]={TEXT("足以胜任"),TEXT("恐怕吃力"),TEXT("难以胜任")};
            TestEqual(TEXT("Saved UI samples show all three assessment choices"),Page.NPCBody.ToString(),FString(PreviewRatings[I-3]));
            const TCHAR* ItemNames[3][3]={{TEXT("旧路线抄图"),TEXT("麻绳"),TEXT("伤药")},{TEXT("旧税册摹页"),TEXT("便携墨瓶"),TEXT("边境草图地图")},{TEXT("替换木钉"),TEXT("旧路牌碎片"),TEXT("炭笔方向草记")}};
            if(TestEqual(TEXT("Each assigned sample has three named supplies"),Page.CarriedItems.Num(),3))for(int32 J=0;J<3;++J)
            {
                TestEqual(TEXT("Supply name matches user data"),Page.CarriedItems[J].DisplayName.ToString(),FString(ItemNames[I-3][J]));
                TestTrue(TEXT("Item description remains empty"),Page.CarriedItems[J].Description.IsEmpty());
                TestNotNull(TEXT("User supplied carried illustration resolves"),Page.CarriedItems[J].Icon.Get());
                const TCHAR* Suffixes[]={TEXT("CopiedRouteMap"),TEXT("Rope"),TEXT("HealingSalve"),TEXT("TaxRegisterCopy"),TEXT("PortableInkBottle"),TEXT("BorderSketchMap"),TEXT("ReplacementNails"),TEXT("OldSignFragment"),TEXT("CharcoalDirections")};
                const int32 ImageIndex=(I-3)*3+J;
                if(Page.CarriedItems[J].Icon)TestEqual(TEXT("Each named item uses its corresponding image"),Page.CarriedItems[J].Icon->GetName(),FString::Printf(TEXT("T_CarriedItem_%02d_%s"),ImageIndex+1,Suffixes[ImageIndex]));
            }
            if(I==4)
            {
                if(TestEqual(TEXT("Severin has one observation"),Page.RelatedObservations.Num(),1))
                {
                    TestEqual(TEXT("Severin observation source"),Page.RelatedObservations[0].SourceLine.ToString(),FString(TEXT("第1日 · 边署旧档")));
                    TestEqual(TEXT("Severin observation is a short summary with both findings"),Page.RelatedObservations[0].BodyText.ToString(),FString(TEXT("旧税册地名被墨覆盖，田亩与户数仍可辨。\n塞维林怀疑，有人刻意抹去该村登记名称。")));
                    if(TestNotNull(TEXT("Archived register image resolves"),Page.RelatedObservations[0].Illustration.Get()))
                        TestEqual(TEXT("Severin uses the fourth supplied observation image"),Page.RelatedObservations[0].Illustration->GetName(),FString(TEXT("T_Observation_04_ArchivedRegister")));
                }
            }
        }
        TestFalse(TEXT("Old development disclaimer removed"),Quest.QuestDescription.ToString().Contains(TEXT("开发")));
        if(I==3)TestTrue(TEXT("Caravan is awaiting, not village"),Quest.NotebookStage==EQuestNotebookStage::Active && Quest.bAwaitingReport && Page.ReportText.IsEmpty());
        if(I==4)TestTrue(TEXT("Village is normal Active"),Quest.NotebookStage==EQuestNotebookStage::Active && !Quest.bAwaitingReport);
        if(I==5)TestTrue(TEXT("Completed sample shows the new supplied report"),Quest.NotebookStage==EQuestNotebookStage::Completed && Page.ReportText.ToString().StartsWith(TEXT("路标已重新固定，北路、石桥与旧驿道方向核对无误。")) && Page.ReportText.ToString().EndsWith(TEXT("后续可与旧地图记录一并核查。")) && Page.SpecialRequirements.ToString()==TEXT("暂无特殊要求。"));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNotebookSixContentRenderTest,"Dispatch.Widget.Notebook.AuthoredContent.RenderSavedContent",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FNotebookSixContentRenderTest::RunTest(const FString&)
{
    auto* World=FAutomationEditorCommonUtils::CreateNewMap();auto* Controller=World->SpawnActor<APlayerController>();World->AddController(Controller);
    auto* Player=NewObject<ULocalPlayer>(GEngine);Player->PlayerController=Controller;Controller->Player=Player;
    const auto* Settings=GetDefault<UStoryWorkspaceEditorSettings>();FStoryNotebookPreviewRequest Request;Request.Quests=Settings->NotebookPreviewQuests;
    TArray<FNotebookCommissionRecord> Records;TArray<FText> Errors;if(!Request.BuildAssociatedRecords(Records,Errors))return false;
    const bool bCandidateImages=FParse::Param(FCommandLine::Get(),TEXT("NotebookMainImageCandidates"));
    const bool bCandidateCardImages=FParse::Param(FCommandLine::Get(),TEXT("NotebookCardImageCandidates"));
    const bool bCandidateInsetImages=FParse::Param(FCommandLine::Get(),TEXT("NotebookInsetImageCandidates"));
    TArray<TStrongObjectPtr<UCommissionDefinition>> CandidateDefinitions;
    if(bCandidateImages || bCandidateCardImages || bCandidateInsetImages)
    {
        const TCHAR* Suffixes[]={TEXT("MissingMessenger"),TEXT("SilentBell"),TEXT("HeartlessDeer"),TEXT("VanishedCaravan"),TEXT("InkedVillage"),TEXT("RoadMarkers")};
        if(!TestEqual(TEXT("Candidate image batch contains six records"),Records.Num(),6))return false;
        for(int32 I=0;I<Records.Num();++I)
        {
            const TCHAR* Prefix=bCandidateInsetImages?TEXT("/Game/UI/Notebook/CommissionInsets/T_CommissionInsets"):bCandidateCardImages?TEXT("/Game/UI/Notebook/CommissionCards/T_CommissionCards"):TEXT("/Game/UI/Notebook/CommissionMain/T_CommissionMain");
            auto* Texture=LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("%s_%02d_%s"),Prefix,I+1,Suffixes[I]));
            if(!TestNotNull(TEXT("Imported candidate main image"),Texture))return false;
            auto* Copy=DuplicateObject<UCommissionDefinition>(Records[I].Commission.LoadSynchronous(),GetTransientPackage());
            Copy->ClearFlags(RF_Public|RF_Standalone);Copy->SetFlags(RF_Transient);
            if(bCandidateInsetImages)Copy->Presentation.MapImage=Texture;
            else if(bCandidateCardImages)Copy->Presentation.ListIcon=Texture;
            else Copy->Presentation.DetailImage=Texture;
            CandidateDefinitions.Emplace(Copy);Records[I].Commission=Copy;
        }
    }
    auto* Notebook=CreateWidget<UPlayerNotebookWidget>(Controller,Settings->NotebookWidgetClass.LoadSynchronous());if(!TestNotNull(TEXT("Authored notebook"),Notebook))return false;
    Notebook->bUseRuntimeCommissionRecords=false;
    const FVector2D Resolution(1920,1080);auto Window=SNew(SVirtualWindow).Size(Resolution);Window->SetContent(Notebook->TakeWidget());
    TMap<FName,FVector2D> FixedTitleDecorations;
    for(const TCHAR* Name:{TEXT("Image_24"),TEXT("Image_21")})
        if(auto* W=Notebook->GetWidgetFromName(Name))if(auto* S=Cast<UCanvasPanelSlot>(W->Slot))FixedTitleDecorations.Add(Name,S->GetPosition());
    Notebook->BuildAssociatedQuestRecords(Records);FSlateApplication::Get().RegisterVirtualWindow(Window);
    FAssetCompilingManager::Get().FinishAllCompilation();FWidgetRenderer Renderer(true);FHittestGrid HitGrid;auto* Target=FWidgetRenderer::CreateTargetFor(Resolution,TF_Bilinear,true);
    const FString Folder=FPaths::ProjectSavedDir()/(bCandidateInsetImages?TEXT("Automation/NotebookInsetImageCandidates"):bCandidateCardImages?TEXT("Automation/NotebookCardImageCandidates"):bCandidateImages?TEXT("Automation/NotebookMainImageCandidates"):TEXT("Automation/NotebookSixContent"));IFileManager::Get().MakeDirectory(*Folder,true);
    auto Draw=[&]() {FAssetCompilingManager::Get().FinishAllCompilation();FlushRenderingCommands();for(int32 N=0;N<4;++N)Renderer.DrawWindow(Target,HitGrid,Window,1.f,Resolution,.05f);FlushRenderingCommands();};
    auto Capture=[&](FString Name){Draw();TArray<FColor> Pixels;Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);TestTrue(TEXT("Actual saved-data capture"),FFileHelper::CreateBitmap(*(Folder/(Name+TEXT(".bmp"))),1920,1080,Pixels.GetData()));};
    const TCHAR* Filters[]={TEXT("Button_CommissionPending"),TEXT("Button_CommissionActive"),TEXT("Button_CommissionCompleted")};
    auto* Scroll=CastChecked<UScrollBox>(Notebook->GetWidgetFromName(TEXT("ScrollBox_QuestList")));
    for(int32 Filter=0;Filter<3;++Filter)
    {
        CastChecked<UButton>(Notebook->GetWidgetFromName(Filters[Filter]))->OnClicked.Broadcast();Capture(FString::Printf(TEXT("List_%d"),Filter));
        for(int32 Index=0;Index<Scroll->GetChildrenCount();++Index)
        {
            auto* Row=CastChecked<UQuestListItemWidget>(Scroll->GetChildAt(Index));Notebook->SelectQuestItem(Row);
            const FString ID=Row->GetQuestData().QuestID.ToString();Capture(TEXT("Detail_")+ID);
            if(auto* InsetTexture=Row->GetQuestData().QuestMapImage.LoadSynchronous())
            {
                auto* Inset=CastChecked<UImage>(Notebook->GetWidgetFromName(TEXT("QuestMapImage")));
                const auto Bounds=Inset->GetCachedGeometry().GetLocalSize();const auto Scale=Inset->GetRenderTransform().Scale;
                TestTrue(TEXT("Inset displays its own assigned illustration"),Inset->IsVisible() && Inset->GetBrush().GetResourceObject()==InsetTexture);
                TestTrue(TEXT("Inset keeps its aspect ratio"),FMath::IsNearlyEqual(Bounds.X*Scale.X/(Bounds.Y*Scale.Y),double(InsetTexture->GetSizeX())/InsetTexture->GetSizeY(),.005));
                TestTrue(TEXT("Inset fills the authored area without a second size limit"),FMath::IsNearlyEqual(FMath::Max(Scale.X,Scale.Y),1.0,.001));
                UE_LOG(LogTemp,Display,TEXT("InsetLayout: %s position=%s size=%s"),*ID,*Inset->GetCachedGeometry().GetAbsolutePosition().ToString(),*Inset->GetCachedGeometry().GetAbsoluteSize().ToString());
            }
            if(auto* CardTexture=Row->GetQuestData().QuestListIcon.LoadSynchronous())
            {
                auto* CardImage=CastChecked<UImage>(Row->GetWidgetFromName(TEXT("Image_QuestIcon")));
                const auto Bounds=CardImage->GetCachedGeometry().GetLocalSize();const auto Scale=CardImage->GetRenderTransform().Scale;
                TestTrue(TEXT("Card displays its own assigned illustration"),CardImage->IsVisible() && CardImage->GetBrush().GetResourceObject()==CardTexture);
                TestTrue(TEXT("Card illustration keeps its aspect ratio"),FMath::IsNearlyEqual(Bounds.X*Scale.X/(Bounds.Y*Scale.Y),double(CardTexture->GetSizeX())/CardTexture->GetSizeY(),.005));
            }
            if(auto* Texture=Row->GetQuestData().QuestDetailImage.LoadSynchronous())
            {
                auto* Image=CastChecked<UImage>(Notebook->GetWidgetFromName(TEXT("QuestDetailImage")));
                const auto Bounds=Image->GetCachedGeometry().GetLocalSize();const auto Scale=Image->GetRenderTransform().Scale;
                TestTrue(TEXT("Candidate main image is visible"),Image->IsVisible() && Image->GetBrush().GetResourceObject()==Texture);
                TestTrue(TEXT("Main illustration preserves its original aspect ratio"),FMath::IsNearlyEqual(Bounds.X*Scale.X/(Bounds.Y*Scale.Y),double(Texture->GetSizeX())/Texture->GetSizeY(),.005));
                TestTrue(TEXT("Main illustration remains inside the authored image area"),Scale.X<=1.001 && Scale.Y<=1.001);
            }
            if(auto* Title=Cast<UTextBlock>(Notebook->GetWidgetFromName(TEXT("Text_Title"))))
                TestTrue(TEXT("Selected commission title is centered"),FindFProperty<FByteProperty>(Title->GetClass(),TEXT("Justification"))->GetPropertyValue_InContainer(Title)==ETextJustify::Center);
            if(auto* Title=Cast<UTextBlock>(Notebook->GetWidgetFromName(TEXT("Text_Title"))))
                if(auto* Heading=Cast<UTextBlock>(Notebook->GetWidgetFromName(TEXT("TextBlock_131"))))
                {
                    const auto& TG=Title->GetCachedGeometry(); const auto& HG=Heading->GetCachedGeometry();
                    TestTrue(TEXT("Quest title aligns with upper heading center"),FMath::Abs(TG.LocalToAbsolute(TG.GetLocalSize()*.5).X-HG.LocalToAbsolute(FVector2D(Heading->GetDesiredSize().X*.5,0)).X)<2);
                }
            if(auto* Location=Cast<UTextBlock>(Row->GetWidgetFromName(TEXT("Text_Location"))))
                TestTrue(TEXT("Location fits before the status stamp"),Location->GetDesiredSize().X<=Location->GetCachedGeometry().GetLocalSize().X+1);
            for(const auto& Pair:FixedTitleDecorations)
                if(auto* W=Notebook->GetWidgetFromName(Pair.Key))if(auto* S=Cast<UCanvasPanelSlot>(W->Slot))
                    TestTrue(TEXT("Title decorations retain their authored positions"),S->GetPosition().Equals(Pair.Value,.1f));
            if(auto* Title=Cast<UTextBlock>(Notebook->GetWidgetFromName(TEXT("Text_Title"))))
                TestTrue(TEXT("Title font fits between fixed ornaments"),Title->GetDesiredSize().X<=Title->GetCachedGeometry().GetLocalSize().X+1);
            if(auto* CardTitle=Cast<UTextBlock>(Row->GetWidgetFromName(TEXT("Text_Title"))))
            {
                TestEqual(TEXT("Card title retains the full commission name"),CardTitle->GetText().ToString(),Row->GetQuestData().QuestTitle.ToString());
                TestTrue(TEXT("Card title fits before the status stamp"),CardTitle->GetDesiredSize().X<=CardTitle->GetCachedGeometry().GetLocalSize().X+1);
            }
            auto* Summary=Cast<UTextBlock>(Row->GetWidgetFromName(TEXT("Text_Summary")));
            if(Summary)TestTrue(TEXT("Short summary fits the authored card"),Summary->GetDesiredSize().Y<=Summary->GetCachedGeometry().GetLocalSize().Y+1);
            if(auto* Description=Cast<URichTextBlock>(Notebook->GetWidgetFromName(TEXT("Text_Description"))))
            {
                TArray<FString> Paragraphs; Description->GetText().ToString().ParseIntoArrayLines(Paragraphs,true);
                for(const auto& Paragraph:Paragraphs)TestTrue(TEXT("Each description paragraph starts with two ideographic spaces"),Paragraph.StartsWith(TEXT("　　")));
                if(Description->GetCachedGeometry().GetLocalSize().Y-Description->GetDesiredSize().Y>24)
                    TestTrue(TEXT("Spare space leaves a small gap below the upper divider"),Description->GetRenderTransform().Translation.Y>0 && Description->GetRenderTransform().Translation.Y<=12);
                TestNotNull(TEXT("Fitting retains the authored Chinese font"),Description->GetCurrentDefaultTextStyle().Font.FontObject.Get());
                TestNull(TEXT("Description is a static page, without a scroll viewport"),Cast<UScrollBox>(Description->GetParent()));
                TestTrue(TEXT("Full description fits its authored rectangle"),Description->GetDesiredSize().Y<=Description->GetCachedGeometry().GetLocalSize().Y+1);
                UE_LOG(LogTemp,Display,TEXT("SixContentLayout: %s description desired=%s available=%s"),*ID,*Description->GetDesiredSize().ToString(),*Description->GetCachedGeometry().GetLocalSize().ToString());
            }
            auto* Requirement=Cast<UTextBlock>(Notebook->GetWidgetFromName(TEXT("Text_QuestSpecialRequirements")));
            if(!Requirement)Requirement=Cast<UTextBlock>(Notebook->GetWidgetFromName(TEXT("TextBlock_2")));
            if(TestNotNull(TEXT("Requirement resolves by stable name"),Requirement))
            {
                const auto Expected=Row->GetQuestData().QuestSpecialRequirements;
                TestEqual(TEXT("Real requirements or explicit empty fallback"),Requirement->GetText().ToString(),Expected.IsEmpty()?FString(TEXT("暂无要求")):Expected.ToString());
                TestNull(TEXT("Requirements do not scroll"),Cast<UScrollBox>(Requirement->GetParent()));
            }
            if(Filter>0)
            {
                TestTrue(TEXT("Tag uses associated saved content"),Notebook->OpenQuestDispatchPage(Row));Capture(TEXT("Dossier_")+ID);
                {
                    auto* Desk=CastChecked<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
                    auto* Page=Desk->GetPage(Filter==2?ECommissionDispatchPageMode::Completed:ECommissionDispatchPageMode::InProgress);
                    for(int32 Slot=1;Slot<=3;++Slot)
                    {
                        auto* Name=CastChecked<UTextBlock>(Page->FindPageWidget(FName(*FString::Printf(TEXT("Text_CarriedItemName_%d"),Slot))));
                        auto* Icon=CastChecked<UImage>(Page->FindPageWidget(FName(*FString::Printf(TEXT("Image_CarriedItem_%d"),Slot))));
                        auto* Empty=Page->FindPageWidget(FName(*FString::Printf(TEXT("Image_CarriedEmpty_%d"),Slot)));
                        TestTrue(TEXT("Named supply shows its supplied image and hides empty placeholder"),Name->IsVisible() && !Name->GetText().IsEmpty() && Icon->IsVisible() && Icon->GetBrush().GetResourceObject() && !Empty->IsVisible());
                        TestTrue(TEXT("Supply name fits its authored slot"),Name->GetDesiredSize().X<=Name->GetCachedGeometry().GetLocalSize().X+1.f);
                        auto* Art=Page->FindPageWidget(FName(*FString::Printf(TEXT("Scale_CarriedItem_%d"),Slot)));
                        if(TestNotNull(TEXT("Carried illustration scale region exists"),Art))
                        {
                            const auto& G=Art->GetCachedGeometry();const auto& NG=Name->GetCachedGeometry();
                            const float ArtWidth=G.LocalToAbsolute(FVector2D(G.GetLocalSize().X,0)).X-G.LocalToAbsolute(FVector2D::ZeroVector).X;
                            const float NameWidth=NG.LocalToAbsolute(FVector2D(NG.GetLocalSize().X,0)).X-NG.LocalToAbsolute(FVector2D::ZeroVector).X;
                            TestTrue(TEXT("Item art occupies most of the card width instead of a tiny center icon"),ArtWidth>=NameWidth*.7f);
                        }
                    }
                    if(Filter==2)
                    {
                        for(int32 Slot=1;Slot<=3;++Slot)
                        {
                            auto* Stamp=CastChecked<UWidgetSwitcher>(Page->FindPageWidget(FName(*FString::Printf(TEXT("Switcher_CarriedItemResult_%d"),Slot))));
                            TestTrue(TEXT("All three authored result stamps are visible"),Stamp->IsVisible());
                            TestEqual(TEXT("Used lost returned occupy their corresponding slots"),Stamp->GetActiveWidgetIndex(),Slot-1);
                        }
                        auto* Report=CastChecked<UObservationRichTextBlock>(Page->FindPageWidget(TEXT("Text_ExecutionReport")));
                        TestTrue(TEXT("Full two-paragraph sample report fits the designer's current rectangle"),Report->GetDesiredSize().Y<=Report->GetCachedGeometry().GetLocalSize().Y+1.f);
                        TArray<FString> Paragraphs;Report->GetText().ToString().ParseIntoArrayLines(Paragraphs,true);
                        TestEqual(TEXT("Task result and investigation form two coherent paragraphs"),Paragraphs.Num(),2);
                        if(auto* ReportSlot=Cast<UCanvasPanelSlot>(Report->Slot))UE_LOG(LogTemp,Display,TEXT("AuthoredReportRect: position=%s size=%s"),*ReportSlot->GetPosition().ToString(),*ReportSlot->GetSize().ToString());
                        const int32 LongSize=Report->GetCurrentDefaultTextStyle().Font.Size;
                        FCommissionDispatchPresentation Full;FQuestInfo Ignored;
                        UNotebookCommissionData::ReadRecord(Records[5],Ignored,Full);
                        FCommissionDispatchPresentation Short=Full;Short.ReportText=FText::FromString(TEXT("短报告。"));
                        Page->ApplyPresentation(Short);Draw();
                        TestTrue(TEXT("Short report restores a larger readable font"),Report->GetCurrentDefaultTextStyle().Font.Size>LongSize);
                        Page->ApplyPresentation(Full);Draw();
                        TestEqual(TEXT("Repeated long report uses the same fitted font"),static_cast<int32>(Report->GetCurrentDefaultTextStyle().Font.Size),LongSize);
                        UE_LOG(LogTemp,Display,TEXT("NotebookReportFit: font=%d desired=%s available=%s"),LongSize,*Report->GetDesiredSize().ToString(),*Report->GetCachedGeometry().GetLocalSize().ToString());
                    }
                    if(ID==TEXT("Dev.NotebookPreview.05"))
                    {
                        auto* Entries=CastChecked<UVerticalBox>(Page->FindPageWidget(TEXT("Box_RelatedObservationEntries")));
                        if(TestEqual(TEXT("Severin displays one row"),Entries->GetChildrenCount(),1))
                        {
                            auto* Entry=CastChecked<URelatedObservationRowBase>(Entries->GetChildAt(0));
                            TestTrue(TEXT("A single observation retains its bottom ornament"),Entry->bShowDivider);
                            TestTrue(TEXT("The single-row divider is actually visible"),Entry->GetWidgetFromName(TEXT("Size_Divider"))->IsVisible());
                            auto* Body=CastChecked<UObservationRichTextBlock>(Entry->GetWidgetFromName(TEXT("Text_Body")));
                            TestTrue(TEXT("Severin observation is not clipped"),Body->GetDesiredSize().Y<=Body->GetCachedGeometry().GetLocalSize().Y+1.f);
                        }
                    }
                }
                if(ID==TEXT("Dev.NotebookPreview.04"))
                {
                    auto* Desk=CastChecked<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage")));
                    auto* Page=Desk->GetPage(ECommissionDispatchPageMode::InProgress);
                    auto* Observations=CastChecked<UVerticalBox>(Page->FindPageWidget(TEXT("Box_RelatedObservationEntries")));
                    auto* View=CastChecked<UScrollBox>(Page->FindPageWidget(TEXT("Scroll_RelatedObservations")));
                    if(TestEqual(TEXT("All three authored Vera observations exist"),Observations->GetChildrenCount(),3))
                    {
                        const TCHAR* Sources[]={TEXT("第2日 · 边境驿站"),TEXT("第1日 · 岔路口车辙"),TEXT("第1日 · 村镇传闻")};
                        const TCHAR* Summaries[]={TEXT("商队载粮袋、药材和日用品离站。\n值夜人称多了一名<mark>来历不明的临时护卫</>。"),TEXT("两组车辙中，一组<mark>转向旧采石道</>。\n附近散落麻袋纤维与破裂木箍，似曾临时停靠。"),TEXT("补给村商人称，<mark>护卫把货看得比命紧</>。\n商队是否进村，目击者说法不一。")};
                        for(int32 I=0;I<3;++I)
                        {
                            auto* Entry=CastChecked<URelatedObservationRowBase>(Observations->GetChildAt(I));
                            TestEqual(TEXT("Vera source survives reading and display"),Entry->SourceLine.ToString(),FString(Sources[I]));
                            auto* Body=CastChecked<UObservationRichTextBlock>(Entry->GetWidgetFromName(TEXT("Text_Body")));
                            TestEqual(TEXT("Display preserves complete authored body"),Body->GetText().ToString(),Entry->BodyText.ToString());
                            TestEqual(TEXT("Display uses the compact preview summary"),Body->GetText().ToString(),FString(Summaries[I]));
                            TestEqual(TEXT("Exactly two between-row dividers"),Entry->bShowDivider,I<2);
                            auto* Picture=CastChecked<UImage>(Entry->GetWidgetFromName(TEXT("Image_Illustration")));
                            auto* Source=CastChecked<UTextBlock>(Entry->GetWidgetFromName(TEXT("Text_Source")));
                            TestTrue(TEXT("User supplied observation picture is displayed"),Picture->IsVisible() && Picture->GetBrush().GetResourceObject()==Entry->Illustration);
                            const TCHAR* Images[]={TEXT("T_Observation_01_BorderStation"),TEXT("T_Observation_02_ForkTracks"),TEXT("T_Observation_03_VillageRumors")};
                            if(TestNotNull(TEXT("Vera observation texture resolves"),Entry->Illustration.Get()))TestEqual(TEXT("Vera observation uses corresponding supplied picture"),Entry->Illustration->GetName(),FString(Images[I]));
                            TestTrue(TEXT("Missing image retains the authored left column"),Source->GetCachedGeometry().GetAbsolutePosition().X-Picture->GetCachedGeometry().GetAbsolutePosition().X>80.f);
                            TestTrue(TEXT("Each summary has room for all its lines"),Body->GetDesiredSize().Y<=Body->GetCachedGeometry().GetLocalSize().Y+1.f);
                        }
                        TestTrue(TEXT("Three compact observations fit without scrolling"),View->GetScrollOffsetOfEnd()<.5f);
                        Capture(TEXT("Dossier_VeraObservations_Compact"));
                        auto* Last=CastChecked<URelatedObservationRowBase>(Observations->GetChildAt(2));
                        auto* LastBody=CastChecked<UObservationRichTextBlock>(Last->GetWidgetFromName(TEXT("Text_Body")));
                        const auto& BG=LastBody->GetCachedGeometry();const auto& VG=View->GetCachedGeometry();
                        const float Bottom=BG.LocalToAbsolute(FVector2D(0,BG.GetLocalSize().Y)).Y;
                        const float ViewBottom=VG.LocalToAbsolute(FVector2D(0,VG.GetLocalSize().Y)).Y;
                        TestTrue(TEXT("Third observation is fully visible on the same screen"),Bottom<=ViewBottom+1.f && BG.GetAbsolutePosition().Y>=VG.GetAbsolutePosition().Y-1.f);
                        TestTrue(TEXT("Final summary retains the contradictory witness accounts"),LastBody->GetText().ToString().EndsWith(TEXT("目击者说法不一。")));
                    }
                }
                if(auto* Desk=Cast<UCommissionDispatchUIBase>(Notebook->GetWidgetFromName(TEXT("NotebookCommissionPage"))))
                    for(const TCHAR* Name:{TEXT("Text_CommissionDescription"),TEXT("Text_SpecialRequirements")})
                        if(auto* Copy=Cast<UTextBlock>(Desk->GetWidgetFromName(Name)))
                        {
                            if(FString(Name)==TEXT("Text_CommissionDescription"))
                                TestTrue(TEXT("Dossier paragraphs start with two ideographic spaces"),Copy->GetText().ToString().StartsWith(TEXT("　　")));
                            TestNull(TEXT("Dossier description and requirements do not scroll"),Cast<UScrollBox>(Copy->GetParent()));
                            UE_LOG(LogTemp,Display,TEXT("StaticDossier: %s %s font=%.0f desired=%s available=%s"),*ID,Name,Copy->GetFont().Size,*Copy->GetDesiredSize().ToString(),*Copy->GetCachedGeometry().GetLocalSize().ToString());
                            TestTrue(TEXT("Dossier full copy fits"),Copy->GetDesiredSize().Y<=Copy->GetCachedGeometry().GetLocalSize().Y+1);
                        }
                Notebook->CloseQuestDispatchPage();
            }
        }
    }
    FSlateApplication::Get().UnregisterVirtualWindow(Window);return true;
}
#endif


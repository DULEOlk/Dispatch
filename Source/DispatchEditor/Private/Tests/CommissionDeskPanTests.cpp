#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/CommissionDispatchPageBase.h"
#include "Widget/CommissionSelectionUIBase.h"
#include "Widget/CommissionCardWidgetBase.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/SizeBox.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/Border.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Widgets/SWidget.h"
#include "InputCoreTypes.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/SVirtualWindow.h"
#include "Input/HittestGrid.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/Texture2D.h"
#include "RenderingThread.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/WidgetPath.h"
#include "AssetCompilingManager.h"
#include "CommissionDeskPanCommandlet.h"
#include "Components/CanvasPanelSlot.h"
#include "Widget/PreparationSlotWidgetBase.h"
#include "ImageUtils.h"
#include "Widget/PreparationSelectionWidgetBase.h"

namespace
{
UCommissionDispatchUIBase* MakeDesk()
{
    UClass* Class = LoadClass<UUserWidget>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionDispatch.WBP_CommissionDispatch_C"));
    auto* Desk = Class ? NewObject<UCommissionDispatchUIBase>(GetTransientPackage(), Class) : nullptr;
    if (Desk) Desk->Initialize();
    return Desk;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionLayeredCardsTest,
    "Dispatch.Widget.CommissionSelection.LayeredCards", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionLayeredCardsTest::RunTest(const FString&)
{
    UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
    UClass* CardClass = LoadClass<UCommissionCardWidgetBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
    if (!TestNotNull(TEXT("Authored selection"), SelectionClass)
        || !TestNotNull(TEXT("Authored card"), CardClass)) return false;
    auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
    Selection->CardWidgetClass = CardClass;
    Selection->TakeWidget();
    auto* Background = Cast<UImage>(Selection->GetWidgetFromName(TEXT("Image_0")));
    if (!TestNotNull(TEXT("Desk background layer"), Background)) return false;
    auto* BackgroundTexture = Cast<UTexture2D>(Background->GetBrush().GetResourceObject());
    if (!TestNotNull(TEXT("Grounded board artwork"), BackgroundTexture)) return false;
    TestEqual(TEXT("Selection preserves the user's darker desk-and-board background"), BackgroundTexture->GetPathName(),
        FString(TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_DeskBackground_v1.T_CommissionSelection_DeskBackground_v1")));

    TArray<UCommissionDefinition*> Definitions;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto* Definition = NewObject<UCommissionDefinition>(Selection);
        Definition->CommissionID = FName(*FString::Printf(TEXT("LayeredCard.%d"), Index));
        Definitions.Add(Definition);
    }
    TestTrue(TEXT("Three choices initialize"), Selection->InitializeCommissionSelection(Definitions));
    auto* Row = Cast<UHorizontalBox>(Selection->GetWidgetFromName(TEXT("Box_CommissionCards")));
    if (!TestNotNull(TEXT("Real card row"), Row)) return false;
    TestEqual(TEXT("Three dynamic cards remain"), Row->GetChildrenCount(), 3);
    TSet<const UTexture2D*> Artworks;
    for (int32 Index = 0; Index < Row->GetChildrenCount(); ++Index)
    {
        auto* Card = Cast<UCommissionCardWidgetBase>(Row->GetChildAt(Index));
        if (!TestNotNull(TEXT("Dynamic card"), Card)) continue;
        auto* Paper = Cast<UImage>(Card->GetWidgetFromName(TEXT("Image_CardPaper")));
        if (!TestNotNull(TEXT("Double-layer paper artwork"), Paper)) continue;
        auto* Texture = Cast<UTexture2D>(Paper->GetBrush().GetResourceObject());
        if (TestNotNull(TEXT("Per-card paper texture"), Texture))
        {
            Artworks.Add(Texture);
            TArray64<uint8> SourcePixels;
            const int32 Width = Texture->Source.GetSizeX();
            const int32 Height = Texture->Source.GetSizeY();
            if (TestTrue(TEXT("Paper source pixels are readable"),
                Texture->Source.GetFormat() == TSF_BGRA8
                && Texture->Source.GetMipData(SourcePixels, 0)
                && uint64(SourcePixels.Num()) >= uint64(Width) * Height * sizeof(FColor)))
            {
                const FColor Center = reinterpret_cast<const FColor*>(SourcePixels.GetData())[(Height / 2) * Width + Width / 2];
                bool bVisibleOverlapShadow = false;
                const int32 OverlapY = Height * 45 / 100;
                for (int32 X = Width * 92 / 100; X <= Width * 95 / 100; ++X)
                {
                    const FColor Seam = reinterpret_cast<const FColor*>(SourcePixels.GetData())[OverlapY * Width + X];
                    bVisibleOverlapShadow |= Seam.A >= 150 && int32(Center.R) - int32(Seam.R) >= 40
                        && int32(Center.G) - int32(Seam.G) >= 45;
                }
                TestTrue(TEXT("Paper surface matches the reference's weighted warm-brown tone"),
                    Center.A >= 240 && Center.R <= 215 && Center.G <= 190 && Center.B <= 155);
                TestTrue(TEXT("Exposed backing sheet keeps a visible contact shadow"), bVisibleOverlapShadow);
            }
        }
        TestNotNull(TEXT("Live title remains separate"), Card->GetWidgetFromName(TEXT("Text_Title")));
        TestNotNull(TEXT("Live illustration remains separate"), Card->GetWidgetFromName(TEXT("Image_Commission")));
        TestNotNull(TEXT("Live summary remains separate"), Card->GetWidgetFromName(TEXT("Text_Summary")));
        TestNotNull(TEXT("Selection hit target remains"), Card->GetWidgetFromName(TEXT("Button_Select")));
    }
    TestEqual(TEXT("Three paper silhouettes are distinct"), Artworks.Num(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionPageNavigationVisualTest,
    "Dispatch.Widget.CommissionSelection.PageNavigationVisual", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionPageNavigationVisualTest::RunTest(const FString&)
{
    UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
    if (!TestNotNull(TEXT("Selection page class"), SelectionClass)) return false;
    auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
    Selection->TakeWidget();
    Selection->WidgetTree->ForEachWidget([this](UWidget* Widget)
    {
        if (Widget)
        {
            const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
            AddInfo(FString::Printf(TEXT("Selection widget %s parent %s pos %s size %s anchors %s/%s align %s z %d text %s"),
                *Widget->GetName(), *GetNameSafe(Widget->GetParent()),
                Slot ? *Slot->GetPosition().ToString() : TEXT("-"),
                Slot ? *Slot->GetSize().ToString() : TEXT("-"),
                Slot ? *Slot->GetAnchors().Minimum.ToString() : TEXT("-"),
                Slot ? *Slot->GetAnchors().Maximum.ToString() : TEXT("-"),
                Slot ? *Slot->GetAlignment().ToString() : TEXT("-"), Slot ? Slot->GetZOrder() : -1,
                Cast<UTextBlock>(Widget) ? *Cast<UTextBlock>(Widget)->GetText().ToString() : TEXT("-")));
        }
    });
    TestNotNull(TEXT("Bottom-left return arrow is a separate button"),
        Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection"))));
    TestNotNull(TEXT("Bottom-right dossier arrow is a separate button"),
        Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ViewDossier"))));
    TestNotNull(TEXT("Header ornament remains independent of title text"),
        Cast<UImage>(Selection->GetWidgetFromName(TEXT("Image_1"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionUserOrnamentsTest,
    "Dispatch.Widget.CommissionSelection.UserOrnaments",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionUserOrnamentsTest::RunTest(const FString&)
{
    UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
    if (!TestNotNull(TEXT("Selection page class"), SelectionClass)) return false;
    auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
    Selection->TakeWidget();
    auto* TitleArt = Cast<UImage>(Selection->GetWidgetFromName(TEXT("Image_1")));
    auto* LeftGroup = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection")));
    auto* RightGroup = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ViewDossier")));
    if (!TestNotNull(TEXT("User's full title ornament"), TitleArt)
        || !TestNotNull(TEXT("Left navigation group"), LeftGroup)
        || !TestNotNull(TEXT("Right navigation group"), RightGroup)) return false;
    const auto* TitleSlot = Cast<UCanvasPanelSlot>(TitleArt->Slot);
    if (!TestNotNull(TEXT("Title art canvas slot"), TitleSlot)) return false;
    const float TitleCenterX = TitleSlot->GetAnchors().Minimum.X * 1920.f
        + TitleSlot->GetPosition().X
        + (0.5f - TitleSlot->GetAlignment().X) * TitleSlot->GetSize().X;
    TestTrue(TEXT("Top ornament is centered on the 1920-wide page"),
        FMath::IsNearlyEqual(TitleCenterX, 960.f, 1.f));
    UTexture2D* ButtonAtlas = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/Selection/T_CommissionSelection_WoodButtons_v1.T_CommissionSelection_WoodButtons_v1"));
    if (!TestNotNull(TEXT("User's button master is imported"), ButtonAtlas)) return false;
    for (const UButton* Group : {LeftGroup, RightGroup})
    {
        const FButtonStyle& Style = Group->GetStyle();
        const FSlateBrush* States[] = {&Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled};
        const FBox2f MasterUV = Style.Normal.GetUVRegion();
        TestEqual(TEXT("Normal button uses the first-row master artwork"),
            Style.Normal.GetResourceObject(), static_cast<UObject*>(ButtonAtlas));
        TestEqual(TEXT("Master artwork is drawn as an image"), Style.Normal.DrawAs, ESlateBrushDrawType::Image);
        TestTrue(TEXT("Every state uses only the first row"), MasterUV.Min.Y >= 0.f && MasterUV.Max.Y < .34f);
        for (const FSlateBrush* State : States)
        {
            TestEqual(TEXT("All states use the same master texture"),
                State->GetResourceObject(), static_cast<UObject*>(ButtonAtlas));
            TestTrue(TEXT("All states share exactly the same decoration"), FBox2f(State->GetUVRegion()) == MasterUV);
        }
        TestTrue(TEXT("Hover uses the same artwork tint; brightness is animated at runtime"),
            Style.Hovered.TintColor.GetSpecifiedColor().Equals(Style.Normal.TintColor.GetSpecifiedColor(), .001f));
        TestTrue(TEXT("Disabled is darker than normal"),
            Style.Disabled.TintColor.GetSpecifiedColor().R < Style.Normal.TintColor.GetSpecifiedColor().R);
    }
    const auto* LeftGroupSlot = Cast<UCanvasPanelSlot>(LeftGroup->Slot);
    const auto* RightGroupSlot = Cast<UCanvasPanelSlot>(RightGroup->Slot);
    if (TestNotNull(TEXT("Left navigation bounds"), LeftGroupSlot)
        && TestNotNull(TEXT("Right navigation bounds"), RightGroupSlot))
    {
        TestTrue(TEXT("Both button artworks share a height"),
            FMath::IsNearlyEqual(LeftGroupSlot->GetSize().Y, RightGroupSlot->GetSize().Y, 1.f));
        TestTrue(TEXT("Both complete button bounds remain inside the 1920-wide page"),
            LeftGroupSlot->GetPosition().X >= 0.f
            && RightGroupSlot->GetPosition().X + RightGroupSlot->GetSize().X <= 1920.f);
    }
    TestEqual(TEXT("Hover retains the physical button silhouette"),
        LeftGroup->GetStyle().Hovered.DrawAs, ESlateBrushDrawType::Image);
    TestEqual(TEXT("Pressed retains the physical button silhouette"),
        LeftGroup->GetStyle().Pressed.DrawAs, ESlateBrushDrawType::Image);
    TestEqual(TEXT("Left live label belongs to its button"),
        Selection->GetWidgetFromName(TEXT("Text_ReturnFromSelection"))->GetParent(),
        static_cast<UPanelWidget*>(LeftGroup));
    TestEqual(TEXT("Right live label belongs to its button"),
        Selection->GetWidgetFromName(TEXT("Text_ViewDossier"))->GetParent(),
        static_cast<UPanelWidget*>(RightGroup));
    TestEqual(TEXT("Baked label is not doubled by live text"),
        Selection->GetWidgetFromName(TEXT("Text_ReturnFromSelection"))->GetRenderOpacity(), 0.f);
    TestEqual(TEXT("Right baked label is not doubled by live text"),
        Selection->GetWidgetFromName(TEXT("Text_ViewDossier"))->GetRenderOpacity(), 0.f);
    auto* Definition = NewObject<UCommissionDefinition>(Selection);
    Definition->CommissionID = TEXT("Arrow.UserArt");
    int32 OpenRequests = 0;
    int32 ReturnRequests = 0;
    Selection->OnCommissionSelectedNative.AddLambda([&](UCommissionDefinition*) { ++OpenRequests; });
    Selection->OnSelectionReturnRequestedNative.AddLambda([&]() { ++ReturnRequests; });
    TestTrue(TEXT("One choice initializes"), Selection->InitializeCommissionSelection({Definition}));
    TestFalse(TEXT("Right group is disabled before choosing a card"), RightGroup->GetIsEnabled());
    LeftGroup->OnClicked.Broadcast();
    TestEqual(TEXT("Left group requests return"), ReturnRequests, 1);
    TestTrue(TEXT("Choice can be stored for arrow reentry"), Selection->SelectCommissionByIndex(0));
    TestTrue(TEXT("Right group enables for chosen card"), RightGroup->GetIsEnabled());
    RightGroup->OnClicked.Broadcast();
    TestEqual(TEXT("Right group opens the chosen dossier"), OpenRequests, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionWoodButtonFeedbackTest,
    "Dispatch.Widget.CommissionSelection.WoodButtonFeedback", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionWoodButtonFeedbackTest::RunTest(const FString&)
{
    UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
    if (!TestNotNull(TEXT("Selection class"), SelectionClass)) return false;
    auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
    const TSharedRef<SWidget> SelectionSlate = Selection->TakeWidget();
    auto* Left = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection")));
    auto* Right = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ViewDossier")));
    if (!TestNotNull(TEXT("Return button"), Left) || !TestNotNull(TEXT("Dossier button"), Right)) return false;
    const FBox2f LeftUV(Left->GetStyle().Normal.GetUVRegion());
    const FBox2f RightUV(Right->GetStyle().Normal.GetUVRegion());
    TestTrue(TEXT("Left crop contains all first-row opaque ornament pixels"),
        LeftUV.Min.X * 2172.f <= 72.f && LeftUV.Max.X * 2172.f >= 764.f
        && LeftUV.Min.Y * 724.f <= 42.f && LeftUV.Max.Y * 724.f >= 224.f);
    TestTrue(TEXT("Right crop contains all first-row opaque ornament pixels"),
        RightUV.Min.X * 2172.f <= 834.f && RightUV.Max.X * 2172.f >= 1864.f
        && RightUV.Min.Y * 724.f <= 46.f && RightUV.Max.Y * 724.f >= 224.f);
    auto* Definition = NewObject<UCommissionDefinition>(Selection);
    Definition->CommissionID = TEXT("Button.Feedback");
    TestTrue(TEXT("Commission initializes"), Selection->InitializeCommissionSelection({Definition}));
    TestFalse(TEXT("Dossier button is disabled before a commission is chosen"), Right->GetIsEnabled());
    for (const UButton* Button : {Left, Right})
    {
        const FLinearColor NormalTint = Button->GetStyle().Normal.TintColor.GetSpecifiedColor();
        const FLinearColor HoverTint = Button->GetStyle().Hovered.TintColor.GetSpecifiedColor();
        TestTrue(TEXT("Hover style does not switch to a warmer tint"),
            HoverTint.Equals(NormalTint, .001f));
    }
    const FGeometry Geometry = Selection->GetCachedGeometry();
    auto TickFeedback = [&](float DeltaSeconds)
    {
        SelectionSlate->Tick(Geometry, FPlatformTime::Seconds(), DeltaSeconds);
    };
    Left->OnHovered.Broadcast();
    TestTrue(TEXT("Return button does not jump in size on pointer entry"),
        FMath::IsNearlyEqual(Left->GetRenderTransform().Scale.X, 1.f, .001f));
    TickFeedback(.05f);
    TestTrue(TEXT("Return button preserves the baked label scale during hover"),
        FMath::IsNearlyEqual(Left->GetRenderTransform().Scale.X, 1.f, .001f));
    TickFeedback(.2f);
    TestTrue(TEXT("Return button remains at native scale after hover completes"),
        FMath::IsNearlyEqual(Left->GetRenderTransform().Scale.X, 1.f, .001f));
    const FLinearColor HoverColor = Left->GetBackgroundColor();
    auto* HoverArtwork = Cast<UImage>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection_HoverArtwork")));
    if (!TestNotNull(TEXT("Hover displays the alternate user artwork"), HoverArtwork)) return false;
    auto* ReturnHoverTexture = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/Selection/T_WoodButton_Return_Hover_v2.T_WoodButton_Return_Hover_v2"));
    TestTrue(TEXT("Return hover uses the supplied replacement image"),
        HoverArtwork->GetBrush().GetResourceObject() == ReturnHoverTexture && ReturnHoverTexture);
    const FBox2f HoverUV = HoverArtwork->GetBrush().GetUVRegion();
    TestTrue(TEXT("Return hover crop aligns its painted bounds with the normal button"),
        HoverUV.Min.Equals(FVector2f(0.f, 44.f / 724.f), .0001f)
        && HoverUV.Max.Equals(FVector2f(2110.f / 2172.f, 652.f / 724.f), .0001f));
    TestTrue(TEXT("Highlight fades fully in"), HoverArtwork->GetRenderOpacity() > .99f);
    TestEqual(TEXT("Hover artwork does not intercept clicks"), HoverArtwork->GetVisibility(), ESlateVisibility::HitTestInvisible);
    TestTrue(TEXT("Hover does not brighten the entire wooden base"), HoverColor.Equals(FLinearColor::White, .001f));
    Left->OnUnhovered.Broadcast();
    TestTrue(TEXT("Return button retains highlight until fade out"),
        HoverArtwork->GetRenderOpacity() > .99f);
    TickFeedback(.2f);
    TestTrue(TEXT("Return button restores size after fade out"),
        FMath::IsNearlyEqual(Left->GetRenderTransform().Scale.X, 1.f, .001f));
    TestTrue(TEXT("Highlight fades out on pointer exit"), FMath::IsNearlyZero(HoverArtwork->GetRenderOpacity()));
    Left->OnPressed.Broadcast();
    TickFeedback(.1f);
    TestTrue(TEXT("Pressed return button keeps the baked label at native scale"),
        FMath::IsNearlyEqual(Left->GetRenderTransform().Scale.X, 1.f, .001f));
    TestTrue(TEXT("Pressed return button moves down one to two pixels"),
        Left->GetRenderTransform().Translation.Y >= 1.f && Left->GetRenderTransform().Translation.Y <= 2.f);
    TestTrue(TEXT("Pressed return button darkens"), Left->GetBackgroundColor().R < 1.f);
    Left->OnReleased.Broadcast();
    TickFeedback(.2f);
    TestTrue(TEXT("Released return button restores size and position"),
        FMath::IsNearlyEqual(Left->GetRenderTransform().Scale.X, 1.f, .001f)
        && FMath::IsNearlyZero(Left->GetRenderTransform().Translation.Y, .01f));
    TestTrue(TEXT("Choice enables dossier button"), Selection->SelectCommissionByIndex(0));
    Right->OnHovered.Broadcast();
    TestTrue(TEXT("Dossier button also avoids an entry jump"),
        FMath::IsNearlyEqual(Right->GetRenderTransform().Scale.X, 1.f, .001f));
    TickFeedback(.1f);
    TestTrue(TEXT("Dossier button also remains at native scale"),
        FMath::IsNearlyEqual(Right->GetRenderTransform().Scale.X, 1.f, .001f));
    auto* RightHoverArtwork = Cast<UImage>(Selection->GetWidgetFromName(TEXT("Button_ViewDossier_HoverArtwork")));
    auto* DossierHoverTexture = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/UI/Commission/Selection/T_WoodButton_Dossier_Hover_v2.T_WoodButton_Dossier_Hover_v2"));
    TestTrue(TEXT("Dossier hover uses its supplied replacement image"),
        RightHoverArtwork && RightHoverArtwork->GetBrush().GetResourceObject() == DossierHoverTexture
        && DossierHoverTexture);
    if (RightHoverArtwork)
    {
        const FBox2f RightHoverUV = RightHoverArtwork->GetBrush().GetUVRegion();
        TestTrue(TEXT("Dossier hover crop aligns its painted bounds with the normal button"),
            RightHoverUV.Min.Equals(FVector2f(0.f, 142.f / 724.f), .0001f)
            && RightHoverUV.Max.Equals(FVector2f(1.f, 574.f / 724.f), .0001f));
    }
    Right->OnUnhovered.Broadcast();
    TickFeedback(.2f);
    TestTrue(TEXT("Dossier button restores size on unhover"),
        FMath::IsNearlyEqual(Right->GetRenderTransform().Scale.X, 1.f, .001f));
    Right->OnPressed.Broadcast();
    TickFeedback(.1f);
    TestTrue(TEXT("Dossier button uses the same pressed movement"),
        FMath::IsNearlyEqual(Right->GetRenderTransform().Scale.X, 1.f, .001f)
        && Right->GetRenderTransform().Translation.Y >= 1.f);
    Right->OnReleased.Broadcast();
    TickFeedback(.2f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionArrowRequiresChoiceTest,
    "Dispatch.Widget.CommissionSelection.ArrowRequiresChoice", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionArrowRequiresChoiceTest::RunTest(const FString&)
{
    UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
    if (!TestNotNull(TEXT("Selection page class"), SelectionClass)) return false;
    auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
    Selection->TakeWidget();
    auto* Proceed = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ViewDossier")));
    if (!TestNotNull(TEXT("Dossier arrow button"), Proceed)) return false;
    auto* Definition = NewObject<UCommissionDefinition>(Selection);
    Definition->CommissionID = TEXT("Arrow.Choice");
    int32 OpenRequests = 0;
    Selection->OnCommissionSelectedNative.AddLambda([&OpenRequests](UCommissionDefinition*) { ++OpenRequests; });
    TestTrue(TEXT("Choice initializes"), Selection->InitializeCommissionSelection({Definition}));
    TestFalse(TEXT("Right arrow is disabled before selecting a commission"), Proceed->GetIsEnabled());
    TestTrue(TEXT("Card can be selected without leaving the page"), Selection->SelectCommissionByIndex(0));
    TestEqual(TEXT("Selection alone does not open a dossier"), OpenRequests, 0);
    TestTrue(TEXT("Right arrow enables after a valid selection"), Proceed->GetIsEnabled());
    Proceed->OnClicked.Broadcast();
    TestEqual(TEXT("Right arrow opens exactly once"), OpenRequests, 1);
    auto* Return = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection")));
    if (!TestNotNull(TEXT("Return arrow button"), Return)) return false;
    int32 ReturnRequests = 0;
    Selection->OnSelectionReturnRequestedNative.AddLambda([&ReturnRequests]() { ++ReturnRequests; });
    Return->OnClicked.Broadcast();
    TestEqual(TEXT("Left arrow requests a return exactly once"), ReturnRequests, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionLayeredRenderTest,
    "Dispatch.Widget.CommissionSelection.LayeredRender", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionLayeredRenderTest::RunTest(const FString&)
{
    UClass* SelectionClass = LoadClass<UCommissionSelectionUIBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionSelection.WBP_CommissionSelection_C"));
    UClass* CardClass = LoadClass<UCommissionCardWidgetBase>(nullptr,
        TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard_C"));
    if (!SelectionClass || !CardClass) return false;
    auto* Selection = NewObject<UCommissionSelectionUIBase>(GetTransientPackage(), SelectionClass);
    Selection->CardWidgetClass = CardClass;
    const TSharedRef<SWidget> Slate = Selection->TakeWidget();
    TArray<UCommissionDefinition*> Definitions;
    const TCHAR* Titles[] = {TEXT("林地里的脚印"), TEXT("迟到的货车"), TEXT("旧塔的灯光")};
    const TCHAR* Summaries[] = {
        TEXT("调查林地边缘出现的异常脚印。"),
        TEXT("寻找未按时抵达的运输货车。"),
        TEXT("确认城墙灯光出现的原因。")};
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto* Definition = NewObject<UCommissionDefinition>(Selection);
        Definition->CommissionID = FName(*FString::Printf(TEXT("RenderCard.%d"), Index));
        Definition->Presentation.Title = FText::FromString(Titles[Index]);
        Definition->Presentation.Summary = FText::FromString(Summaries[Index]);
        Definition->Presentation.DetailImage = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(
            TEXT("/Game/UI/Notebook/CommissionMain/T_CommissionMain_04_VanishedCaravan.T_CommissionMain_04_VanishedCaravan")));
        Definitions.Add(Definition);
    }
    if (!Selection->InitializeCommissionSelection(Definitions)) return false;
    const FVector2D Resolution(1920, 1080);
    auto Window = SNew(SVirtualWindow).Size(Resolution);
    Window->SetContent(Slate);
    FHittestGrid Grid;
    FWidgetRenderer Renderer(true);
    auto* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
    FAssetCompilingManager::Get().FinishAllCompilation();
    FSlateApplication::Get().RegisterVirtualWindow(Window);
    Renderer.DrawWindow(Target, Grid, Window, 1.f, Resolution, 0.f);
    FlushRenderingCommands();
    if (auto* ReturnButton = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection"))))
    {
        const FGeometry Geometry = ReturnButton->GetCachedGeometry();
        const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
        bool bReturnHit = false;
        for (const FArrangedWidget& Entry : Grid.GetBubblePath(Center, 0.f, false))
            bReturnHit |= Entry.Widget == ReturnButton->GetCachedWidget();
        TestTrue(TEXT("Visible return button receives pointer hit tests"), bReturnHit);
    }
    auto* Row = Cast<UHorizontalBox>(Selection->GetWidgetFromName(TEXT("Box_CommissionCards")));
    if (!TestNotNull(TEXT("Rendered card row"), Row)) return false;
    TArray<FVector2D> PaperCenters;
    TArray<float> PaperWidths;
    for (int32 Index = 0; Index < Row->GetChildrenCount(); ++Index)
    {
        auto* Card = Cast<UCommissionCardWidgetBase>(Row->GetChildAt(Index));
        auto* Button = Card ? Cast<UButton>(Card->GetWidgetFromName(TEXT("Button_Select"))) : nullptr;
        auto* Paper = Card ? Cast<UImage>(Card->GetWidgetFromName(TEXT("Image_CardPaper"))) : nullptr;
        if (!TestNotNull(TEXT("Card selection button"), Button)) continue;
        if (TestNotNull(TEXT("Paper fills its commission position"), Paper))
        {
            const FGeometry PaperGeometry = Paper->GetCachedGeometry();
            const FVector2D PaperSize = PaperGeometry.GetLocalSize();
            const FVector2D DrawSize = PaperGeometry.LocalToAbsolute(PaperSize) - PaperGeometry.LocalToAbsolute(FVector2D::ZeroVector);
            AddInfo(FString::Printf(TEXT("Card %d rendered paper bounds %.0f x %.0f"), Index, DrawSize.X, DrawSize.Y));
            TestTrue(TEXT("Paper width matches the reference's visual weight"), DrawSize.X >= 490.f);
            TestTrue(TEXT("Paper height matches the reference's visual weight"), DrawSize.Y >= 650.f);
            PaperWidths.Add(DrawSize.X);
            PaperCenters.Add(PaperGeometry.LocalToAbsolute(PaperSize * .5f));
        }
        const FGeometry Geometry = Button->GetCachedGeometry();
        const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * .5f);
        bool bHitButton = false;
        for (const FArrangedWidget& Entry : Grid.GetBubblePath(Center, 0.f, false))
            bHitButton |= Entry.Widget == Button->GetCachedWidget();
        TestTrue(TEXT("Paper artwork does not block card hit target"), bHitButton);
    }
    if (PaperCenters.Num() == 3 && PaperWidths.Num() == 3)
    {
        const float GroupCenterX = (PaperCenters[0].X + PaperCenters[2].X) * .5f;
        AddInfo(FString::Printf(TEXT("Commission paper group center X %.0f"), GroupCenterX));
        TestTrue(TEXT("Three papers remain centered on the darker board"), GroupCenterX >= 970.f && GroupCenterX <= 1000.f);
        for (int32 Index = 1; Index < 3; ++Index)
        {
            const float Gap = PaperCenters[Index].X - PaperCenters[Index - 1].X - PaperWidths[Index - 1];
            AddInfo(FString::Printf(TEXT("Commission paper gap %d %.0f"), Index, Gap));
            TestTrue(TEXT("Adjacent paper bounds leave room around the wax seals"), Gap >= 0.f);
            TestTrue(TEXT("Adjacent papers remain a single group on the board"), Gap <= 35.f);
        }
    }
    TArray<FColor> Pixels;
    Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
    const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/CommissionSelection");
    IFileManager::Get().MakeDirectory(*Directory, true);
    const FString File = Directory / TEXT("LayeredCards_1920x1080.bmp");
    TestTrue(TEXT("Actual selection page rendered at native resolution"),
        Pixels.Num() == 1920 * 1080 && FFileHelper::CreateBitmap(*File, 1920, 1080, Pixels.GetData()));
    if (auto* ReturnGroup = Cast<UButton>(Selection->GetWidgetFromName(TEXT("Button_ReturnFromSelection"))))
    {
        const TArray<FColor> NormalPixels = Pixels;
        ReturnGroup->OnHovered.Broadcast();
        Slate->Tick(Selection->GetCachedGeometry(), FPlatformTime::Seconds(), .2f);
        Renderer.DrawWindow(Target, Grid, Window, 1.f, Resolution, 0.f);
        FlushRenderingCommands();
        Pixels.Reset();
        Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
        int32 ChangedButtonPixels = 0;
        if (Pixels.Num() == NormalPixels.Num())
        {
            for (int32 Y = 900; Y < 1070; ++Y)
            for (int32 X = 0; X < 430; ++X)
            {
                const FColor A = NormalPixels[Y * 1920 + X];
                const FColor B = Pixels[Y * 1920 + X];
                ChangedButtonPixels += (A.R != B.R || A.G != B.G || A.B != B.B) ? 1 : 0;
            }
        }
        TestTrue(TEXT("Hover changes visible pixels around the return button"), ChangedButtonPixels >= 100);
        TestTrue(TEXT("Button hover state renders separately for visual review"),
            Pixels.Num() == 1920 * 1080 && FFileHelper::CreateBitmap(
                *(Directory / TEXT("LayeredCards_HoverPreview_1920x1080.bmp")),
                1920, 1080, Pixels.GetData()));
        ReturnGroup->OnUnhovered.Broadcast();
    }
    FSlateApplication::Get().UnregisterVirtualWindow(Window);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskLayoutTest,
    "Dispatch.Widget.CommissionDispatch.DeskLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskLayoutTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dossier loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* Size = Cast<USizeBox>(Desk->GetWidgetFromName(TEXT("Size_DeskViewport")));
    TestNotNull(TEXT("Fixed viewport"), Size);
    if (Size) TestTrue(TEXT("Viewport clips moving content"), Size->GetClipping() == EWidgetClipping::ClipToBoundsAlways);
    TestNotNull(TEXT("Uniform viewport scaling"), Cast<UScaleBox>(Desk->GetWidgetFromName(TEXT("Scale_DeskViewport"))));
    TestNotNull(TEXT("Movable continuous desk"), Cast<UCanvasPanel>(Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"))));
    auto* Page = Cast<UUserWidget>(Desk->GetWidgetFromName(TEXT("PreparationSelection")));
    if (TestNotNull(TEXT("Selection sheet is an authored resident child"), Page))
    {
        auto* Board = Cast<UImage>(Page->GetWidgetFromName(TEXT("Image_SelectionBoard")));
        if (TestNotNull(TEXT("Selection sheet has its own textured board"), Board))
        {
            auto* BoardSlot = Cast<UCanvasPanelSlot>(Board->Slot);
            TestNotNull(TEXT("Board belongs to the sheet canvas"), BoardSlot);
            if (BoardSlot) TestTrue(TEXT("Narrow folio fits resident sheet"), BoardSlot->GetSize().X >= 620.f && BoardSlot->GetSize().X <= 720.f && FMath::IsNearlyEqual(BoardSlot->GetSize().Y, 850.f));
            TestNotNull(TEXT("Board texture is assigned"), Board->GetBrush().GetResourceObject());
        }
        auto* List = Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations")));
        if (TestNotNull(TEXT("Empty list container exists"), List))
        {
            TestEqual(TEXT("No item entries"), List->GetChildrenCount(), 0);
            auto* ListSlot = Cast<UCanvasPanelSlot>(List->Slot);
            if (TestNotNull(TEXT("List has a real layout slot"), ListSlot))
            {
                TestTrue(TEXT("List retains room for rows within narrow folio"), ListSlot->GetSize().X >= 440.f && ListSlot->GetSize().Y >= 280.f && ListSlot->GetPosition().X + ListSlot->GetSize().X <= 660.f);
                auto* DetailPanel = Page->GetWidgetFromName(TEXT("Border_DetailPanel"));
                auto* Detail = DetailPanel ? Cast<UCanvasPanelSlot>(DetailPanel->Slot) : nullptr;
                if (TestNotNull(TEXT("Detail has an authored area"), Detail))
                    TestTrue(TEXT("Detail follows the list without overlap"),
                        Detail->GetPosition().Y >= ListSlot->GetPosition().Y + ListSlot->GetSize().Y);
            }
        }
        auto* Empty = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_EmptyState")));
        if (TestNotNull(TEXT("Empty state exists"), Empty)) TestTrue(TEXT("Empty state displayed"), Empty->GetVisibility() != ESlateVisibility::Collapsed);
        for (const TCHAR* Name : {TEXT("Text_Title"), TEXT("Text_SelectedPreparationSlot"), TEXT("Text_EmptyState")})
        {
            auto* Label = Cast<UTextBlock>(Page->GetWidgetFromName(Name));
            if (TestNotNull(TEXT("Paper label exists"), Label))
                TestTrue(TEXT("Paper ink is dark enough to read over aged parchment"), Label->GetColorAndOpacity().GetSpecifiedColor().R <= .03f);
        }
        auto* ReturnButton = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ReturnToDossier")));
        if (TestNotNull(TEXT("Return button exists"), ReturnButton))
            TestTrue(TEXT("Return button has separate authored artwork"),
                ReturnButton->GetStyle().Normal.DrawAs == ESlateBrushDrawType::Image
                && ReturnButton->GetStyle().Normal.GetResourceObject() != nullptr);
        TestNull(TEXT("Unused detail note removed from empty page"), Page->GetWidgetFromName(TEXT("Text_DetailPlaceholder")));
        auto* PlainPaper = Cast<UBorder>(Page->GetWidgetFromName(TEXT("Border_Paper")));
        TestNull(TEXT("Flat temporary paper replaced"), PlainPaper);
        TestNotNull(TEXT("Return button authored"), Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ReturnToDossier"))));
        TestFalse(TEXT("Child sheet is not a second viewport"), Page->IsInViewport());
    }
    auto* Row = Cast<UHorizontalBox>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Box_PreparationSlots")));
    if (TestNotNull(TEXT("Existing row preserved"), Row)) TestEqual(TEXT("Existing three slots preserved"), Row->GetChildrenCount(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionPreparationListPresentationTest,
    "Dispatch.Widget.CommissionDispatch.PreparationListPresentation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionPreparationListPresentationTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dispatch desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("ListPreview.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    NPC->NPCID = TEXT("ListPreview.NPC");
    TArray<FCommissionPreparationViewData> Entries;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        auto& Entry = Entries.AddDefaulted_GetRef();
        Entry.Preparation.Type = ECommissionPreparationType::Item;
        Entry.Preparation.ContentID = FName(*FString::Printf(TEXT("Preview.Item.%d"), Index));
        Entry.DisplayName = FText::FromString(FString::Printf(TEXT("物品 %d"), Index));
        Entry.Description = FText::FromString(FString::Printf(TEXT("描述 %d"), Index));
        Entry.AvailableCount = 1;
    }
    Entries[5].DisplayName = FText::FromString(TEXT("这是一件名称非常长、需要在清单行内裁切显示而不能覆盖纸张边缘的测试交付物"));
    TestTrue(TEXT("Preview draft initialized"), Desk->InitializePreviewDraft(Commission, NPC, Entries));
    const auto Slate = Desk->TakeWidget();
    auto* Page = Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
    auto* List = Page ? Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations"))) : nullptr;
    if (!TestNotNull(TEXT("Real selection page"), Page) || !TestNotNull(TEXT("Real list"), List)) return false;
    TestTrue(TEXT("First slot opens"), Desk->OpenPreparationPageForSlot(0));
    TestEqual(TEXT("Six preview entries render"), List->GetChildrenCount(), 6);
    auto* LongName = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_PreparationEntryName_5")));
    if (TestNotNull(TEXT("Long-name row text"), LongName))
        TestTrue(TEXT("Long-name row uses ellipsis"), LongName->GetTextOverflowPolicy() == ETextOverflowPolicy::Ellipsis);
    auto* Row = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_2")));
    if (TestNotNull(TEXT("Third item is clickable"), Row)) Row->OnClicked.Broadcast();
    auto* Name = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_DetailName")));
    auto* Description = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_DetailDescription")));
    auto* Confirm = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ConfirmPreparation")));
    if (TestNotNull(TEXT("Selected detail name"), Name))
        TestEqual(TEXT("Selected item name"), Name->GetText().ToString(), FString(TEXT("物品 2")));
    if (TestNotNull(TEXT("Selected detail description"), Description))
        TestEqual(TEXT("Selected item description"), Description->GetText().ToString(), FString(TEXT("描述 2")));
    if (TestNotNull(TEXT("Confirm button"), Confirm)) TestTrue(TEXT("Selection enables confirm"), Confirm->GetIsEnabled());
    auto* ConfirmSurface = Cast<UBorder>(Page->GetWidgetFromName(TEXT("Border_ConfirmSurface")));
    if (TestNotNull(TEXT("Confirm surface"), ConfirmSurface))
        TestEqual(TEXT("Selected confirm does not cover integrated metal socket"),
            ConfirmSurface->GetVisibility(), ESlateVisibility::Collapsed);
    if (Confirm)
        TestTrue(TEXT("Confirm remains a textured clickable button"),
            Confirm->GetStyle().Normal.DrawAs == ESlateBrushDrawType::Image
            && Confirm->GetStyle().Normal.GetResourceObject() != nullptr);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionPreparationContentHierarchyTest,
    "Dispatch.Widget.CommissionDispatch.PreparationContentHierarchy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionPreparationContentHierarchyTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dispatch desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    FCommissionPreparationViewData Entry;
    Entry.Preparation.Type = ECommissionPreparationType::Item;
    Entry.Preparation.ContentID = TEXT("Preview.Ration");
    Entry.DisplayName = FText::FromString(TEXT("干粮"));
    Entry.Description = FText::FromString(TEXT("用油纸包裹的干粮，适合路上携带。"));
    Entry.Icon = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Items/Icon_Letter.Icon_Letter"));
    Entry.AvailableCount = 1;
    TestTrue(TEXT("Preview draft initialized"), Desk->InitializePreviewDraft(Commission, NPC, {Entry}));
    Desk->TakeWidget();
    auto* Page = Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
    if (!TestNotNull(TEXT("Preparation sheet"), Page)) return false;
    TestTrue(TEXT("First slot opens"), Desk->OpenPreparationPageForSlot(0));
    for (const TCHAR* RuleName : {TEXT("Border_TitleRuleRight"), TEXT("Border_ListHeadingRule"),
        TEXT("Border_DetailHeadingRule"), TEXT("Border_DetailTopRule")})
    {
        auto* Rule = Page->GetWidgetFromName(RuleName);
        if (TestNotNull(*FString::Printf(TEXT("Paper rule %s exists"), RuleName), Rule))
        {
            auto* RuleSlot = Cast<UCanvasPanelSlot>(Rule->Slot);
            if (TestNotNull(TEXT("Rule has a canvas slot"), RuleSlot))
                TestTrue(TEXT("Rule stays on the front parchment"),
                    RuleSlot->GetPosition().X + RuleSlot->GetSize().X <= 630.f);
        }
    }
    TestNotNull(TEXT("Each item illustration has a paper frame"),
        Page->GetWidgetFromName(TEXT("Border_PreparationEntryIconFrame_0")));
    TestNotNull(TEXT("Each entry has a thin separator"),
        Page->GetWidgetFromName(TEXT("Border_PreparationEntryDivider_0")));
    TestNotNull(TEXT("Detail illustration has a frame"),
        Page->GetWidgetFromName(TEXT("Border_DetailIconFrame")));
    auto* Slot = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_SelectedPreparationSlot")));
    if (TestNotNull(TEXT("Slot label"), Slot))
        TestEqual(TEXT("Compact preparation-slot label"), Slot->GetText().ToString(), FString(TEXT("准备位 · I")));
    auto* Row = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (TestNotNull(TEXT("Selectable entry"), Row)) Row->OnClicked.Broadcast();
    auto* Type = Cast<UTextBlock>(Page->GetWidgetFromName(TEXT("Text_DetailType")));
    if (TestNotNull(TEXT("Localized type tag"), Type))
        TestEqual(TEXT("Item type uses Chinese UI copy"), Type->GetText().ToString(), FString(TEXT("物品")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionPreparationCommitFlowTest,
    "Dispatch.Widget.CommissionDispatch.PreparationCommitFlow", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionPreparationCommitFlowTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dispatch desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("CommitPreview.Commission"); Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>(); NPC->NPCID = TEXT("CommitPreview.NPC");
    TArray<FCommissionPreparationViewData> Entries;
    for (int32 I = 0; I < 3; ++I)
    {
        auto& Entry = Entries.AddDefaulted_GetRef();
        Entry.Preparation.Type = ECommissionPreparationType::Item;
        Entry.Preparation.ContentID = FName(*FString::Printf(TEXT("Preview.%d"), I));
        Entry.DisplayName = FText::FromString(FString::Printf(TEXT("样品 %d"), I));
    }
    TestTrue(TEXT("Draft accepts three samples"), Desk->InitializePreviewDraft(Commission, NPC, Entries));
    const auto Slate = Desk->TakeWidget();
    auto* Page = Cast<UPreparationSelectionWidgetBase>(Desk->GetPreparationPage());
    if (!TestNotNull(TEXT("Selection sheet"), Page)) return false;
    auto* Confirm = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_ConfirmPreparation")));
    if (!TestNotNull(TEXT("Confirm control"), Confirm)) return false;
    TestTrue(TEXT("Slot one opens"), Desk->OpenPreparationPageForSlot(0));
    auto* First = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (!TestNotNull(TEXT("First preview row"), First)) return false;
    First->OnClicked.Broadcast();
    TestEqual(TEXT("First row highlighted"), Page->GetHighlightedPreparationIndex(), 0);
    TestTrue(TEXT("Confirm control enabled"), Confirm->GetIsEnabled());
    TestTrue(TEXT("Commit delegate connected"), Page->OnPreparationCommitRequestedNative.IsBound());
    TestEqual(TEXT("Target slot index"), Desk->GetSelectedPreparationSlotIndex(), 0);
    TestFalse(TEXT("Highlight alone does not write draft"), Desk->GetPreviewDraftSlots()[0].IsValid());
    Confirm->OnClicked.Broadcast();
    TestTrue(TEXT("Confirm fills first slot"), Desk->GetPreviewDraftSlots()[0] == Entries[0].Preparation);
    auto* SlotRow = Cast<UHorizontalBox>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Box_PreparationSlots")));
    auto* Slot0 = SlotRow ? Cast<UPreparationSlotWidgetBase>(SlotRow->GetChildAt(0)) : nullptr;
    auto* Label0 = Slot0 ? Cast<UTextBlock>(Slot0->GetWidgetFromName(TEXT("Text_EmptyLabel"))) : nullptr;
    if (TestNotNull(TEXT("First slot label"), Label0))
        TestEqual(TEXT("Filled slot names item"), Label0->GetText().ToString(), FString(TEXT("样品 0")));
    Slate->Tick(FGeometry(), 0., 1.f);
    TestTrue(TEXT("Second slot opens"), Desk->OpenPreparationPageForSlot(1));
    auto* Occupied = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (TestNotNull(TEXT("Occupied item row"), Occupied))
        TestFalse(TEXT("Already placed item is disabled"), Occupied->GetIsEnabled());
    auto* Second = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_1")));
    if (TestNotNull(TEXT("Second preview row"), Second)) Second->OnClicked.Broadcast();
    Confirm->OnClicked.Broadcast();
    TestTrue(TEXT("Second slot receives its own item"), Desk->GetPreviewDraftSlots()[1] == Entries[1].Preparation);
    Slate->Tick(FGeometry(), 0., 1.f);
    TestTrue(TEXT("Filled first slot can reopen"), Desk->OpenPreparationPageForSlot(0));
    TestEqual(TEXT("Current item is preselected"), Page->GetHighlightedPreparationIndex(), 0);
    auto* Third = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_2")));
    if (TestNotNull(TEXT("Replacement row"), Third)) Third->OnClicked.Broadcast();
    Confirm->OnClicked.Broadcast();
    TestTrue(TEXT("Replacement changes only first slot"), Desk->GetPreviewDraftSlots()[0] == Entries[2].Preparation
        && Desk->GetPreviewDraftSlots()[1] == Entries[1].Preparation);
    Slate->Tick(FGeometry(), 0., 1.f);
    TestTrue(TEXT("Third slot opens"), Desk->OpenPreparationPageForSlot(2));
    auto* FreeFirst = Cast<UButton>(Page->GetWidgetFromName(TEXT("Button_PreparationEntry_0")));
    if (TestNotNull(TEXT("Released first item"), FreeFirst)) FreeFirst->OnClicked.Broadcast();
    Page->OnReturnRequestedNative.Broadcast();
    TestFalse(TEXT("Return without confirm does not write third slot"), Desk->GetPreviewDraftSlots()[2].IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskContactShadowTest,
    "Dispatch.Widget.CommissionDispatch.ContactShadows", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskContactShadowTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dispatch desk loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* Content = Cast<UCanvasPanel>(Desk->GetWidgetFromName(TEXT("Canvas_DeskContent")));
    auto* Dossier = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_BackgroundDossier")));
    auto* Sheet = Desk->GetPreparationPage();
    auto* Board = Sheet ? Cast<UImage>(Sheet->GetWidgetFromName(TEXT("Image_SelectionBoard"))) : nullptr;
    if (!TestNotNull(TEXT("Desk canvas"), Content) || !TestNotNull(TEXT("Dossier image"), Dossier)
        || !TestNotNull(TEXT("Folio image"), Board)) return false;
    auto* DossierSlot = Cast<UCanvasPanelSlot>(Dossier->Slot);
    auto* FolioSlot = Cast<UCanvasPanelSlot>(Sheet->Slot);
    auto* BoardSlot = Cast<UCanvasPanelSlot>(Board->Slot);
    if (!TestNotNull(TEXT("Dossier artwork placement"), DossierSlot)
        || !TestNotNull(TEXT("Folio placement"), FolioSlot)
        || !TestNotNull(TEXT("Folio artwork placement"), BoardSlot)) return false;

    float DossierContactOpacity = 0.f;
    for (const auto& Pair : { TPair<const TCHAR*, UImage*>(TEXT("Dossier"), Dossier),
                              TPair<const TCHAR*, UImage*>(TEXT("Folio"), Board) })
    {
        const bool bFolio = FCString::Strcmp(Pair.Key, TEXT("Folio")) == 0;
        const FVector2D BasePosition = bFolio
            ? FolioSlot->GetPosition() + BoardSlot->GetPosition() : DossierSlot->GetPosition();
        const FVector2D BaseSize = bFolio ? BoardSlot->GetSize() : DossierSlot->GetSize();
        float ContactOpacity = 0.f;
        for (const TCHAR* Layer : { TEXT("Contact"), TEXT("Soft") })
        {
            const FString Name = FString::Printf(TEXT("Image_%sShadow%s"), Pair.Key, Layer);
            auto* Shadow = Cast<UImage>(Desk->GetWidgetFromName(*Name));
            if (!TestNotNull(*FString::Printf(TEXT("%s follows the physical board"), *Name), Shadow)) continue;
            TestTrue(*FString::Printf(TEXT("%s uses the board alpha silhouette"), *Name),
                Shadow->GetBrush().GetResourceObject() == Pair.Value->GetBrush().GetResourceObject());
            auto* Slot = Cast<UCanvasPanelSlot>(Shadow->Slot);
            if (!TestNotNull(*FString::Printf(TEXT("%s has desk placement"), *Name), Slot)) continue;
            TestTrue(*FString::Printf(TEXT("%s is on the moving desk beneath paper"), *Name),
                Shadow->GetParent() == Content && Slot->GetZOrder() == 0);
            const FVector2D Offset = Slot->GetPosition() - BasePosition;
            TestTrue(*FString::Printf(TEXT("%s touches the board without floating away"), *Name),
                Offset.X > 0.f && Offset.X <= (bFolio ? 26.f : 16.f)
                && Offset.Y > 0.f && Offset.Y <= (bFolio ? 36.f : 22.f)
                && Slot->GetSize().Equals(BaseSize, .1f));
            TestTrue(*FString::Printf(TEXT("%s does not steal clicks"), *Name),
                Shadow->GetVisibility() == ESlateVisibility::HitTestInvisible);
            const FLinearColor Tint = Shadow->GetColorAndOpacity();
            TestTrue(*FString::Printf(TEXT("%s is dark and translucent"), *Name),
                Tint.R < .1f && Tint.G < .1f && Tint.B < .1f && Tint.A > .02f && Tint.A < .55f);
            if (bFolio)
                TestTrue(*FString::Printf(TEXT("%s exposes enough dark edge on the wooden desk"), *Name),
                    Tint.A * Offset.Y >= 6.f);
            if (FCString::Strcmp(Layer, TEXT("Contact")) == 0)
            {
                ContactOpacity = Tint.A;
                if (bFolio) TestTrue(TEXT("Folio contact edge is stronger than the dossier's"), Tint.A > DossierContactOpacity + .12f);
                else DossierContactOpacity = Tint.A;
            }
            else TestTrue(*FString::Printf(TEXT("%s is lighter than the contact edge"), *Name), Tint.A < ContactOpacity);
        }
    }
    auto* LeftContact = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_FolioShadowLeftContact")));
    if (TestNotNull(TEXT("Folio has a left contact edge"), LeftContact))
    {
        auto* Slot = Cast<UCanvasPanelSlot>(LeftContact->Slot);
        if (TestNotNull(TEXT("Left contact edge is positioned on the desk"), Slot))
        {
            const FVector2D Offset = Slot->GetPosition() - FolioSlot->GetPosition() - BoardSlot->GetPosition();
            TestTrue(TEXT("Left edge hugs the board while top edge stays subtle"),
                Offset.X <= -4.f && Offset.X >= -8.f && Offset.Y <= -1.f && Offset.Y >= -4.f);
            TestTrue(TEXT("Left edge follows the actual folio silhouette"),
                Slot->GetSize().Equals(BoardSlot->GetSize(), .1f)
                && LeftContact->GetBrush().GetResourceObject() == Board->GetBrush().GetResourceObject());
            TestTrue(TEXT("Left edge stays beneath the folio and does not steal clicks"),
                LeftContact->GetParent() == Content && Slot->GetZOrder() == 0
                && LeftContact->GetVisibility() == ESlateVisibility::HitTestInvisible);
        }
        const FLinearColor Tint = LeftContact->GetColorAndOpacity();
        auto* RightContact = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_FolioShadowContact")));
        TestTrue(TEXT("Left contact edge is darker but softer than lower-right contact"),
            Tint.R <= .02f && Tint.G <= .01f && Tint.B <= .005f
            && Tint.A >= .38f && Tint.A <= .46f && RightContact
            && Tint.A < RightContact->GetColorAndOpacity().A);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionSelectionFolioLayoutTest,
    "Dispatch.Widget.CommissionDispatch.SelectionFolioLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionSelectionFolioLayoutTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Dossier loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* DossierArt = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_BackgroundDossier")));
    if (TestNotNull(TEXT("Dossier artwork image"), DossierArt))
    {
        auto* Texture = Cast<UTexture2D>(DossierArt->GetBrush().GetResourceObject());
        if (TestNotNull(TEXT("Selected ring-clip dossier texture"), Texture))
        {
            TestEqual(TEXT("Chosen dossier texture is used"), Texture->GetPathName(),
                FString(TEXT("/Game/UI/Commission/Background/T_DispatchDossier_RingClip.T_DispatchDossier_RingClip")));
            TestEqual(TEXT("Dossier imported preview size"), Texture->GetImportedSize(), FIntPoint(1558, 1010));
        }
    }
    auto* Sheet = Desk->GetPreparationPage();
    if (!TestNotNull(TEXT("Resident selection sheet"), Sheet)) return false;
    auto* Board = Cast<UImage>(Sheet->GetWidgetFromName(TEXT("Image_SelectionBoard")));
    if (TestNotNull(TEXT("Separate folio artwork"), Board))
    {
        auto* Texture = Cast<UTexture2D>(Board->GetBrush().GetResourceObject());
        if (TestNotNull(TEXT("Folio retains the supporting metal button base"), Texture))
        {
            TestEqual(TEXT("Chosen folio texture is used"), Texture->GetPathName(),
                FString(TEXT("/Game/UI/Commission/PreparationSelection/T_PreparationSelection_FolioButtonSlots.T_PreparationSelection_FolioButtonSlots")));
            TestEqual(TEXT("Folio imported source size"), Texture->GetImportedSize(), FIntPoint(1050, 1498));
        }
    }
    TestNull(TEXT("Tab is part of folio texture, not a detached rectangle"), Sheet->GetWidgetFromName(TEXT("Border_SelectionTab")));
    auto* Tab = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_SelectionTab")));
    if (TestNotNull(TEXT("Dossier-view index tab"), Tab))
    {
        TestEqual(TEXT("Tab identifies adjacent sheet"), Tab->GetText().ToString(), FString(TEXT("交\n付\n清\n单")));
        auto* TabSlot = Cast<UCanvasPanelSlot>(Tab->Slot);
        if (TestNotNull(TEXT("Tab positioned on the paper"), TabSlot))
            TestTrue(TEXT("Tab remains in the initial 70px reveal"), TabSlot->GetPosition().X < 55.f && TabSlot->GetPosition().X + TabSlot->GetSize().X <= 70.f);
    }
    auto* Title = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_Title")));
    if (TestNotNull(TEXT("Folio title"), Title))
    {
        auto* TitleSlot = Cast<UCanvasPanelSlot>(Title->Slot);
        if (TestNotNull(TEXT("Folio title position"), TitleSlot))
            TestTrue(TEXT("Title clears the paper's top edge"), TitleSlot->GetPosition().Y >= 90.f);
    }
    TestNotNull(TEXT("List section heading"), Sheet->GetWidgetFromName(TEXT("Text_ListHeading")));
    auto* List = Cast<UScrollBox>(Sheet->GetWidgetFromName(TEXT("Scroll_Preparations")));
    if (TestNotNull(TEXT("Real list container"), List))
        TestEqual(TEXT("No fake inventory rows"), List->GetChildrenCount(), 0);
    TestNotNull(TEXT("Empty list indication"), Sheet->GetWidgetFromName(TEXT("Text_EmptyState")));
    TestNotNull(TEXT("Detail section heading"), Sheet->GetWidgetFromName(TEXT("Text_DetailHeading")));
    TestNotNull(TEXT("Detail empty-state copy"), Sheet->GetWidgetFromName(TEXT("Text_DetailEmpty")));
    auto* Confirm = Cast<UButton>(Sheet->GetWidgetFromName(TEXT("Button_ConfirmPreparation")));
    if (TestNotNull(TEXT("Future placement action is visibly authored"), Confirm))
        TestFalse(TEXT("Placement cannot act before item binding"), Confirm->GetIsEnabled());
    auto* ReturnButton = Cast<UButton>(Sheet->GetWidgetFromName(TEXT("Button_ReturnToDossier")));
    for (UButton* Button : {ReturnButton, Confirm})
    {
        if (!TestNotNull(TEXT("Independent action button"), Button)) continue;
        const FButtonStyle& Style = Button->GetStyle();
        TestNotNull(TEXT("Button has its own visible normal artwork"), Style.Normal.GetResourceObject());
        TestTrue(TEXT("Button hover is brighter than normal"),
            Style.Hovered.TintColor.GetSpecifiedColor().R > Style.Normal.TintColor.GetSpecifiedColor().R);
        TestTrue(TEXT("Button press is darker than normal"),
            Style.Pressed.TintColor.GetSpecifiedColor().R < Style.Normal.TintColor.GetSpecifiedColor().R);
        TestTrue(TEXT("Button label moves down while pressed"),
            Style.PressedPadding.Top > Style.NormalPadding.Top);
        TestTrue(TEXT("Disabled button remains visible but muted"),
            Style.Disabled.GetResourceObject() != nullptr
            && Style.Disabled.TintColor.GetSpecifiedColor().R < Style.Normal.TintColor.GetSpecifiedColor().R);
    }
    if (ReturnButton && Confirm)
        TestTrue(TEXT("Return and confirm sample separate plates from the retained base"),
            FBox2f(ReturnButton->GetStyle().Normal.GetUVRegion()) != FBox2f(Confirm->GetStyle().Normal.GetUVRegion()));
    auto* Return = Cast<UTextBlock>(Sheet->GetWidgetFromName(TEXT("Text_Return")));
    if (TestNotNull(TEXT("Return control label"), Return))
        TestTrue(TEXT("Return direction is explicit"), Return->GetText().ToString().StartsWith(TEXT("←")));
    auto* ReturnSurface = Cast<UBorder>(Sheet->GetWidgetFromName(TEXT("Border_ReturnSurface")));
    if (TestNotNull(TEXT("Legacy return surface"), ReturnSurface))
        TestEqual(TEXT("Legacy return surface stays hidden"),
            ReturnSurface->GetVisibility(), ESlateVisibility::Collapsed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskCompositeTest,
    "Dispatch.Widget.CommissionDispatch.DeskComposite", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskCompositeTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dispatch desk loads"), Desk)) return false;
    Desk->TakeWidget();
    auto* Image = Cast<UImage>(Desk->GetWidgetFromName(TEXT("Image_PanDesk")));
    if (!TestNotNull(TEXT("Continuous desk image"), Image)) return false;
    auto* Texture = Cast<UTexture2D>(Image->GetBrush().GetResourceObject());
    if (!TestNotNull(TEXT("Desk texture"), Texture)) return false;
    TestEqual(TEXT("Current separate wood texture is used"), Texture->GetPathName(),
        FString(TEXT("/Game/UI/Commission/Background/ChatGPT_图像_2026年9月30日_15_33_25.ChatGPT_图像_2026年9月30日_15_33_25")));
    TestEqual(TEXT("Current wood source size"), Texture->GetImportedSize(), FIntPoint(2083, 755));
    TSet<FString> ReferencedTextures;
    Desk->WidgetTree->ForEachWidget([&ReferencedTextures](UWidget* Widget)
    {
        if (const auto* DecorImage = Cast<UImage>(Widget))
        {
            if (const auto* DecorTexture = Cast<UTexture2D>(DecorImage->GetBrush().GetResourceObject()))
                ReferencedTextures.Add(DecorTexture->GetPathName());
        }
    });
    TestTrue(TEXT("Left desk decoration remains bound"), ReferencedTextures.Contains(
        TEXT("/Game/UI/Commission/Background/ChatGPT_图像_2026年9月30日_15_36_34.ChatGPT_图像_2026年9月30日_15_36_34")));
    TestTrue(TEXT("Right desk decoration remains bound"), ReferencedTextures.Contains(
        TEXT("/Game/UI/Commission/Background/ChatGPT_图像_2026年9月30日_15_36_42.ChatGPT_图像_2026年9月30日_15_36_42")));
    return true;
}

// Catches stale image-overlay wiring, popup creation, re-entry and state loss.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskPanTest,
    "Dispatch.Widget.CommissionDispatch.DeskPanInteraction", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskPanTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Desk"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("DeskTest.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    NPC->NPCID = TEXT("DeskTest.NPC");
    TestTrue(TEXT("Initialize UI-only draft"), Desk->InitializePreviewDraft(Commission, NPC, {}));
    const auto Slate = Desk->TakeWidget();
    auto* Content = Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"));
    auto* Row = Cast<UHorizontalBox>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Box_PreparationSlots")));
    if (!TestNotNull(TEXT("Movable desk exists"), Content) || !Row) return false;
    auto* Resident = Desk->GetPreparationPage();
    TestNotNull(TEXT("Page exists before click"), Resident);
    for (int32 I = 0; I < 3; ++I)
    {
        auto* Slot = Cast<UUserWidget>(Row->GetChildAt(I));
        auto* Button = Slot ? Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
        if (!TestNotNull(TEXT("Real slot button"), Button)) continue;
        Button->OnClicked.Broadcast();
        TestTrue(TEXT("Real click starts navigation"), Desk->IsPreparationPageOpen());
        TestEqual(TEXT("Clicked index"), Desk->GetSelectedPreparationSlotIndex(), I);
        TestFalse(TEXT("Repeated open rejected"), Desk->OpenPreparationPageForSlot((I + 1) % 3));
        TestEqual(TEXT("Repeat does not change index"), Desk->GetSelectedPreparationSlotIndex(), I);
        TestTrue(TEXT("Same resident page"), Resident == Desk->GetPreparationPage());
        TestTrue(TEXT("Dossier remains visible"), Desk->GetVisibility() != ESlateVisibility::Collapsed);
        Slate->Tick(FGeometry(), 0., .425f);
        const float Mid = Content->GetRenderTransform().Translation.X;
        TestTrue(TEXT("Pan has an intermediate frame"), Mid < -1.f && Mid > -849.f);
        Slate->Tick(FGeometry(), 0., .425f);
        TestTrue(TEXT("Pan reaches destination"), FMath::IsNearlyEqual(Content->GetRenderTransform().Translation.X, -850.f, .1f));
        Desk->ClosePreparationPage();
        TestFalse(TEXT("Opening during return rejected"), Desk->OpenPreparationPageForSlot(I));
        Slate->Tick(FGeometry(), 0., .85f);
        TestTrue(TEXT("Return settles at original view"), FMath::IsNearlyZero(Content->GetRenderTransform().Translation.X));
        TestFalse(TEXT("Closed"), Desk->IsPreparationPageOpen());
        TestTrue(TEXT("Closing keeps resident instance"), Resident == Desk->GetPreparationPage());
        for (const auto& Ref : Desk->GetPreviewDraftSlots()) TestFalse(TEXT("No item assignment"), Ref.IsValid());
    }
    TestNull(TEXT("Obsolete defer-delivery artwork is removed"), Desk->GetWidgetFromName(TEXT("Image_CancelActionArtwork")));
    auto* Return = Cast<UButton>(Desk->GetWidgetFromName(TEXT("Button_ReturnToSelection")));
    if (TestNotNull(TEXT("Dossier has an authored return button"), Return))
    {
        int32 ReturnRequests = 0;
        Desk->OnCommissionDispatchReturnRequestedNative.AddLambda([&]() { ++ReturnRequests; });
        Return->OnClicked.Broadcast();
        Return->OnClicked.Broadcast();
        TestEqual(TEXT("Return button requests selection once"), ReturnRequests, 1);
        Desk->OnCommissionDispatchReturnRequestedNative.Clear();
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDispatchWaxButtonStatesTest,
    "Dispatch.Widget.CommissionDispatch.WaxButtonStates", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDispatchWaxButtonStatesTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!TestNotNull(TEXT("Authored dossier"), Desk)) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("WaxButton.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>();
    NPC->NPCID = TEXT("WaxButton.NPC");
    TestTrue(TEXT("Valid preview draft"), Desk->InitializePreviewDraft(Commission, NPC, {}));
    const auto Slate = Desk->TakeWidget();
    auto* Artwork = Cast<UImage>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Image_DispatchActionArtwork")));
    auto* Button = Cast<UButton>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Button_DispatchAction")));
    TestNull(TEXT("The old shared preparation frame is removed"), Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Image_DecorPreparationFrame")));
    auto* PreparationTop = Cast<UImage>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Image_PreparationDividerTop")));
    auto* PreparationBottom = Cast<UImage>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Image_PreparationDividerBottom")));
    if (!TestNotNull(TEXT("Authored dispatch artwork"), Artwork)
        || !TestNotNull(TEXT("Dispatch action has a real hit target"), Button)
        || !TestNotNull(TEXT("Shared preparation top divider"), PreparationTop)
        || !TestNotNull(TEXT("Shared preparation bottom divider"), PreparationBottom)) return false;
    auto* ArtworkSlot = Cast<UCanvasPanelSlot>(Artwork->Slot);
    auto* ButtonSlot = Cast<UCanvasPanelSlot>(Button->Slot);
    if (!TestNotNull(TEXT("Artwork canvas slot"), ArtworkSlot)
        || !TestNotNull(TEXT("Button canvas slot"), ButtonSlot)) return false;
    const auto* RowSlot = CastChecked<UCanvasPanelSlot>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Box_PreparationSlots"))->Slot);
    TestTrue(TEXT("The three existing selection positions retain their layout"),
        (RowSlot->GetPosition() + FVector2D(852.f,80.f)).Equals(FVector2D(881.530f, 623.183f), .05f)
        && RowSlot->GetSize().Equals(FVector2D(651.f, 216.637f), .05f));
    for (UImage* Divider : {PreparationTop, PreparationBottom})
    {
        auto* DividerSlot = CastChecked<UCanvasPanelSlot>(Divider->Slot);
        TestTrue(TEXT("Shared dividers span all three positions and stay below the wax seal"),
            Divider->GetParent() == Button->GetParent() && DividerSlot->GetZOrder() < ButtonSlot->GetZOrder()
            && DividerSlot->GetPosition().X < RowSlot->GetPosition().X
            && DividerSlot->GetPosition().X + DividerSlot->GetSize().X > RowSlot->GetPosition().X + RowSlot->GetSize().X);
        TestEqual(TEXT("Divider artwork cannot intercept selection input"), Divider->GetVisibility(), ESlateVisibility::HitTestInvisible);
    }
    TestTrue(TEXT("One divider is above the row and one below"),
        CastChecked<UCanvasPanelSlot>(PreparationTop->Slot)->GetPosition().Y + CastChecked<UCanvasPanelSlot>(PreparationTop->Slot)->GetSize().Y < RowSlot->GetPosition().Y
        && CastChecked<UCanvasPanelSlot>(PreparationBottom->Slot)->GetPosition().Y > RowSlot->GetPosition().Y + RowSlot->GetSize().Y);
    const FVector2D ExpectedSize = ArtworkSlot->GetSize() * FVector2D(.784f, .672f);
    const FVector2D ExpectedPosition = ArtworkSlot->GetPosition()
        + (ArtworkSlot->GetSize() - ExpectedSize) * .5f;
    TestTrue(TEXT("Wax seal is enlarged twelve percent while staying centered"),
        ExpectedPosition.Equals(ButtonSlot->GetPosition(), .1f)
        && ExpectedSize.Equals(ButtonSlot->GetSize(), .1f));
    const FButtonStyle& Style = Button->GetStyle();
    auto* NormalTexture = Cast<UTexture2D>(Style.Normal.GetResourceObject());
    if (!TestNotNull(TEXT("Normal uses the replacement wax art"), NormalTexture)) return false;
    TestEqual(TEXT("Normal uses first user image"), NormalTexture->GetPathName(),
        FString(TEXT("/Game/UI/Commission/Dispatch/T_DispatchWaxButton_Normal_v2.T_DispatchWaxButton_Normal_v2")));
    TestTrue(TEXT("Native button states do not switch the image instantly"),
        FBox2f(Style.Normal.GetUVRegion()) == FBox2f(Style.Hovered.GetUVRegion())
        && FBox2f(Style.Normal.GetUVRegion()) == FBox2f(Style.Pressed.GetUVRegion()));
    auto* Hover = Cast<UImage>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Image_DispatchAction_Hover")));
    auto* Press = Cast<UImage>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("Image_DispatchAction_Pressed")));
    if (!TestNotNull(TEXT("Hover crossfade layer"), Hover)
        || !TestNotNull(TEXT("Pressed crossfade layer"), Press)) return false;
    auto* HoverTexture = Cast<UTexture2D>(Hover->GetBrush().GetResourceObject());
    auto* PressTexture = Cast<UTexture2D>(Press->GetBrush().GetResourceObject());
    if (!TestNotNull(TEXT("Hover uses second user image"), HoverTexture)
        || !TestNotNull(TEXT("Pressed uses third user image"), PressTexture)) return false;
    TestEqual(TEXT("Hover replacement path"), HoverTexture->GetPathName(),
        FString(TEXT("/Game/UI/Commission/Dispatch/T_DispatchWaxButton_Hover_v2.T_DispatchWaxButton_Hover_v2")));
    TestEqual(TEXT("Pressed replacement path"), PressTexture->GetPathName(),
        FString(TEXT("/Game/UI/Commission/Dispatch/T_DispatchWaxButton_Pressed_v2.T_DispatchWaxButton_Pressed_v2")));
    const FBox2f Crop(FVector2f(96.f / 1536.f, 72.f / 1024.f),
        FVector2f(1440.f / 1536.f, 952.f / 1024.f));
    TestTrue(TEXT("Three states use one identical crop to prevent jumping"),
        FBox2f(Style.Normal.GetUVRegion()) == Crop
        && FBox2f(Hover->GetBrush().GetUVRegion()) == Crop
        && FBox2f(Press->GetBrush().GetUVRegion()) == Crop);
    TestTrue(TEXT("Overlay size and position exactly match button"),
        CastChecked<UCanvasPanelSlot>(Hover->Slot)->GetPosition().Equals(ButtonSlot->GetPosition(), .1f)
        && CastChecked<UCanvasPanelSlot>(Press->Slot)->GetPosition().Equals(ButtonSlot->GetPosition(), .1f)
        && CastChecked<UCanvasPanelSlot>(Hover->Slot)->GetSize().Equals(ButtonSlot->GetSize(), .1f)
        && CastChecked<UCanvasPanelSlot>(Press->Slot)->GetSize().Equals(ButtonSlot->GetSize(), .1f));
    TestTrue(TEXT("Overlays cannot intercept button input"),
        Hover->GetVisibility() == ESlateVisibility::HitTestInvisible
        && Press->GetVisibility() == ESlateVisibility::HitTestInvisible);
    TestTrue(TEXT("Transition starts from normal state"), Hover->GetRenderOpacity() == 0.f && Press->GetRenderOpacity() == 0.f);
    Button->OnHovered.Broadcast();
    Slate->Tick(FGeometry(), 0., .09f);
    TestTrue(TEXT("Hover fades in rather than appearing immediately"),
        Hover->GetRenderOpacity() > 0.f && Hover->GetRenderOpacity() < 1.f);
    Slate->Tick(FGeometry(), 0., .12f);
    TestTrue(TEXT("Hover reaches full state"), Hover->GetRenderOpacity() > .99f);
    Button->OnPressed.Broadcast();
    Slate->Tick(FGeometry(), 0., .035f);
    TestTrue(TEXT("Press fades in rather than appearing immediately"),
        Press->GetRenderOpacity() > 0.f && Press->GetRenderOpacity() < 1.f);
    Slate->Tick(FGeometry(), 0., .05f);
    TestTrue(TEXT("Press reaches full state"), Press->GetRenderOpacity() > .99f);
    Button->OnReleased.Broadcast();
    Slate->Tick(FGeometry(), 0., .05f);
    TestTrue(TEXT("Release fades out"), Press->GetRenderOpacity() > 0.f && Press->GetRenderOpacity() < 1.f);
    Button->OnUnhovered.Broadcast();
    Slate->Tick(FGeometry(), 0., .2f);
    TestTrue(TEXT("Hover fades back to normal"), Hover->GetRenderOpacity() < .01f);
    TestTrue(TEXT("Dispatch artwork is hidden only at runtime"), Artwork->GetRenderOpacity() <= .01f);
    Button->OnClicked.Broadcast();
    TestFalse(TEXT("Visual click does not confirm preview dispatch"), Desk->IsPreviewDraftConfirmed());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskReversalTest,
    "Dispatch.Widget.CommissionDispatch.DeskPanReversalAndLifecycle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskReversalTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!Desk) return false;
    auto* Commission = NewObject<UCommissionDefinition>();
    Commission->CommissionID = TEXT("Preserved.Commission");
    Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>(); NPC->NPCID = TEXT("Preserved.NPC");
    FCommissionPreparationViewData Item;
    Item.Preparation.Type = ECommissionPreparationType::Item; Item.Preparation.ContentID = TEXT("ExistingDraft");
    Desk->InitializePreviewDraft(Commission, NPC, {Item});
    const auto Slate = Desk->TakeWidget();
    Desk->SelectPreparationSlot(0); Desk->ChoosePreviewPreparation(0);
    auto* Content = Desk->GetWidgetFromName(TEXT("Canvas_DeskContent"));
    if (!Content) return false;
    Desk->OpenPreparationPageForSlot(2);
    Slate->Tick(FGeometry(), 0., .3f);
    const auto Before = Content->GetRenderTransform().Translation.X;
    const FKeyEvent Escape(EKeys::Escape, FModifierKeysState(), 0, false, 0, 0);
    TestTrue(TEXT("Esc handled during forward motion"), Slate->OnPreviewKeyDown(FGeometry(), Escape).IsEventHandled());
    TestEqual(TEXT("Reversal does not jump"), Content->GetRenderTransform().Translation.X, Before);
    TestFalse(TEXT("Cannot reopen during reverse"), Desk->OpenPreparationPageForSlot(1));
    TestFalse(TEXT("Cannot confirm from moving desk"), Desk->RequestPreviewDispatch());
    Slate->Tick(FGeometry(), 0., .1f);
    TestTrue(TEXT("Reverse moves continuously toward origin"), Content->GetRenderTransform().Translation.X > Before);
    Slate->Tick(FGeometry(), 0., .85f);
    TestTrue(TEXT("Existing draft preserved"), Desk->GetPreviewDraftSlots()[0] == Item.Preparation);
    TestFalse(TEXT("Esc at origin is not swallowed"), Slate->OnPreviewKeyDown(FGeometry(), Escape).IsEventHandled());
    Desk->OpenPreparationPageForSlot(1); Slate->Tick(FGeometry(), 0., .2f);
    Desk->InitializePreviewDraft(Commission, NPC, {});
    TestTrue(TEXT("Reinitialize resets mid-animation position"), Content->GetRenderTransform().Translation.IsNearlyZero());
    TestFalse(TEXT("Reinitialize closes navigation"), Desk->IsPreparationPageOpen());
    TestEqual(TEXT("Reinitialize resets selection"), Desk->GetSelectedPreparationSlotIndex(), INDEX_NONE);
    FCommissionDispatchPreviewResult Result;
    Desk->OnCommissionDispatchPreviewConfirmedNative.AddLambda([&](const FCommissionDispatchPreviewResult& R) { Result = R; });
    TestTrue(TEXT("Preview only confirmation after return"), Desk->RequestPreviewDispatch());
    TestEqual(TEXT("Commission identity preserved"), Result.CommissionID, Commission->CommissionID);
    TestEqual(TEXT("NPC identity preserved"), Result.NPCID, NPC->NPCID);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskGeometryTest,
    "Dispatch.Widget.CommissionDispatch.DeskPanRenderedGeometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskGeometryTest::RunTest(const FString&)
{
    for (const FVector2D Resolution : {FVector2D(1920,1080), FVector2D(2560,1440), FVector2D(2560,1080), FVector2D(1280,960)})
    {
        auto* Desk = MakeDesk(); if (!Desk) return false;
        auto* Commission = NewObject<UCommissionDefinition>(); Commission->MaxPreparationSlots = 3;
        auto* NPC = NewObject<UNPCDefinition>();
        TArray<FCommissionPreparationViewData> Samples;
        const TCHAR* Names[] = {TEXT("干粮"), TEXT("绷带"), TEXT("油灯"), TEXT("旧地图碎片")};
        const TCHAR* Descriptions[] = {TEXT("用油纸包裹的干粮，适合路上携带。"), TEXT("可用于简单包扎的干净布条。"),
            TEXT("便携的旧油灯，灯芯还能点燃。"), TEXT("只剩半角的旧地图，地名已经模糊。")};
        const TCHAR* Icons[] = {
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Ration.T_Preview_Ration"),
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Bandage.T_Preview_Bandage"),
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_Lantern.T_Preview_Lantern"),
            TEXT("/Game/UI/Commission/PreparationSelection/PreviewItems/T_Preview_MapFragment.T_Preview_MapFragment")};
        for (int32 SampleIndex = 0; SampleIndex < UE_ARRAY_COUNT(Names); ++SampleIndex)
        {
            auto& Sample = Samples.AddDefaulted_GetRef();
            Sample.Preparation.Type = ECommissionPreparationType::Item;
            Sample.Preparation.ContentID = FName(*FString::Printf(TEXT("RenderSample.%d"), SampleIndex));
            Sample.DisplayName = FText::FromString(Names[SampleIndex]);
            Sample.Description = FText::FromString(Descriptions[SampleIndex]);
            Sample.Icon = LoadObject<UTexture2D>(nullptr, Icons[SampleIndex]);
        }
        Desk->InitializePreviewDraft(Commission, NPC, Samples);
        const auto Slate = Desk->TakeWidget();
        auto Window = SNew(SVirtualWindow).Size(Resolution); Window->SetContent(Slate);
        FHittestGrid Grid; FWidgetRenderer Renderer(true);
        auto* Target = FWidgetRenderer::CreateTargetFor(Resolution, TF_Bilinear, true);
        auto Draw = [&]() { Renderer.DrawWindow(Target, Grid, Window, 1.f, Resolution, 0.f); FlushRenderingCommands(); };
        FAssetCompilingManager::Get().FinishAllCompilation();
        FSlateApplication::Get().RegisterVirtualWindow(Window);
        Draw();
        if (Resolution.Equals(FVector2D(1920, 1080)))
        {
            TArray<FColor> Pixels;
            Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
            const FString File = FPaths::ProjectSavedDir() / TEXT("Automation/CommissionDeskPan/Dossier_1920x1080.bmp");
            TestTrue(TEXT("Initial dossier view rendered evidence saved"),
                FFileHelper::CreateBitmap(*File, 1920, 1080, Pixels.GetData()));
            // Capture the actual book region, not a reconstructed mockup.
            auto CaptureSlots = [&](const TCHAR* Name)
            {
                Draw();
                TArray<FColor> Region;
                const FIntRect Rect(850, 550, 1560, 875);
                Target->GameThread_GetRenderTargetResource()->ReadPixels(Region, FReadSurfaceDataFlags(), Rect);
                TArray64<uint8> PNG;
                FImageUtils::PNGCompressImageArray(Rect.Width(), Rect.Height(), Region, PNG);
                const FString Path = FPaths::ProjectSavedDir() / TEXT("Automation/CommissionDeskPan") / (FString(Name) + TEXT(".png"));
                TestTrue(TEXT("Native preparation region captured"), FFileHelper::SaveArrayToFile(PNG, *Path));
            };
            auto* First = Cast<UPreparationSlotWidgetBase>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("PreparationSlot_1")));
            auto* Second = Cast<UPreparationSlotWidgetBase>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("PreparationSlot_2")));
            if (First && Second)
            {
                CaptureSlots(TEXT("PrintedCard_Empty"));
                auto* FirstButton = CastChecked<UButton>(First->GetWidgetFromName(TEXT("Button_PreparationSlot")));
                FirstButton->OnHovered.Broadcast();
                First->NativeTick(FGeometry(), .3f);
                CaptureSlots(TEXT("CompactGrid_HoverEmpty"));
                FirstButton->OnUnhovered.Broadcast();
                First->NativeTick(FGeometry(), .3f);
                First->SetPreviewPreparation(&Samples[3]);
                First->SetSlotSelected(true);
                CaptureSlots(TEXT("FilledSelected_NoCornerBleed"));
                First->SetSlotSelected(false);
                auto* HoverButton = CastChecked<UButton>(Second->GetWidgetFromName(TEXT("Button_PreparationSlot")));
                HoverButton->OnHovered.Broadcast();
                Second->NativeTick(FGeometry(), .3f);
                CaptureSlots(TEXT("PrintedCard_FilledHoverEmpty"));
                HoverButton->OnPressed.Broadcast();
                Second->NativeTick(FGeometry(), .1f);
                CaptureSlots(TEXT("PrintedCard_FilledPressedEmpty"));
                HoverButton->OnReleased.Broadcast();
                HoverButton->OnUnhovered.Broadcast();
                Second->NativeTick(FGeometry(), .3f);
                First->SetPreviewPreparation(nullptr);
            }
        }
        auto* Viewport = Desk->GetWidgetFromName(TEXT("Size_DeskViewport"));
        auto* Page = Desk->GetPreparationPage();
        if (!Viewport || !Page) return false;
        const auto View = Viewport->GetCachedGeometry();
        const FVector2D Min = View.LocalToAbsolute(FVector2D::ZeroVector);
        const FVector2D Max = View.LocalToAbsolute(View.GetLocalSize());
        TestTrue(TEXT("Fixed logical viewport"), View.GetLocalSize().Equals(FVector2D(1920,1080), .5f));
        TestTrue(TEXT("Uniform 16:9 scaling"), FMath::IsNearlyEqual((Max.X-Min.X)/(Max.Y-Min.Y), 1920.f/1080.f, .001f));
        const auto SheetStart = Page->GetCachedGeometry().LocalToAbsolute(FVector2D::ZeroVector);
        TestTrue(TEXT("Only 70 logical pixels of sheet visible at origin"), FMath::IsNearlyEqual((Max.X-SheetStart.X)/View.Scale, 70.f, 1.f));
        for (int32 I=0; I<3; ++I)
        {
            auto* Child = Cast<UUserWidget>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(FName(*FString::Printf(TEXT("PreparationSlot_%d"), I+1))));
            auto* Button = Child ? Cast<UButton>(Child->GetWidgetFromName(TEXT("Button_PreparationSlot"))) : nullptr;
            if (!Button) return false;
            const auto Geometry = Button->GetCachedGeometry();
            const auto Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
            bool Hit = false;
            auto BubblePath = Grid.GetBubblePath(Center,0.f,false);
            FWidgetPath EventPath(BubblePath);
            for (const auto& Entry : BubblePath) Hit |= Entry.Widget == Button->GetCachedWidget();
            TestTrue(TEXT("Pointer reaches actual slot button"), Hit);
            const auto SButton = Button->GetCachedWidget();
            const FPointerEvent Move(0,Center,Center,TSet<FKey>(),EKeys::Invalid,0.f,FModifierKeysState());
            SButton->OnMouseEnter(Geometry,Move);
            TSet<FKey> Keys; Keys.Add(EKeys::LeftMouseButton);
            const FPointerEvent Down(0,Center,Center,Keys,EKeys::LeftMouseButton,0.f,FModifierKeysState());
            FSlateApplication::Get().RoutePointerDownEvent(EventPath,Down);
            const FPointerEvent Up(0,Center,Center,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState());
            FSlateApplication::Get().RoutePointerUpEvent(EventPath,Up); SButton->OnMouseLeave(Move);
            TestTrue(TEXT("Pointer click starts pan"), Desk->IsPreparationPageOpen());
            Slate->Tick(FGeometry(),0.,.85f);
            if (I == 0 && Resolution.Equals(FVector2D(1920, 1080)))
            {
                Draw();
                TArray<FColor> EmptyPixels;
                Target->GameThread_GetRenderTargetResource()->ReadPixels(EmptyPixels);
                const FString EmptyFile = FPaths::ProjectSavedDir() /
                    TEXT("Automation/CommissionDeskPan/Sheet_NoSelection_1920x1080.bmp");
                TestTrue(TEXT("Disabled confirmation button rendered evidence saved"),
                    FFileHelper::CreateBitmap(*EmptyFile, 1920, 1080, EmptyPixels.GetData()));
            }
            Cast<UPreparationSelectionWidgetBase>(Page)->SelectPreparation(0);
            Draw();
            Cast<UPreparationSelectionWidgetBase>(Page)->UpdateScrollThumb();
            if (I == 0)
            {
                auto* List = Cast<UScrollBox>(Page->GetWidgetFromName(TEXT("Scroll_Preparations")));
                auto* Rail = Cast<UImage>(Page->GetWidgetFromName(TEXT("Image_PreparationScrollTrack")));
                auto* Thumb = Cast<UImage>(Page->GetWidgetFromName(TEXT("Image_PreparationScrollThumb")));
                const auto* RailSlot = Rail ? Cast<UCanvasPanelSlot>(Rail->Slot) : nullptr;
                const auto* ThumbSlot = Thumb ? Cast<UCanvasPanelSlot>(Thumb->Slot) : nullptr;
                if (!List || !RailSlot || !ThumbSlot) return false;
                const float ExpectedHeight = FMath::Clamp(RailSlot->GetSize().Y * List->GetViewFraction(),
                    120.f, RailSlot->GetSize().Y);
                TestTrue(TEXT("Scrollbar thumb reflects visible list fraction"),
                    FMath::IsNearlyEqual(ThumbSlot->GetSize().Y, ExpectedHeight, 1.f));
                UE_LOG(LogTemp, Display, TEXT("Preparation scrollbar: view fraction %.3f, end offset %.1f, thumb %.1f / rail %.1f"),
                    List->GetViewFraction(), List->GetScrollOffsetOfEnd(), ThumbSlot->GetSize().Y, RailSlot->GetSize().Y);
                Draw();
            }
            for (int32 J=1; J<=3; ++J)
            {
                auto* Slot = Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(FName(*FString::Printf(TEXT("PreparationSlot_%d"),J)));
                const auto G = Slot->GetCachedGeometry();
                const auto A = G.LocalToAbsolute(FVector2D::ZeroVector), B = G.LocalToAbsolute(G.GetLocalSize());
                TestTrue(TEXT("All three slots retained inside clipped view"), A.X >= Min.X-1 && B.X <= Max.X+1 && A.Y >= Min.Y-1 && B.Y <= Max.Y+1);
            }
            const auto P = Page->GetCachedGeometry();
            TestTrue(TEXT("Full selection sheet inside view"), P.LocalToAbsolute(FVector2D::ZeroVector).X >= Min.X && P.LocalToAbsolute(P.GetLocalSize()).X <= Max.X+1);
            if (I==0)
            {
                TArray<FColor> Pixels; Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
                const FString File = FPaths::ProjectSavedDir()/TEXT("Automation/CommissionDeskPan")/FString::Printf(TEXT("Sheet_%dx%d.bmp"),int32(Resolution.X),int32(Resolution.Y));
                TestTrue(TEXT("Rendered evidence saved"), FFileHelper::CreateBitmap(*File,int32(Resolution.X),int32(Resolution.Y),Pixels.GetData()));
            }
            const FKeyEvent Escape(EKeys::Escape,FModifierKeysState(),0,false,0,0);
            TestTrue(TEXT("Esc closes rendered sheet"), Slate->OnPreviewKeyDown(FGeometry(),Escape).IsEventHandled());
            Slate->Tick(FGeometry(),0.,.85f); Draw();
        }
        FSlateApplication::Get().UnregisterVirtualWindow(Window);
    }
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskMigrationGuardTest,
    "Dispatch.Widget.CommissionDispatch.DeskMigrationGuard", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskMigrationGuardTest::RunTest(const FString&)
{
    auto* Root = NewObject<UCanvasPanel>();
    TestFalse(TEXT("Missing original hierarchy rejected"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    auto* Preparation = NewObject<UCanvasPanel>(Root, TEXT("Canvas_PreparationPlaceholders"));
    auto* ParentSlot = Root->AddChildToCanvas(Preparation);
    ParentSlot->SetAnchors(FAnchors(0,0,1,1)); ParentSlot->SetOffsets(FMargin(0));
    auto* Row = NewObject<UHorizontalBox>(Root, TEXT("Box_PreparationSlots"));
    auto* RowSlot = Preparation->AddChildToCanvas(Row); RowSlot->SetPosition(FVector2D(871,623)); RowSlot->SetSize(FVector2D(671,217));
    for (int I=0; I<3; ++I) Row->AddChild(NewObject<UPreparationSlotWidgetBase>(Root));
    TestTrue(TEXT("Known safe layout accepted"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    RowSlot->SetPosition(FVector2D(100,623));
    TestFalse(TEXT("Slots clipped after pan rejected"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    RowSlot->SetPosition(FVector2D(871,623)); Row->RemoveChildAt(2);
    TestFalse(TEXT("Missing third slot rejected"), UCommissionDeskPanCommandlet::ValidateOriginalLayout(Root));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommissionDeskDesignerTest,
    "Dispatch.Widget.CommissionDispatch.DesignerFullDesk", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FCommissionDeskDesignerTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk(); if (!Desk) return false;
    Desk->SetDesignerFlags(EWidgetDesignFlags::Designing);
    const auto Slate = Desk->TakeWidget();
    TestNull(TEXT("Obsolete background removed from authored tree"), Desk->GetWidgetFromName(TEXT("Image_BackgroundDesk")));
    auto* Size = Cast<USizeBox>(Desk->GetWidgetFromName(TEXT("Size_DeskViewport")));
    if (!Size) return false;
    TestEqual(TEXT("Designer spans full desk"), Size->GetWidthOverride(), 3240.f);
    TestTrue(TEXT("Designer does not clip the desk"), Size->GetClipping() == EWidgetClipping::Inherit);
    auto* Runtime = MakeDesk(); if (!Runtime) return false;
    const auto RuntimeSlate = Runtime->TakeWidget();
    auto* RuntimeSize = Cast<USizeBox>(Runtime->GetWidgetFromName(TEXT("Size_DeskViewport")));
    if (!RuntimeSize) return false;
    TestEqual(TEXT("Runtime remains fixed width"), RuntimeSize->GetWidthOverride(), 1920.f);
    TestTrue(TEXT("Runtime always clips"), RuntimeSize->GetClipping() == EWidgetClipping::ClipToBoundsAlways);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPreparationRemoveInkTest,
    "Dispatch.Widget.CommissionDispatch.RemovePreparation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPreparationRemoveInkTest::RunTest(const FString&)
{
    auto* Desk = MakeDesk();
    if (!Desk) return false;
    auto* Commission = NewObject<UCommissionDefinition>(); Commission->CommissionID = TEXT("Remove.Commission"); Commission->MaxPreparationSlots = 3;
    auto* NPC = NewObject<UNPCDefinition>(); NPC->NPCID = TEXT("Remove.NPC");
    FCommissionPreparationViewData A, B;
    A.Preparation.Type = B.Preparation.Type = ECommissionPreparationType::Item;
    A.Preparation.ContentID = TEXT("Remove.A"); B.Preparation.ContentID = TEXT("Remove.B");
    A.DisplayName = FText::FromString(TEXT("绷带")); B.DisplayName = FText::FromString(TEXT("口粮"));
    Desk->InitializePreviewDraft(Commission, NPC, {A, B});
    const auto Slate = Desk->TakeWidget();
    auto* Slot = Cast<UPreparationSlotWidgetBase>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("PreparationSlot_1")));
    auto* Remove = Slot ? Cast<UButton>(Slot->GetWidgetFromName(TEXT("Button_ClearPreparation"))) : nullptr;
    if (!TestNotNull(TEXT("Filled card provides a remove button"), Remove)) return false;
    TestTrue(TEXT("Empty card hides remove"), Remove->GetVisibility() == ESlateVisibility::Collapsed);
    Desk->SelectPreparationSlot(0); Desk->ChoosePreviewPreparation(0);
    Desk->SelectPreparationSlot(1); Desk->ChoosePreviewPreparation(1);
    TestTrue(TEXT("Only filled card shows remove"), Remove->GetVisibility() == ESlateVisibility::Visible);
    auto Window = SNew(SVirtualWindow).Size(FVector2D(1920,1080)); Window->SetContent(Slate);
    FHittestGrid Grid; FWidgetRenderer Renderer(true);
    auto* Target = FWidgetRenderer::CreateTargetFor(FVector2D(1920,1080), TF_Bilinear, true);
    Renderer.DrawWindow(Target, Grid, Window, 1.f, FVector2D(1920,1080), 0.f); FlushRenderingCommands();
    const auto Geometry = Remove->GetCachedGeometry(); const auto Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize()*.5f);
    auto Bubble = Grid.GetBubblePath(Center, 0.f, false); FWidgetPath Path(Bubble);
    bool Hit = false; for (const auto& Entry : Bubble) Hit |= Entry.Widget == Remove->GetCachedWidget();
    if (!TestTrue(TEXT("Cross is independently clickable above card"), Hit)) return false;
    TArray<FColor> Pixels; Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
    const FString File = FPaths::ProjectSavedDir() / TEXT("Automation/CommissionDeskPan/RemovePreparation_1920x1080.bmp");
    FFileHelper::CreateBitmap(*File, 1920, 1080, Pixels.GetData());
    const FPointerEvent Move(0,Center,Center,TSet<FKey>(),EKeys::Invalid,0.f,FModifierKeysState());
    Remove->GetCachedWidget()->OnMouseEnter(Geometry, Move);
    TSet<FKey> Keys; Keys.Add(EKeys::LeftMouseButton);
    FSlateApplication::Get().RoutePointerDownEvent(Path, FPointerEvent(0,Center,Center,Keys,EKeys::LeftMouseButton,0.f,FModifierKeysState()));
    FSlateApplication::Get().RoutePointerUpEvent(Path, FPointerEvent(0,Center,Center,TSet<FKey>(),EKeys::LeftMouseButton,0.f,FModifierKeysState()));
    TestFalse(TEXT("Cross clears only its slot"), Desk->GetPreviewDraftSlots()[0].IsValid());
    TestTrue(TEXT("Other item preserved"), Desk->GetPreviewDraftSlots()[1] == B.Preparation);
    TestEqual(TEXT("Other selected slot preserved"), Desk->GetSelectedPreparationSlotIndex(), 1);
    TestFalse(TEXT("Remove never opens delivery sheet"), Desk->IsPreparationPageOpen());
    TestTrue(TEXT("Cross disappears when empty"), Remove->GetVisibility() == ESlateVisibility::Collapsed);
    Desk->SelectPreparationSlot(2);
    TestTrue(TEXT("Removed item is available for another slot"), Desk->ChoosePreviewPreparation(0));
    TestTrue(TEXT("Confirm remains valid"), Desk->RequestPreviewDispatch());
    auto* Last = Cast<UPreparationSlotWidgetBase>(Desk->GetPage(ECommissionDispatchPageMode::Preparation)->FindPageWidget(TEXT("PreparationSlot_3")));
    auto* LastRemove = Cast<UButton>(Last->GetWidgetFromName(TEXT("Button_ClearPreparation")));
    LastRemove->OnClicked.Broadcast();
    TestTrue(TEXT("Confirmed draft cannot be edited by remove"), Desk->GetPreviewDraftSlots()[2] == A.Preparation);
    return true;
}
#endif

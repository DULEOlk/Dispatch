#include "CommissionCardEffectsCommandlet.h"
#include "WidgetBlueprint.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Animation/WidgetAnimation.h"
#include "Animation/MovieScene2DTransformTrack.h"
#include "Animation/MovieScene2DTransformSection.h"
#include "MovieScene.h"
#include "Tracks/MovieSceneFloatTrack.h"
#include "Tracks/MovieSceneColorTrack.h"
#include "Sections/MovieSceneFloatSection.h"
#include "Sections/MovieSceneColorSection.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/SavePackage.h"

int32 UCommissionCardEffectsCommandlet::Main(const FString& Params)
{
    auto* BP = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/Quest/WBP_CommissionCard.WBP_CommissionCard"));
    if (!BP || !BP->WidgetTree) return 1;
    BP->WidgetTree->ForEachWidget([](UWidget* W)
    {
        auto* Image = Cast<UImage>(W);
        UE_LOG(LogTemp, Display, TEXT("CardEffects Widget %s class=%s parent=%s brush=%s opacity=%g"),
            *W->GetName(), *W->GetClass()->GetName(), *GetNameSafe(W->GetParent()),
            Image ? *GetPathNameSafe(Image->GetBrush().GetResourceObject()) : TEXT("-"), W->GetRenderOpacity());
    });
    UWidgetAnimation* Hover = nullptr;
    UWidgetAnimation* Dim = nullptr;
    for (UWidgetAnimation* Anim : BP->Animations)
    {
        UE_LOG(LogTemp, Display, TEXT("CardEffects Animation %s duration=%g"), *Anim->GetName(), Anim->GetEndTime());
        for (const auto& B : Anim->AnimationBindings)
            UE_LOG(LogTemp, Display, TEXT("CardEffects Binding %s root=%d"), *B.WidgetName.ToString(), B.bIsRootWidget);
        if (Anim->GetFName() == TEXT("Anim_Hover")) Hover = Anim;
        if (Anim->GetFName() == TEXT("Anim_Dim")) Dim = Anim;
    }
    if (FParse::Param(*Params, TEXT("Verify")))
    {
        bool bValid = Hover && Dim;
        bool bShadowOpacity = false, bShadowTransform = false, bDimColor = false;
        if (Hover) for (const auto& B : Hover->AnimationBindings)
        {
            if (B.WidgetName != TEXT("Image_Shadow")) continue;
            bShadowOpacity = Hover->MovieScene->FindTrack<UMovieSceneFloatTrack>(B.AnimationGuid, TEXT("RenderOpacity")) != nullptr;
            bShadowTransform = Hover->MovieScene->FindTrack<UMovieScene2DTransformTrack>(B.AnimationGuid, TEXT("RenderTransform")) != nullptr;
        }
        if (Dim) for (const auto& B : Dim->AnimationBindings)
        {
            if (!B.bIsRootWidget) continue;
            auto* Track = Dim->MovieScene->FindTrack<UMovieSceneColorTrack>(B.AnimationGuid, TEXT("ColorAndOpacity"));
            if (!Track || Track->GetAllSections().Num() != 1) continue;
            auto* Section = Cast<UMovieSceneColorSection>(Track->GetAllSections()[0]);
            if (!Section) continue;
            float Start = 0, End = 0, Alpha = 0;
            Section->GetRedChannel().Evaluate(FFrameTime(0), Start);
            Section->GetRedChannel().Evaluate(Dim->MovieScene->GetTickResolution().AsFrameTime(0.15), End);
            Section->GetAlphaChannel().Evaluate(FFrameTime(0), Alpha);
            bDimColor = FMath::IsNearlyEqual(Start, 1.f) && FMath::IsNearlyEqual(End, .65f) && FMath::IsNearlyEqual(Alpha, 1.f);
        }
        bValid &= bShadowOpacity && bShadowTransform && bDimColor;
        UE_LOG(LogTemp, Display, TEXT("CardEffects VERIFY %s shadowOpacity=%d shadowTransform=%d dimRGB=%d"), bValid ? TEXT("PASS") : TEXT("FAIL"), bShadowOpacity, bShadowTransform, bDimColor);
        return bValid ? 0 : 1;
    }
    // Inspection is read-only and is the default.
    if (!FParse::Param(*Params, TEXT("Apply"))) return 0;
    auto* Shadow = Cast<UImage>(BP->WidgetTree->FindWidget(TEXT("Image_Shadow")));
    if (!Hover || !Shadow || !Shadow->GetBrush().GetResourceObject() || Dim)
    {
        UE_LOG(LogTemp, Error, TEXT("CardEffects requires existing hover and textured shadow, and no preexisting Anim_Dim; refusing overwrite"));
        return 1;
    }
    for (const auto& B : Hover->AnimationBindings)
        if (B.WidgetName == Shadow->GetFName()) return 1; // Preserve any hand-authored shadow tracks.

    const FString Filename = FPackageName::LongPackageNameToFilename(BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
    const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("CardEffects_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S"))) / TEXT("WBP_CommissionCard.uasset");
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Backup), true);
    if (IFileManager::Get().Copy(*Backup, *Filename, false) != COPY_OK) return 1;
    BP->Modify();
    Hover->Modify();
    Hover->MovieScene->Modify();
    const FFrameNumber HoverEnd = Hover->MovieScene->GetTickResolution().AsFrameNumber(Hover->GetEndTime());
    auto Keys = [](FMovieSceneFloatChannel& C, float Start, float End, FFrameNumber EndFrame)
    {
        C.SetDefault(Start);
        C.AddCubicKey(FFrameNumber(0), Start);
        C.AddCubicKey(EndFrame, End);
        C.AutoSetTangents();
    };
    const FGuid ShadowID = Hover->MovieScene->AddPossessable(Shadow->GetName(), Shadow->GetClass());
    FWidgetAnimationBinding ShadowBinding;
    ShadowBinding.WidgetName = Shadow->GetFName();
    ShadowBinding.AnimationGuid = ShadowID;
    Hover->AnimationBindings.Add(ShadowBinding);
    auto* OpacityTrack = Hover->MovieScene->AddTrack<UMovieSceneFloatTrack>(ShadowID);
    OpacityTrack->SetPropertyNameAndPath(TEXT("RenderOpacity"), TEXT("RenderOpacity"));
    auto* Opacity = CastChecked<UMovieSceneFloatSection>(OpacityTrack->CreateNewSection());
    OpacityTrack->AddSection(*Opacity);
    Opacity->SetRange(TRange<FFrameNumber>::All());
    Opacity->EvalOptions.CompletionMode = EMovieSceneCompletionMode::KeepState;
    Keys(Opacity->GetChannel(), .2f, .45f, HoverEnd);

    auto* TransformTrack = Hover->MovieScene->AddTrack<UMovieScene2DTransformTrack>(ShadowID);
    TransformTrack->SetPropertyNameAndPath(TEXT("RenderTransform"), TEXT("RenderTransform"));
    auto* Transform = CastChecked<UMovieScene2DTransformSection>(TransformTrack->CreateNewSection());
    TransformTrack->AddSection(*Transform);
    Transform->SetRange(TRange<FFrameNumber>::All());
    Transform->EvalOptions.CompletionMode = EMovieSceneCompletionMode::KeepState;
    Transform->SetMask(FMovieScene2DTransformMask(EMovieScene2DTransformChannel::TranslationY | EMovieScene2DTransformChannel::Scale));
    FWidgetTransform Base = Shadow->GetRenderTransform();
    Keys(Transform->Translation[1], Base.Translation.Y + 6.f, Base.Translation.Y + 20.f, HoverEnd);
    Keys(Transform->Scale[0], Base.Scale.X, Base.Scale.X * 1.05f, HoverEnd);
    Keys(Transform->Scale[1], Base.Scale.Y, Base.Scale.Y * 1.05f, HoverEnd);
    Shadow->Modify();
    Base.Translation.Y += 6.f;
    Shadow->SetRenderTransform(Base);
    Shadow->SetRenderOpacity(.2f);
    Shadow->SetVisibility(ESlateVisibility::HitTestInvisible);

    Dim = NewObject<UWidgetAnimation>(BP, TEXT("Anim_Dim"), RF_Transactional);
    Dim->SetDisplayLabel(TEXT("Anim_Dim"));
    Dim->MovieScene = NewObject<UMovieScene>(Dim, TEXT("MovieScene"), RF_Transactional);
    Dim->MovieScene->SetTickResolutionDirectly(FFrameRate(24000, 1));
    Dim->MovieScene->SetDisplayRate(FFrameRate(30, 1));
    const FFrameNumber DimEnd(3600);
    Dim->MovieScene->SetPlaybackRange(0, DimEnd.Value);
    const FGuid RootID = Dim->MovieScene->AddPossessable(BP->GetName(), UUserWidget::StaticClass());
    FWidgetAnimationBinding RootBinding;
    RootBinding.WidgetName = BP->GetFName();
    RootBinding.bIsRootWidget = true;
    RootBinding.AnimationGuid = RootID;
    Dim->AnimationBindings.Add(RootBinding);
    auto* ColorTrack = Dim->MovieScene->AddTrack<UMovieSceneColorTrack>(RootID);
    ColorTrack->SetPropertyNameAndPath(TEXT("ColorAndOpacity"), TEXT("ColorAndOpacity"));
    auto* Color = CastChecked<UMovieSceneColorSection>(ColorTrack->CreateNewSection());
    ColorTrack->AddSection(*Color);
    Color->SetRange(TRange<FFrameNumber>::All());
    Color->EvalOptions.CompletionMode = EMovieSceneCompletionMode::KeepState;
    Keys(Color->GetRedChannel(), 1.f, .65f, DimEnd);
    Keys(Color->GetGreenChannel(), 1.f, .65f, DimEnd);
    Keys(Color->GetBlueChannel(), 1.f, .65f, DimEnd);
    Color->GetAlphaChannel().SetDefault(1.f);
    BP->Animations.Add(Dim);
    BP->OnVariableAdded(Dim->GetFName());
    FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
    FKismetEditorUtilities::CompileBlueprint(BP);
    if (BP->Status == BS_Error) return 1;
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    Args.SaveFlags = SAVE_NoError;
    if (!UPackage::SavePackage(BP->GetOutermost(), BP, *Filename, Args)) return 1;
    UE_LOG(LogTemp, Display, TEXT("CardEffects SAVED; backup=%s"), *Backup);
    return 0;
}

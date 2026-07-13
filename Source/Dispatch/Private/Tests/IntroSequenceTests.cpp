#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Blueprint/UserWidget.h"
#include "Components/AudioComponent.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"
#include "Story/IntroSequenceActor.h"
#include "Story/IntroSlideshowWidget.h"
#include "Story/IntroTypes.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/IntroSequenceTestListener.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

namespace Dispatch::IntroTests
{
template <typename WidgetType>
static WidgetType* AssignWidget(UIntroSlideshowWidget* Widget, const FName PropertyName)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Widget->GetClass(), PropertyName);
	if (!Property || !WidgetType::StaticClass()->IsChildOf(Property->PropertyClass))
	{
		return nullptr;
	}

	WidgetType* BoundWidget = NewObject<WidgetType>(Widget);
	Property->SetObjectPropertyValue_InContainer(Widget, BoundWidget);
	return BoundWidget;
}

static int32 GetWidgetIntState(const UIntroSlideshowWidget* Widget, const FName PropertyName)
{
	const FIntProperty* Property = FindFProperty<FIntProperty>(Widget->GetClass(), PropertyName);
	return Property ? Property->GetPropertyValue_InContainer(Widget) : INDEX_NONE;
}

static UIntroSlideshowWidget* CreateWorldWidget(FAutomationTestBase& Test)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	Test.TestNotNull(TEXT("Typewriter test world exists"), World);
	return World ? CreateWidget<UIntroSlideshowWidget>(World, UIntroSlideshowWidget::StaticClass()) : nullptr;
}

static void AdvanceWorldTimers(UWorld* World, const float DeltaSeconds)
{
	++GFrameCounter;
	World->GetTimerManager().Tick(DeltaSeconds + KINDA_SMALL_NUMBER);
}

static EIntroSequenceState GetCurrentState(const AIntroSequenceActor* Actor)
{
	const FEnumProperty* StateProperty = FindFProperty<FEnumProperty>(Actor->GetClass(), TEXT("CurrentState"));
	if (!StateProperty)
	{
		return EIntroSequenceState::None;
	}

	const void* ValueAddress = StateProperty->ContainerPtrToValuePtr<void>(Actor);
	return static_cast<EIntroSequenceState>(StateProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(ValueAddress));
}

static int32 GetCurrentSlideIndex(const AIntroSequenceActor* Actor)
{
	const FIntProperty* IndexProperty = FindFProperty<FIntProperty>(Actor->GetClass(), TEXT("CurrentSlideIndex"));
	return IndexProperty ? IndexProperty->GetPropertyValue_InContainer(Actor) : 0;
}
static int32 GetCurrentCameraBeatIndex(const AIntroSequenceActor* Actor)
{
	const FIntProperty* IndexProperty = FindFProperty<FIntProperty>(Actor->GetClass(), TEXT("CurrentCameraBeatIndex"));
	return IndexProperty ? IndexProperty->GetPropertyValue_InContainer(Actor) : 0;
}

static UIntroSlideshowWidget* GetSlideshowWidget(const AIntroSequenceActor* Actor)
{
	const FObjectProperty* WidgetProperty = FindFProperty<FObjectProperty>(Actor->GetClass(), TEXT("SlideshowWidget"));
	return WidgetProperty ? Cast<UIntroSlideshowWidget>(WidgetProperty->GetObjectPropertyValue_InContainer(Actor)) : nullptr;
}

static AIntroSequenceActor* SpawnIntroActor(FAutomationTestBase& Test)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	Test.TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return nullptr;
	}

	AIntroSequenceActor* Actor = TestWorld->SpawnActor<AIntroSequenceActor>();
	Test.TestNotNull(TEXT("Intro sequence actor spawned"), Actor);
	if (Actor)
	{
		Actor->bAutoStart = false;
	}
	return Actor;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSlideSchemaTest,
	"Dispatch.Story.Intro.Schema",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSlideSchemaTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* BeatStruct = FIntroCameraBeat::StaticStruct();
	TestNotNull(TEXT("Intro camera beat data is reflected"), BeatStruct);
	if (!BeatStruct)
	{
		return false;
	}

	TestNotNull(TEXT("TargetOffset property exists"), FindFProperty<FStructProperty>(BeatStruct, TEXT("TargetOffset")));
	for (const TPair<FName, float>& PropertyAndMinimum : {
		TPair<FName, float>(TEXT("TargetScale"), 1.0f),
		TPair<FName, float>(TEXT("MoveDuration"), 0.0f),
		TPair<FName, float>(TEXT("HoldDuration"), 0.0f)})
	{
		const FFloatProperty* Property = FindFProperty<FFloatProperty>(BeatStruct, PropertyAndMinimum.Key);
		TestNotNull(FString::Printf(TEXT("%s exists"), *PropertyAndMinimum.Key.ToString()), Property);
		if (Property)
		{
			TestEqual(FString::Printf(TEXT("%s has the expected clamp minimum"), *PropertyAndMinimum.Key.ToString()),
				FCString::Atof(*Property->GetMetaData(TEXT("ClampMin"))), PropertyAndMinimum.Value);
		}
	}
	TestNotNull(TEXT("Beat caption property exists"), FindFProperty<FTextProperty>(BeatStruct, TEXT("Caption")));
	const FObjectProperty* BeatSoundProperty = FindFProperty<FObjectProperty>(BeatStruct, TEXT("BeatSound"));
	TestTrue(TEXT("BeatSound stores a USoundBase"), BeatSoundProperty && BeatSoundProperty->PropertyClass->IsChildOf(USoundBase::StaticClass()));

	const FIntroCameraBeat BeatDefaults;
	TestEqual(TEXT("Beat offset defaults to zero"), BeatDefaults.TargetOffset, FVector2D::ZeroVector);
	TestEqual(TEXT("Beat scale defaults to one"), BeatDefaults.TargetScale, 1.0f);
	TestEqual(TEXT("Beat move defaults to two seconds"), BeatDefaults.MoveDuration, 2.0f);
	TestEqual(TEXT("Beat hold defaults to two seconds"), BeatDefaults.HoldDuration, 2.0f);
	TestTrue(TEXT("Beat caption defaults to empty"), BeatDefaults.Caption.IsEmpty());
	TestNull(TEXT("Beat sound defaults to null"), BeatDefaults.BeatSound.Get());
	const UScriptStruct* SlideStruct = FIntroSlideData::StaticStruct();
	TestNotNull(TEXT("Intro slide data is reflected"), SlideStruct);
	if (!SlideStruct)
	{
		return false;
	}

	const FObjectProperty* IllustrationProperty = FindFProperty<FObjectProperty>(SlideStruct, TEXT("Illustration"));
	TestNotNull(TEXT("Illustration property exists"), IllustrationProperty);
	if (IllustrationProperty)
	{
		TestTrue(TEXT("Illustration stores a UTexture2D"), IllustrationProperty->PropertyClass->IsChildOf(UTexture2D::StaticClass()));
	}

	TestNotNull(TEXT("Caption property exists"), FindFProperty<FTextProperty>(SlideStruct, TEXT("Caption")));

	const FFloatProperty* HoldProperty = FindFProperty<FFloatProperty>(SlideStruct, TEXT("HoldDuration"));
	TestNotNull(TEXT("HoldDuration property exists"), HoldProperty);
	if (HoldProperty)
	{
		TestEqual(TEXT("HoldDuration clamp minimum is zero"), FCString::Atof(*HoldProperty->GetMetaData(TEXT("ClampMin"))), 0.0f);
	}

	const FObjectProperty* SoundProperty = FindFProperty<FObjectProperty>(SlideStruct, TEXT("SlideSound"));
	TestNotNull(TEXT("SlideSound property exists"), SoundProperty);
	if (SoundProperty)
	{
		TestTrue(TEXT("SlideSound stores a USoundBase"), SoundProperty->PropertyClass->IsChildOf(USoundBase::StaticClass()));
	}

	const FArrayProperty* CameraBeatsProperty = FindFProperty<FArrayProperty>(SlideStruct, TEXT("CameraBeats"));
	const FStructProperty* CameraBeatInner = CameraBeatsProperty ? CastField<FStructProperty>(CameraBeatsProperty->Inner) : nullptr;
	TestTrue(TEXT("CameraBeats is an array of FIntroCameraBeat"), CameraBeatInner && CameraBeatInner->Struct == BeatStruct);

	const FIntroSlideData Defaults;
	TestNull(TEXT("Illustration defaults to null"), Defaults.Illustration.Get());
	TestTrue(TEXT("Caption defaults to empty"), Defaults.Caption.IsEmpty());
	TestEqual(TEXT("HoldDuration defaults to four seconds"), Defaults.HoldDuration, 4.0f);
	TestNull(TEXT("SlideSound defaults to null"), Defaults.SlideSound.Get());

	const UEnum* StateEnum = StaticEnum<EIntroSequenceState>();
	TestNotNull(TEXT("Intro sequence state is reflected"), StateEnum);
	if (StateEnum)
	{
		const TArray<FString> ExpectedNames{TEXT("None"), TEXT("FadeIn"), TEXT("Hold"), TEXT("CameraMove"), TEXT("FadeOut"), TEXT("Finished")};
		for (int32 Index = 0; Index < ExpectedNames.Num(); ++Index)
		{
			TestEqual(FString::Printf(TEXT("State %d has the expected name"), Index), StateEnum->GetNameStringByIndex(Index), ExpectedNames[Index]);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSlideshowWidgetBehaviorTest,
	"Dispatch.Story.Intro.Widget.Behavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSlideshowWidgetBehaviorTest::RunTest(const FString& Parameters)
{
	const UClass* WidgetClass = UIntroSlideshowWidget::StaticClass();
	const FObjectPropertyBase* RootProperty = FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("Root_Intro"));
	const FObjectPropertyBase* ImageProperty = FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("Image_Illustration"));
	const FObjectPropertyBase* CaptionProperty = FindFProperty<FObjectPropertyBase>(WidgetClass, TEXT("Text_Caption"));
	TestTrue(TEXT("Root_Intro uses BindWidget"), RootProperty && RootProperty->HasMetaData(TEXT("BindWidget")));
	TestTrue(TEXT("Image_Illustration uses BindWidget"), ImageProperty && ImageProperty->HasMetaData(TEXT("BindWidget")));
	TestTrue(TEXT("Text_Caption uses BindWidgetOptional"), CaptionProperty && CaptionProperty->HasMetaData(TEXT("BindWidgetOptional")));
	const FBoolProperty* EnableTypewriterProperty = FindFProperty<FBoolProperty>(WidgetClass, TEXT("bEnableTypewriter"));
	const FFloatProperty* IntervalProperty = FindFProperty<FFloatProperty>(WidgetClass, TEXT("TypewriterInterval"));
	const FObjectProperty* TypewriterSoundProperty = FindFProperty<FObjectProperty>(WidgetClass, TEXT("TypewriterSound"));
	TestNotNull(TEXT("bEnableTypewriter is reflected"), EnableTypewriterProperty);
	TestNotNull(TEXT("TypewriterInterval is reflected"), IntervalProperty);
	TestTrue(TEXT("TypewriterSound stores a USoundBase"), TypewriterSoundProperty
		&& TypewriterSoundProperty->PropertyClass->IsChildOf(USoundBase::StaticClass()));
	const UIntroSlideshowWidget* WidgetDefaults = GetDefault<UIntroSlideshowWidget>();
	TestTrue(TEXT("Typewriter is enabled by default"), WidgetDefaults->bEnableTypewriter);
	TestEqual(TEXT("Typewriter interval defaults to 0.04 seconds"), WidgetDefaults->TypewriterInterval, 0.04f);
	TestNull(TEXT("Typewriter sound defaults to null"), WidgetDefaults->TypewriterSound.Get());
	if (IntervalProperty)
	{
		TestEqual(TEXT("Typewriter interval clamp is positive"), FCString::Atof(*IntervalProperty->GetMetaData(TEXT("ClampMin"))), 0.001f);
	}
	for (const FName FunctionName : {TEXT("SetCaption"), TEXT("SetIllustrationTransform")})
	{
		UFunction* Function = WidgetClass->FindFunctionByName(FunctionName);
		TestTrue(FString::Printf(TEXT("%s is BlueprintCallable"), *FunctionName.ToString()), Function && Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	UIntroSlideshowWidget* Widget = NewObject<UIntroSlideshowWidget>();
	TestNotNull(TEXT("Intro widget can be created"), Widget);
	if (!Widget)
	{
		return false;
	}

	UBorder* Root = Dispatch::IntroTests::AssignWidget<UBorder>(Widget, TEXT("Root_Intro"));
	UImage* Image = Dispatch::IntroTests::AssignWidget<UImage>(Widget, TEXT("Image_Illustration"));
	UTextBlock* Caption = Dispatch::IntroTests::AssignWidget<UTextBlock>(Widget, TEXT("Text_Caption"));
	TestNotNull(TEXT("Root can be injected"), Root);
	TestNotNull(TEXT("Image can be injected"), Image);
	TestNotNull(TEXT("Caption can be injected"), Caption);
	if (!Root || !Image || !Caption)
	{
		return false;
	}
	Widget->bEnableTypewriter = false;

	UTexture2D* Texture = NewObject<UTexture2D>();
	FIntroSlideData Slide;
	Slide.Illustration = Texture;
	Slide.Caption = FText::FromString(TEXT("Opening caption"));
	Widget->SetSlide(Slide);
	TestEqual(TEXT("SetSlide updates the illustration"), Image->GetBrush().GetResourceObject(), static_cast<UObject*>(Texture));
	TestEqual(TEXT("SetSlide updates the caption"), Caption->GetText().ToString(), FString(TEXT("Opening caption")));
	TestEqual(TEXT("Non-empty caption is visible without intercepting input"), Caption->GetVisibility(), ESlateVisibility::HitTestInvisible);

	Slide.Caption = FText::GetEmpty();
	Widget->SetSlide(Slide);
	TestEqual(TEXT("Empty caption is collapsed"), Caption->GetVisibility(), ESlateVisibility::Collapsed);

	Widget->SetCaption(FText::FromString(TEXT("Beat caption")));
	TestEqual(TEXT("SetCaption updates beat text"), Caption->GetText().ToString(), FString(TEXT("Beat caption")));
	TestEqual(TEXT("SetCaption reveals beat text"), Caption->GetVisibility(), ESlateVisibility::HitTestInvisible);

	Widget->SetIllustrationTransform(FVector2D(120.0f, -45.0f), 1.5f);
	TestEqual(TEXT("Camera transform applies translation"), Image->GetRenderTransform().Translation, FVector2D(120.0f, -45.0f));
	TestEqual(TEXT("Camera transform applies uniform scale"), Image->GetRenderTransform().Scale, FVector2D(1.5f, 1.5f));
	TestEqual(TEXT("Camera transform uses the image center pivot"), Image->GetRenderTransformPivot(), FVector2D(0.5f, 0.5f));

	Widget->SetVisualOpacity(0.0f);
	TestEqual(TEXT("Visual fade keeps the root backdrop opaque"), Root->GetRenderOpacity(), 1.0f);
	TestEqual(TEXT("Visual fade hides the illustration"), Image->GetRenderOpacity(), 0.0f);
	TestEqual(TEXT("Visual fade hides the caption"), Caption->GetRenderOpacity(), 0.0f);

	Widget->SetVisualOpacity(2.0f);
	TestEqual(TEXT("Illustration opacity is clamped to one"), Image->GetRenderOpacity(), 1.0f);
	TestEqual(TEXT("Caption opacity is clamped to one"), Caption->GetRenderOpacity(), 1.0f);
	Widget->ClearSlide();
	TestNull(TEXT("ClearSlide clears the illustration"), Image->GetBrush().GetResourceObject());
	TestTrue(TEXT("ClearSlide clears the caption"), Caption->GetText().IsEmpty());
	TestEqual(TEXT("ClearSlide collapses the caption"), Caption->GetVisibility(), ESlateVisibility::Collapsed);
	TestEqual(TEXT("ClearSlide keeps the root backdrop opaque"), Root->GetRenderOpacity(), 1.0f);
	TestEqual(TEXT("ClearSlide hides the illustration"), Image->GetRenderOpacity(), 0.0f);
	TestEqual(TEXT("ClearSlide hides the caption"), Caption->GetRenderOpacity(), 0.0f);
	TestEqual(TEXT("ClearSlide resets camera translation"), Image->GetRenderTransform().Translation, FVector2D::ZeroVector);
	TestEqual(TEXT("ClearSlide resets camera scale"), Image->GetRenderTransform().Scale, FVector2D(1.0f, 1.0f));

	UIntroSlideshowWidget* UnboundWidget = NewObject<UIntroSlideshowWidget>();
	UnboundWidget->SetSlide(Slide);
	UnboundWidget->SetVisualOpacity(0.5f);
	UnboundWidget->ClearSlide();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSlideshowWidgetTypewriterTest,
	"Dispatch.Story.Intro.Widget.Typewriter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSlideshowWidgetTypewriterTest::RunTest(const FString& Parameters)
{
	UIntroSlideshowWidget* Widget = Dispatch::IntroTests::CreateWorldWidget(*this);
	TestNotNull(TEXT("World-backed intro widget exists"), Widget);
	if (!Widget)
	{
		return false;
	}
	UWorld* World = Widget->GetWorld();
	TestNotNull(TEXT("Typewriter widget has a world"), World);
	if (!World)
	{
		return false;
	}

	UTextBlock* Caption = Dispatch::IntroTests::AssignWidget<UTextBlock>(Widget, TEXT("Text_Caption"));
	TestNotNull(TEXT("Caption can be injected"), Caption);
	if (!Caption)
	{
		return false;
	}

	const FObjectProperty* TypewriterAudioProperty = FindFProperty<FObjectProperty>(
		Widget->GetClass(), TEXT("TypewriterAudioComponent"));
	TestNotNull(TEXT("Typewriter audio uses a retained component"), TypewriterAudioProperty);
	if (!TypewriterAudioProperty)
	{
		return false;
	}

	USoundWaveProcedural* FirstTypewriterSound = NewObject<USoundWaveProcedural>(Widget);
	Widget->TypewriterSound = FirstTypewriterSound;
	Widget->SetCaption(FText::FromString(TEXT("AB")));
	UAudioComponent* FirstTypewriterAudio = Cast<UAudioComponent>(
		TypewriterAudioProperty->GetObjectPropertyValue_InContainer(Widget));
	TestNotNull(TEXT("A caption starts one retained audio component"), FirstTypewriterAudio);
	TestTrue(TEXT("The caption sound is playing while its text continues"),
		FirstTypewriterAudio && FirstTypewriterAudio->IsPlaying());
	USoundWaveProcedural* PendingTypewriterSound = NewObject<USoundWaveProcedural>(Widget);
	Widget->TypewriterSound = PendingTypewriterSound;
	Widget->UpdateTypewriterText();
	UAudioComponent* SecondTypewriterAudio = Cast<UAudioComponent>(
		TypewriterAudioProperty->GetObjectPropertyValue_InContainer(Widget));
	TestEqual(TEXT("Later characters do not spawn another audio component"), SecondTypewriterAudio, FirstTypewriterAudio);
	if (FirstTypewriterAudio)
	{
		TestEqual(TEXT("Later characters do not replace the caption sound"),
			FirstTypewriterAudio->Sound.Get(), static_cast<USoundBase*>(FirstTypewriterSound));
	}
	Widget->ClearSlide();
	if (FirstTypewriterAudio)
	{
		TestTrue(TEXT("Clearing the caption does not interrupt its sound tail"), FirstTypewriterAudio->IsPlaying());
		FirstTypewriterAudio->Stop();
	}
	Widget->TypewriterSound = PendingTypewriterSound;
	Widget->SetCaption(FText::FromString(TEXT("CD")));
	UAudioComponent* NextCaptionAudio = Cast<UAudioComponent>(
		TypewriterAudioProperty->GetObjectPropertyValue_InContainer(Widget));
	TestNotNull(TEXT("A later caption can start its own sound after the previous sound ends"), NextCaptionAudio);
	if (NextCaptionAudio)
	{
		TestEqual(TEXT("The later caption uses the currently configured sound"),
			NextCaptionAudio->Sound.Get(), static_cast<USoundBase*>(PendingTypewriterSound));
		NextCaptionAudio->Stop();
	}
	Widget->ClearSlide();
	Widget->TypewriterSound = nullptr;

	Widget->TypewriterInterval = 1.0f;
	Widget->SetCaption(FText::FromString(TEXT("A B")));
	TestEqual(TEXT("SetCaption reveals the first character immediately"), Caption->GetText().ToString(), FString(TEXT("A")));
	TestTrue(TEXT("SetCaption starts the typewriter timer"), Widget->IsTypewriterActive());
	Dispatch::IntroTests::AdvanceWorldTimers(World, 0.0f);

	Dispatch::IntroTests::AdvanceWorldTimers(World, Widget->TypewriterInterval);
	TestEqual(TEXT("The world timer reveals whitespace"), Caption->GetText().ToString(), FString(TEXT("A ")));
	TestTrue(TEXT("The timer remains active before completion"), Widget->IsTypewriterActive());

	Dispatch::IntroTests::AdvanceWorldTimers(World, Widget->TypewriterInterval);
	TestEqual(TEXT("The world timer reveals the next non-whitespace character"), Caption->GetText().ToString(), FString(TEXT("A B")));
	TestFalse(TEXT("Natural completion stops the typewriter timer"), Widget->IsTypewriterActive());

	Widget->SetCaption(FText::FromString(TEXT("XYZ")));
	TestEqual(TEXT("Replacement caption restarts from its first character"), Caption->GetText().ToString(), FString(TEXT("X")));
	TestTrue(TEXT("Replacement caption has an active timer"), Widget->IsTypewriterActive());
	Widget->SetCaption(FText::FromString(TEXT("MN")));
	TestEqual(TEXT("A second replacement starts from only its first character"), Caption->GetText().ToString(), FString(TEXT("M")));
	TestTrue(TEXT("A second replacement keeps one active reveal"), Widget->IsTypewriterActive());
	Dispatch::IntroTests::AdvanceWorldTimers(World, 0.0f);
	Dispatch::IntroTests::AdvanceWorldTimers(World, Widget->TypewriterInterval);
	TestEqual(TEXT("One timer interval appends exactly one replacement character"), Caption->GetText().ToString(), FString(TEXT("MN")));
	TestFalse(TEXT("Replacement completion stops the timer"), Widget->IsTypewriterActive());

	Widget->SetCaption(FText::FromString(FString::Chr(0xD83D) + FString::Chr(0xDE80) + TEXT("!")));
	TestEqual(TEXT("A surrogate pair is revealed as one display unit"), Caption->GetText().ToString(), FString::Chr(0xD83D) + FString::Chr(0xDE80));
	TestTrue(TEXT("The surrogate caption remains active until its final display unit"), Widget->IsTypewriterActive());

	Widget->ClearSlide();
	TestTrue(TEXT("ClearSlide removes typewriter text"), Caption->GetText().IsEmpty());
	TestFalse(TEXT("ClearSlide stops the typewriter timer"), Widget->IsTypewriterActive());
	Dispatch::IntroTests::AdvanceWorldTimers(World, Widget->TypewriterInterval);
	TestTrue(TEXT("A stale timer cannot restore a cleared caption"), Caption->GetText().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSlideshowWidgetImmediateTypewriterFallbackTest,
	"Dispatch.Story.Intro.Widget.TypewriterImmediateFallbacks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSlideshowWidgetImmediateTypewriterFallbackTest::RunTest(const FString& Parameters)
{
	UIntroSlideshowWidget* UnworldedWidget = NewObject<UIntroSlideshowWidget>();
	UTextBlock* UnworldedCaption = Dispatch::IntroTests::AssignWidget<UTextBlock>(UnworldedWidget, TEXT("Text_Caption"));
	TestNotNull(TEXT("Unworlded caption can be injected"), UnworldedCaption);
	if (!UnworldedCaption)
	{
		return false;
	}
	UnworldedWidget->SetCaption(FText::FromString(TEXT("Immediate")));
	TestEqual(TEXT("A widget without a world reveals the full caption"), UnworldedCaption->GetText().ToString(), FString(TEXT("Immediate")));
	TestFalse(TEXT("A widget without a world has no active typewriter"), UnworldedWidget->IsTypewriterActive());

	UIntroSlideshowWidget* WorldWidget = Dispatch::IntroTests::CreateWorldWidget(*this);
	UTextBlock* WorldCaption = WorldWidget
		? Dispatch::IntroTests::AssignWidget<UTextBlock>(WorldWidget, TEXT("Text_Caption"))
		: nullptr;
	TestNotNull(TEXT("Non-positive interval caption can be injected"), WorldCaption);
	if (!WorldWidget || !WorldCaption)
	{
		return false;
	}
	WorldWidget->TypewriterInterval = 0.0f;
	WorldWidget->SetCaption(FText::FromString(TEXT("No delay")));
	TestEqual(TEXT("A non-positive interval reveals the full caption"), WorldCaption->GetText().ToString(), FString(TEXT("No delay")));
	TestFalse(TEXT("A non-positive interval does not start a timer"), WorldWidget->IsTypewriterActive());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSequenceActorWaitsForCaptionTest,
	"Dispatch.Story.Intro.Actor.WaitsForCaption",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSequenceActorWaitsForCaptionTest::RunTest(const FString& Parameters)
{
	AIntroSequenceActor* Actor = Dispatch::IntroTests::SpawnIntroActor(*this);
	if (!Actor)
	{
		return false;
	}

	UWorld* TestWorld = Actor->GetWorld();
	APlayerController* PlayerController = TestWorld ? TestWorld->SpawnActor<APlayerController>() : nullptr;
	APawn* Pawn = TestWorld ? TestWorld->SpawnActor<APawn>() : nullptr;
	TestNotNull(TEXT("PlayerController spawned"), PlayerController);
	TestNotNull(TEXT("Pawn spawned"), Pawn);
	if (!PlayerController || !Pawn)
	{
		return false;
	}
	TestWorld->AddController(PlayerController);
	PlayerController->Possess(Pawn);

	Actor->Slides.SetNum(1);
	Actor->Slides[0].HoldDuration = 0.0f;
	Actor->WidgetClass = UIntroSlideshowWidget::StaticClass();
	Actor->FadeInDuration = 0.0f;
	Actor->FadeOutDuration = 0.0f;

	Actor->StartIntro();
	UIntroSlideshowWidget* Widget = Dispatch::IntroTests::GetSlideshowWidget(Actor);
	TestNotNull(TEXT("Slideshow widget exists"), Widget);
	if (!Widget)
	{
		return false;
	}

	UTextBlock* Caption = Dispatch::IntroTests::AssignWidget<UTextBlock>(Widget, TEXT("Text_Caption"));
	TestNotNull(TEXT("Caption can be injected"), Caption);
	if (!Caption)
	{
		return false;
	}

	Widget->SetCaption(FText::FromString(TEXT("ABC")));
	Actor->Tick(10.0f);
	TestEqual(TEXT("Expired hold waits for the active caption"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Hold);
	TestTrue(TEXT("Caption remains active after the hold expires"), Widget->IsTypewriterActive());

	for (int32 RevealCount = 0; RevealCount < 3 && Widget->IsTypewriterActive(); ++RevealCount)
	{
		Widget->UpdateTypewriterText();
	}
	TestFalse(TEXT("Caption reveal completes"), Widget->IsTypewriterActive());

	Actor->Tick(0.0f);
	TestEqual(TEXT("Completed caption lets the expired hold finish next tick"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Finished);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSequenceActorDefaultsTest,
	"Dispatch.Story.Intro.Actor.Defaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSequenceActorDefaultsTest::RunTest(const FString& Parameters)
{
	const UClass* ActorClass = AIntroSequenceActor::StaticClass();
	const AIntroSequenceActor* Defaults = GetDefault<AIntroSequenceActor>();
	TestNotNull(TEXT("SceneRoot exists"), Defaults->SceneRoot.Get());
	TestEqual(TEXT("SceneRoot is the root component"), Defaults->GetRootComponent(), static_cast<USceneComponent*>(Defaults->SceneRoot.Get()));
	TestNotNull(TEXT("MusicComponent exists"), Defaults->MusicComponent.Get());
	if (Defaults->MusicComponent)
	{
		TestFalse(TEXT("Music does not auto activate"), Defaults->MusicComponent->bAutoActivate);
		TestFalse(TEXT("Music does not spatialize"), Defaults->MusicComponent->bAllowSpatialization);
	}

	TestEqual(TEXT("FadeInDuration defaults to one second"), Defaults->FadeInDuration, 1.0f);
	TestEqual(TEXT("FadeOutDuration defaults to one second"), Defaults->FadeOutDuration, 1.0f);
	TestTrue(TEXT("Intro auto-starts by default"), Defaults->bAutoStart);
	for (const FName DurationName : {TEXT("FadeInDuration"), TEXT("FadeOutDuration")})
	{
		const FFloatProperty* DurationProperty = FindFProperty<FFloatProperty>(ActorClass, DurationName);
		TestNotNull(FString::Printf(TEXT("%s exists"), *DurationName.ToString()), DurationProperty);
		if (DurationProperty)
		{
			TestEqual(FString::Printf(TEXT("%s clamps at zero"), *DurationName.ToString()), FCString::Atof(*DurationProperty->GetMetaData(TEXT("ClampMin"))), 0.0f);
		}
	}

	TestTrue(TEXT("Actor can tick while an intro is active"), Defaults->PrimaryActorTick.bCanEverTick);
	TestFalse(TEXT("Actor tick starts disabled"), Defaults->PrimaryActorTick.bStartWithTickEnabled);
	for (const FName FunctionName : {TEXT("StartIntro"), TEXT("EndIntro")})
	{
		UFunction* Function = ActorClass->FindFunctionByName(FunctionName);
		TestNotNull(FString::Printf(TEXT("%s exists"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is BlueprintCallable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	const FMulticastDelegateProperty* FinishedProperty = FindFProperty<FMulticastDelegateProperty>(ActorClass, TEXT("OnIntroFinished"));
	TestNotNull(TEXT("OnIntroFinished exists"), FinishedProperty);
	if (FinishedProperty)
	{
		TestTrue(TEXT("OnIntroFinished is BlueprintAssignable"), FinishedProperty->HasAnyPropertyFlags(CPF_BlueprintAssignable));
	}
	TestEqual(TEXT("Initial state is None"), Dispatch::IntroTests::GetCurrentState(Defaults), EIntroSequenceState::None);
	TestEqual(TEXT("Initial slide index is invalid"), Dispatch::IntroTests::GetCurrentSlideIndex(Defaults), INDEX_NONE);
	TestEqual(TEXT("Initial camera beat index is invalid"), Dispatch::IntroTests::GetCurrentCameraBeatIndex(Defaults), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSequenceActorValidationTest,
	"Dispatch.Story.Intro.Actor.Validation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSequenceActorValidationTest::RunTest(const FString& Parameters)
{
	AIntroSequenceActor* Actor = Dispatch::IntroTests::SpawnIntroActor(*this);
	if (!Actor)
	{
		return false;
	}

	UIntroSequenceTestListener* Listener = NewObject<UIntroSequenceTestListener>();
	Actor->OnIntroFinished.AddDynamic(Listener, &UIntroSequenceTestListener::HandleIntroFinished);

	AddExpectedError(TEXT("no slides"), EAutomationExpectedErrorFlags::Contains, 1);
	Actor->StartIntro();
	TestEqual(TEXT("Empty configuration finishes safely"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Finished);
	TestFalse(TEXT("Empty configuration leaves Tick disabled"), Actor->IsActorTickEnabled());
	TestEqual(TEXT("Empty configuration broadcasts completion once"), Listener->BroadcastCount, 1);

	Actor->Slides.AddDefaulted();
	AddExpectedError(TEXT("WidgetClass"), EAutomationExpectedErrorFlags::Contains, 1);
	Actor->StartIntro();
	TestEqual(TEXT("Missing WidgetClass finishes safely"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Finished);
	TestFalse(TEXT("Missing WidgetClass leaves Tick disabled"), Actor->IsActorTickEnabled());
	TestEqual(TEXT("Missing WidgetClass broadcasts completion"), Listener->BroadcastCount, 2);

	Actor = Dispatch::IntroTests::SpawnIntroActor(*this);
	if (!Actor)
	{
		return false;
	}
	Listener = NewObject<UIntroSequenceTestListener>();
	Actor->OnIntroFinished.AddDynamic(Listener, &UIntroSequenceTestListener::HandleIntroFinished);
	Actor->Slides.AddDefaulted();
	Actor->WidgetClass = UIntroSlideshowWidget::StaticClass();
	AddExpectedError(TEXT("PlayerController"), EAutomationExpectedErrorFlags::Contains, 1);
	Actor->StartIntro();
	TestEqual(TEXT("Missing PlayerController finishes safely"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Finished);
	TestFalse(TEXT("Missing PlayerController leaves Tick disabled"), Actor->IsActorTickEnabled());
	TestEqual(TEXT("Missing PlayerController broadcasts completion"), Listener->BroadcastCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSequenceActorLifecycleTest,
	"Dispatch.Story.Intro.Actor.Lifecycle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSequenceActorLifecycleTest::RunTest(const FString& Parameters)
{
	AIntroSequenceActor* Actor = Dispatch::IntroTests::SpawnIntroActor(*this);
	if (!Actor)
	{
		return false;
	}

	UWorld* TestWorld = Actor->GetWorld();
	APlayerController* PlayerController = TestWorld ? TestWorld->SpawnActor<APlayerController>() : nullptr;
	APawn* Pawn = TestWorld ? TestWorld->SpawnActor<APawn>() : nullptr;
	TestNotNull(TEXT("PlayerController spawned"), PlayerController);
	TestNotNull(TEXT("Pawn spawned"), Pawn);
	if (!PlayerController || !Pawn)
	{
		return false;
	}
	TestWorld->AddController(PlayerController);
	PlayerController->Possess(Pawn);

	UIntroSequenceTestListener* Listener = NewObject<UIntroSequenceTestListener>();
	Actor->OnIntroFinished.AddDynamic(Listener, &UIntroSequenceTestListener::HandleIntroFinished);
	Actor->Slides.SetNum(2);
	Actor->Slides[0].HoldDuration = 0.25f;
	Actor->Slides[1].HoldDuration = 0.25f;
	Actor->Slides[0].CameraBeats.SetNum(2);
	Actor->Slides[0].CameraBeats[0].HoldDuration = 0.0f;
	Actor->Slides[0].CameraBeats[1].MoveDuration = 0.0f;
	Actor->Slides[0].CameraBeats[1].HoldDuration = 0.0f;
	Actor->WidgetClass = UIntroSlideshowWidget::StaticClass();
	Actor->FadeInDuration = 0.25f;
	Actor->FadeOutDuration = 0.25f;

	Actor->StartIntro();
	TestEqual(TEXT("StartIntro begins at the first slide"), Dispatch::IntroTests::GetCurrentSlideIndex(Actor), 0);
	TestEqual(TEXT("StartIntro enters FadeIn"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::FadeIn);
	TestTrue(TEXT("StartIntro enables Tick"), Actor->IsActorTickEnabled());
	TestTrue(TEXT("StartIntro blocks movement"), PlayerController->IsMoveInputIgnored());
	TestTrue(TEXT("StartIntro blocks turning"), PlayerController->IsLookInputIgnored());

	Actor->Tick(10.0f);
	TestEqual(TEXT("A large frame advances every slide to Finished"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Finished);
	TestEqual(TEXT("Completion clears the slide index"), Dispatch::IntroTests::GetCurrentSlideIndex(Actor), INDEX_NONE);
	TestFalse(TEXT("Completion disables Tick"), Actor->IsActorTickEnabled());
	TestFalse(TEXT("Completion restores movement"), PlayerController->IsMoveInputIgnored());
	TestFalse(TEXT("Completion restores turning"), PlayerController->IsLookInputIgnored());
	TestEqual(TEXT("Completion broadcasts exactly once"), Listener->BroadcastCount, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FIntroSequenceCameraBeatsTest,
	"Dispatch.Story.Intro.Actor.CameraBeats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FIntroSequenceCameraBeatsTest::RunTest(const FString& Parameters)
{
	AIntroSequenceActor* Actor = Dispatch::IntroTests::SpawnIntroActor(*this);
	if (!Actor)
	{
		return false;
	}

	UWorld* TestWorld = Actor->GetWorld();
	APlayerController* PlayerController = TestWorld ? TestWorld->SpawnActor<APlayerController>() : nullptr;
	APawn* Pawn = TestWorld ? TestWorld->SpawnActor<APawn>() : nullptr;
	if (!PlayerController || !Pawn)
	{
		return false;
	}
	TestWorld->AddController(PlayerController);
	PlayerController->Possess(Pawn);

	Actor->Slides.SetNum(1);
	FIntroSlideData& Slide = Actor->Slides[0];
	Slide.Caption = FText::FromString(TEXT("Unused slide caption"));
	Slide.CameraBeats.SetNum(2);
	Slide.CameraBeats[0].Caption = FText::FromString(TEXT("Knife"));
	Slide.CameraBeats[0].HoldDuration = 0.0f;
	Slide.CameraBeats[1].TargetOffset = FVector2D(200.0f, -100.0f);
	Slide.CameraBeats[1].TargetScale = 2.0f;
	Slide.CameraBeats[1].MoveDuration = 2.0f;
	Slide.CameraBeats[1].HoldDuration = 1.0f;
	Slide.CameraBeats[1].Caption = FText::FromString(TEXT("Corpse"));
	Actor->WidgetClass = UIntroSlideshowWidget::StaticClass();
	Actor->FadeInDuration = 0.0f;
	Actor->FadeOutDuration = 0.0f;

	Actor->StartIntro();
	UIntroSlideshowWidget* Widget = Dispatch::IntroTests::GetSlideshowWidget(Actor);
	TestNotNull(TEXT("Camera beat slideshow widget exists"), Widget);
	if (!Widget)
	{
		return false;
	}
	UImage* Image = Dispatch::IntroTests::AssignWidget<UImage>(Widget, TEXT("Image_Illustration"));
	UTextBlock* Caption = Dispatch::IntroTests::AssignWidget<UTextBlock>(Widget, TEXT("Text_Caption"));
	if (!Image || !Caption)
	{
		return false;
	}
	Widget->SetCaption(Slide.CameraBeats[0].Caption);
	Actor->Tick(10.0f);
	TestEqual(TEXT("Expired beat hold waits for its active caption"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Hold);
	TestEqual(TEXT("Waiting keeps the first beat active"), Dispatch::IntroTests::GetCurrentCameraBeatIndex(Actor), 0);
	TestTrue(TEXT("First beat caption remains active after its hold expires"), Widget->IsTypewriterActive());
	while (Widget->IsTypewriterActive())
	{
		Widget->UpdateTypewriterText();
	}
	Actor->Tick(0.0f);
	TestEqual(TEXT("Completed first beat caption advances without another hold"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::CameraMove);

	Actor->Tick(1.0f);
	TestEqual(TEXT("Halfway tick is moving the camera"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::CameraMove);
	TestEqual(TEXT("Current beat remains the source until arrival"), Dispatch::IntroTests::GetCurrentCameraBeatIndex(Actor), 0);
	TestEqual(TEXT("Camera translation reaches its eased midpoint"), Image->GetRenderTransform().Translation, FVector2D(100.0f, -50.0f));
	TestEqual(TEXT("Camera scale reaches its eased midpoint"), Image->GetRenderTransform().Scale, FVector2D(1.5f, 1.5f));
	TestEqual(TEXT("Source caption remains during movement"), Caption->GetText().ToString(), FString(TEXT("Knife")));

	Actor->Tick(1.0f);
	TestEqual(TEXT("Arrival enters target beat hold"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Hold);
	TestEqual(TEXT("Arrival activates the target beat"), Dispatch::IntroTests::GetCurrentCameraBeatIndex(Actor), 1);
	TestEqual(TEXT("Arrival applies target translation"), Image->GetRenderTransform().Translation, FVector2D(200.0f, -100.0f));
	TestEqual(TEXT("Arrival applies target scale"), Image->GetRenderTransform().Scale, FVector2D(2.0f, 2.0f));
	TestEqual(TEXT("Arrival starts the target caption"), Caption->GetText().ToString(), FString(TEXT("C")));

	Actor->Tick(10.0f);
	TestEqual(TEXT("Expired target beat hold waits for its active caption"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Hold);
	TestEqual(TEXT("Waiting keeps the target beat active"), Dispatch::IntroTests::GetCurrentCameraBeatIndex(Actor), 1);
	TestTrue(TEXT("Target beat caption remains active after its hold expires"), Widget->IsTypewriterActive());
	while (Widget->IsTypewriterActive())
	{
		Widget->UpdateTypewriterText();
	}
	Actor->Tick(0.0f);
	TestEqual(TEXT("Camera beat slide finishes normally"), Dispatch::IntroTests::GetCurrentState(Actor), EIntroSequenceState::Finished);
	return true;
}
#endif

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/StoryHUDMessageComponent.h"
#include "Components/TextBlock.h"
#include "Controller/DispatchPlayerController.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"
#include "Widget/PlayerHUDWidget.h"
#include "Widget/StoryHUDMessageWidget.h"

namespace Dispatch::StoryHUDMessageComponentTests
{
template <typename TObjectType>
static TObjectType* AssignObjectProperty(UObject* Owner, const FName PropertyName)
{
	FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(Owner->GetClass(), PropertyName);
	if (!Property || !Property->PropertyClass->IsChildOf(TObjectType::StaticClass()))
	{
		return nullptr;
	}

	TObjectType* Object = NewObject<TObjectType>(Owner);
	Property->SetObjectPropertyValue_InContainer(Owner, Object);
	return Object;
}

struct FHUDTestFixture
{
	ADispatchPlayerController* Controller = nullptr;
	UStoryHUDMessageComponent* Component = nullptr;
	UPlayerHUDWidget* HUD = nullptr;
	UStoryHUDMessageWidget* TutorialWidget = nullptr;
	UStoryHUDMessageWidget* BannerWidget = nullptr;
	UTextBlock* TutorialText = nullptr;
	UTextBlock* BannerText = nullptr;
};

static FHUDTestFixture CreateFixture()
{
	FHUDTestFixture Fixture;
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (!World)
	{
		return Fixture;
	}

	Fixture.Controller = World->SpawnActor<ADispatchPlayerController>();
	if (!Fixture.Controller)
	{
		return Fixture;
	}

	Fixture.Component = Fixture.Controller->FindComponentByClass<UStoryHUDMessageComponent>();
	Fixture.HUD = NewObject<UPlayerHUDWidget>(World);
	if (!Fixture.Component || !Fixture.HUD)
	{
		return Fixture;
	}

	Fixture.TutorialWidget =
		AssignObjectProperty<UStoryHUDMessageWidget>(Fixture.HUD, TEXT("TutorialCardWidget"));
	Fixture.BannerWidget =
		AssignObjectProperty<UStoryHUDMessageWidget>(Fixture.HUD, TEXT("StoryBannerWidget"));
	if (Fixture.TutorialWidget)
	{
		Fixture.TutorialText =
			AssignObjectProperty<UTextBlock>(Fixture.TutorialWidget, TEXT("Text_Message"));
	}
	if (Fixture.BannerWidget)
	{
		Fixture.BannerText =
			AssignObjectProperty<UTextBlock>(Fixture.BannerWidget, TEXT("Text_Message"));
	}

	if (FObjectPropertyBase* HUDProperty =
		FindFProperty<FObjectPropertyBase>(Fixture.Controller->GetClass(), TEXT("PlayerHUDWidget")))
	{
		HUDProperty->SetObjectPropertyValue_InContainer(Fixture.Controller, Fixture.HUD);
	}
	return Fixture;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDMessageComponentApiTest,
	"Dispatch.Story.HUDMessage.Component.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDMessageComponentApiTest::RunTest(const FString& Parameters)
{
	const UClass* ComponentClass = UStoryHUDMessageComponent::StaticClass();
	const UClass* ControllerClass = ADispatchPlayerController::StaticClass();

	for (const FName PropertyName :
		{TEXT("DefaultTutorialDuration"), TEXT("DefaultStoryBannerDuration"), TEXT("FadeOutDuration")})
	{
		TestNotNull(*FString::Printf(TEXT("Message component exposes %s"), *PropertyName.ToString()),
			ComponentClass->FindPropertyByName(PropertyName));
	}

	for (const FName FunctionName :
		{TEXT("ShowTutorialText"), TEXT("ShowStoryBanner"), TEXT("IsRequestPending"), TEXT("ClearMessages")})
	{
		const UFunction* Function = ComponentClass->FindFunctionByName(FunctionName);
		TestNotNull(*FString::Printf(TEXT("Message component exposes %s"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(TEXT("Message component entry points are Blueprint callable"),
				Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	const FObjectPropertyBase* ComponentProperty =
		FindFProperty<FObjectPropertyBase>(ControllerClass, TEXT("StoryHUDMessageComponent"));
	TestNotNull(TEXT("Player controller owns the story HUD message component"), ComponentProperty);
	if (ComponentProperty)
	{
		TestTrue(TEXT("Controller property uses StoryHUDMessageComponent"),
			ComponentProperty->PropertyClass->IsChildOf(UStoryHUDMessageComponent::StaticClass()));
		TestEqual(TEXT("Controller keeps the component in the story HUD category"),
			ComponentProperty->GetMetaData(TEXT("Category")), FString(TEXT("Story|HUD Message")));
	}
	TestNotNull(TEXT("Controller default object creates the component"),
		GetDefault<ADispatchPlayerController>()->StoryHUDMessageComponent.Get());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDMessageIndependentChannelsTest,
	"Dispatch.Story.HUDMessage.Component.IndependentChannels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDMessageIndependentChannelsTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryHUDMessageComponentTests;
	const FHUDTestFixture Fixture = CreateFixture();
	TestNotNull(TEXT("Fixture creates the message component"), Fixture.Component);
	TestNotNull(TEXT("Fixture creates the two message widgets"), Fixture.TutorialWidget);
	TestNotNull(TEXT("Fixture creates the banner widget"), Fixture.BannerWidget);
	if (!Fixture.Component || !Fixture.TutorialText || !Fixture.BannerText)
	{
		return false;
	}

	const int32 TutorialHandle =
		Fixture.Component->ShowTutorialText(FText::FromString(TEXT("移动、观察并奔跑")), 10.0f);
	const int32 BannerHandle =
		Fixture.Component->ShowStoryBanner(FText::FromString(TEXT("晚宴倒计时——七日")), nullptr, 10.0f);

	TestTrue(TEXT("Tutorial request starts"), TutorialHandle > 0);
	TestTrue(TEXT("Banner request starts independently"), BannerHandle > 0);
	TestTrue(TEXT("Tutorial remains pending"), Fixture.Component->IsRequestPending(TutorialHandle));
	TestTrue(TEXT("Banner remains pending"), Fixture.Component->IsRequestPending(BannerHandle));
	TestEqual(TEXT("Tutorial channel displays its own text"),
		Fixture.TutorialText->GetText().ToString(), FString(TEXT("移动、观察并奔跑")));
	TestEqual(TEXT("Banner channel displays its own text"),
		Fixture.BannerText->GetText().ToString(), FString(TEXT("晚宴倒计时——七日")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDMessageQueueTest,
	"Dispatch.Story.HUDMessage.Component.Queue",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDMessageQueueTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::StoryHUDMessageComponentTests;
	const FHUDTestFixture Fixture = CreateFixture();
	if (!Fixture.Component || !Fixture.TutorialText || !Fixture.Controller)
	{
		AddError(TEXT("Could not create the story HUD message queue fixture."));
		return false;
	}

	Fixture.Component->FadeOutDuration = 0.01f;
	const int32 FirstHandle =
		Fixture.Component->ShowTutorialText(FText::FromString(TEXT("第一条")), 0.01f);
	const int32 SecondHandle =
		Fixture.Component->ShowTutorialText(FText::FromString(TEXT("第二条")), 0.01f);

	TestEqual(TEXT("Second request queues without replacing the active text"),
		Fixture.TutorialText->GetText().ToString(), FString(TEXT("第一条")));
	TestTrue(TEXT("First request is pending"), Fixture.Component->IsRequestPending(FirstHandle));
	TestTrue(TEXT("Queued request is also pending"), Fixture.Component->IsRequestPending(SecondHandle));

	UWorld* World = Fixture.Controller->GetWorld();
	++GFrameCounter;
	World->GetTimerManager().Tick(0.02f + KINDA_SMALL_NUMBER);
	++GFrameCounter;
	World->GetTimerManager().Tick(0.02f + KINDA_SMALL_NUMBER);
	++GFrameCounter;
	World->GetTimerManager().Tick(0.02f + KINDA_SMALL_NUMBER);

	TestFalse(TEXT("First request completes after hold and fade"), Fixture.Component->IsRequestPending(FirstHandle));
	TestTrue(TEXT("Second request becomes active"), Fixture.Component->IsRequestPending(SecondHandle));
	TestEqual(TEXT("Queued text displays after the first request completes"),
		Fixture.TutorialText->GetText().ToString(), FString(TEXT("第二条")));
	return true;
}

#endif

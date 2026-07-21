#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Sound/SoundBase.h"
#include "Story/Flow/StoryStateTreeNodes.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryHUDMessageStateTreeApiTest,
	"Dispatch.Story.HUDMessage.StateTree.Api",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryHUDMessageStateTreeApiTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* TutorialTask = FStoryStateTreeShowTutorialTextTask::StaticStruct();
	const UScriptStruct* BannerTask = FStoryStateTreeShowEventBannerTask::StaticStruct();
	TestNotNull(TEXT("StateTree exposes the tutorial text task"), TutorialTask);
	TestNotNull(TEXT("StateTree exposes the event banner task"), BannerTask);
	TestEqual(TEXT("Tutorial task has the intended editor name"),
		TutorialTask->GetMetaData(TEXT("DisplayName")), FString(TEXT("Story: Show Tutorial Text")));
	TestEqual(TEXT("Banner task has the intended editor name"),
		BannerTask->GetMetaData(TEXT("DisplayName")), FString(TEXT("Story: Show Event Banner")));

	const UScriptStruct* TutorialData = FStoryStateTreeShowTutorialTextTaskInstanceData::StaticStruct();
	const UScriptStruct* BannerData = FStoryStateTreeShowEventBannerTaskInstanceData::StaticStruct();

	for (const UScriptStruct* DataStruct : {TutorialData, BannerData})
	{
		TestNotNull(TEXT("Message task exposes one Text parameter"),
			FindFProperty<FTextProperty>(DataStruct, TEXT("Text")));

		const FFloatProperty* DurationProperty =
			FindFProperty<FFloatProperty>(DataStruct, TEXT("DurationOverride"));
		TestNotNull(TEXT("Message task exposes an optional duration override"), DurationProperty);
		if (DurationProperty)
		{
			TestTrue(TEXT("Duration override is folded under advanced parameters"),
				DurationProperty->HasMetaData(TEXT("AdvancedDisplay")));
		}

		const FBoolProperty* WaitProperty =
			FindFProperty<FBoolProperty>(DataStruct, TEXT("bWaitForCompletion"));
		TestNotNull(TEXT("Message task exposes Wait For Completion"), WaitProperty);
		if (WaitProperty)
		{
			TestTrue(TEXT("Wait option is folded under advanced parameters"),
				WaitProperty->HasMetaData(TEXT("AdvancedDisplay")));
		}
	}

	const FObjectPropertyBase* SoundProperty =
		FindFProperty<FObjectPropertyBase>(BannerData, TEXT("Sound"));
	TestNotNull(TEXT("Event banner exposes one optional sound"), SoundProperty);
	if (SoundProperty)
	{
		TestTrue(TEXT("Event banner sound accepts USoundBase assets"),
			SoundProperty->PropertyClass->IsChildOf(USoundBase::StaticClass()));
	}

	const FStoryStateTreeShowTutorialTextTaskInstanceData TutorialDefaults;
	const FStoryStateTreeShowEventBannerTaskInstanceData BannerDefaults;
	TestEqual(TEXT("Tutorial uses the component duration by default"), TutorialDefaults.DurationOverride, 0.0f);
	TestEqual(TEXT("Banner uses the component duration by default"), BannerDefaults.DurationOverride, 0.0f);
	TestTrue(TEXT("Tutorial waits by default"), TutorialDefaults.bWaitForCompletion);
	TestTrue(TEXT("Banner waits by default"), BannerDefaults.bWaitForCompletion);
	return true;
}

#endif

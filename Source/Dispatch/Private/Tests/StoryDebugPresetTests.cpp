#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Engine/GameInstance.h"
#include "Story/Debug/StoryDebugPreset.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"

#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDebugPresetSchemaTest,
	"Dispatch.Story.Debug.Preset.SchemaAndDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDebugPresetSchemaTest::RunTest(const FString& Parameters)
{
	const UClass* PresetClass = UStoryDebugPreset::StaticClass();
	const UStoryDebugPreset* Defaults = GetDefault<UStoryDebugPreset>();
	TestNotNull(TEXT("Story debug preset class exists"), PresetClass);
	TestNotNull(TEXT("Story debug preset defaults exist"), Defaults);
	if (!PresetClass || !Defaults)
	{
		return false;
	}

	for (const FName PropertyName : {
		TEXT("StartDay"), TEXT("bSkipOpening"), TEXT("WorldTags"), TEXT("WorldValues"),
		TEXT("NamedResults"), TEXT("ConsumedIDs"), TEXT("CompletedStoryEventIDs"),
		TEXT("CompletedWorkIDs")})
	{
		const FProperty* Property = FindFProperty<FProperty>(PresetClass, PropertyName);
		TestNotNull(*FString::Printf(TEXT("%s exists"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(TEXT("Debug preset field is editable"), Property->HasAnyPropertyFlags(CPF_Edit));
		}
	}

	TestEqual(TEXT("Debug preset starts on day one by default"), Defaults->StartDay, 1);
	TestTrue(TEXT("Debug preset skips the opening by default"), Defaults->bSkipOpening);
	const FIntProperty* StartDayProperty = FindFProperty<FIntProperty>(PresetClass, TEXT("StartDay"));
	TestNotNull(TEXT("Start day is an integer"), StartDayProperty);
	if (StartDayProperty)
	{
		TestEqual(TEXT("Debug start day is clamped to the first day"),
			FCString::Atoi(*StartDayProperty->GetMetaData(TEXT("ClampMin"))), 1);
		TestEqual(TEXT("Debug start day is clamped to the last demo day"),
			FCString::Atoi(*StartDayProperty->GetMetaData(TEXT("ClampMax"))), 7);
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDebugDirectorApiTest,
	"Dispatch.Story.Debug.Director.ApiAndRouting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDebugDirectorApiTest::RunTest(const FString& Parameters)
{
	const UClass* DirectorClass = AStoryDirector::StaticClass();
	const AStoryDirector* Defaults = GetDefault<AStoryDirector>();
	TestNotNull(TEXT("Story director exists"), DirectorClass);
	TestNotNull(TEXT("Story director defaults exist"), Defaults);
	if (!DirectorClass || !Defaults)
	{
		return false;
	}

	for (const FName PropertyName : {TEXT("bEnableDebugStart"), TEXT("DebugPreset")})
	{
		const FProperty* Property = FindFProperty<FProperty>(DirectorClass, PropertyName);
		TestNotNull(*FString::Printf(TEXT("%s exists"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(TEXT("Debug start setting is editor assignable"), Property->HasAnyPropertyFlags(CPF_Edit));
			TestTrue(TEXT("Debug start setting is editor-only data"), Property->HasAnyPropertyFlags(CPF_EditorOnly));
		}
	}

	for (const FName FunctionName : {
		TEXT("IsDebugStartEnabled"), TEXT("ShouldSkipOpeningForDebug"), TEXT("StartDebugFromPreset")})
	{
		const UFunction* Function = DirectorClass->FindFunctionByName(FunctionName);
		TestNotNull(*FString::Printf(TEXT("%s is exposed"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(TEXT("Debug function is Blueprint callable"), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	TestFalse(TEXT("Normal play does not enable a debug start"), Defaults->bEnableDebugStart);
	AStoryDirector* Director = NewObject<AStoryDirector>();
	UStoryDebugPreset* Preset = NewObject<UStoryDebugPreset>();
	TestNotNull(TEXT("Test director exists"), Director);
	TestNotNull(TEXT("Test preset exists"), Preset);
	if (!Director || !Preset)
	{
		return false;
	}

	Director->bEnableDebugStart = true;
	Director->DebugPreset = Preset;
	TestTrue(TEXT("Assigned preset enables debug start"), Director->IsDebugStartEnabled());
	TestTrue(TEXT("Default preset skips the opening"), Director->ShouldSkipOpeningForDebug());

	Preset->bSkipOpening = false;
	TestTrue(TEXT("Preset remains an enabled debug start"), Director->IsDebugStartEnabled());
	TestFalse(TEXT("Preset can retain the normal opening"), Director->ShouldSkipOpeningForDebug());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryDebugPresetWorldStateTest,
	"Dispatch.Story.Debug.Preset.AppliesFreshWorldState",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryDebugPresetWorldStateTest::RunTest(const FString& Parameters)
{
	UGameInstance* GameInstance = NewObject<UGameInstance>();
	UStoryWorldStateSubsystem* State = NewObject<UStoryWorldStateSubsystem>(GameInstance);
	UStoryDebugPreset* Preset = NewObject<UStoryDebugPreset>();
	TestNotNull(TEXT("Story state exists"), State);
	TestNotNull(TEXT("Debug preset exists"), Preset);
	if (!State || !Preset)
	{
		return false;
	}

	const FGameplayTag OldTag =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.OpeningFinished"), false);
	const FGameplayTag PresetTag =
		FGameplayTag::RequestGameplayTag(TEXT("Story.Trigger.DayStarted"), false);
	TestTrue(TEXT("Test gameplay tags exist"), OldTag.IsValid() && PresetTag.IsValid());

	State->AddTag(OldTag);
	State->SetValue(TEXT("Old.Value"), 99);
	State->SetNamedResult(TEXT("Old.Result"), TEXT("Old"));
	State->MarkConsumed(TEXT("Old.Event"));
	State->ResetState();

	TestFalse(TEXT("Reset removes old tags"), State->HasTag(OldTag));
	TestEqual(TEXT("Reset removes old values"), State->GetValue(TEXT("Old.Value")), 0);
	TestTrue(TEXT("Reset removes old named results"), State->GetNamedResult(TEXT("Old.Result")).IsNone());
	TestFalse(TEXT("Reset removes old consumed IDs"), State->IsConsumed(TEXT("Old.Event")));

	Preset->WorldTags.AddTag(PresetTag);
	Preset->WorldValues.Add(TEXT("Faction.Trust"), 4);
	Preset->NamedResults.Add(TEXT("Quest.Result"), TEXT("Failed"));
	Preset->ConsumedIDs.Add(TEXT("Story.Day01.MailRead"));
	Preset->ApplyWorldState(State);

	TestTrue(TEXT("Preset applies tags"), State->HasTag(PresetTag));
	TestEqual(TEXT("Preset applies integer values"), State->GetValue(TEXT("Faction.Trust")), 4);
	TestEqual(TEXT("Preset applies named results"),
		State->GetNamedResult(TEXT("Quest.Result")), FName(TEXT("Failed")));
	TestTrue(TEXT("Preset applies consumed IDs"), State->IsConsumed(TEXT("Story.Day01.MailRead")));
	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Audio/LevelMusicManager.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLevelMusicManagerApiTest,
	"Dispatch.Audio.LevelMusicManager.ApiAndDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLevelMusicManagerApiTest::RunTest(const FString& Parameters)
{
	const UClass* ManagerClass = ALevelMusicManager::StaticClass();
	const ALevelMusicManager* Defaults = GetDefault<ALevelMusicManager>();
	TestNotNull(TEXT("Level music manager class exists"), ManagerClass);
	TestNotNull(TEXT("Level music manager defaults exist"), Defaults);
	if (!ManagerClass || !Defaults)
	{
		return false;
	}

	TestNotNull(TEXT("Scene root exists"), Defaults->SceneRoot.Get());
	TestEqual(TEXT("Scene root owns the actor hierarchy"), Defaults->GetRootComponent(),
		static_cast<USceneComponent*>(Defaults->SceneRoot.Get()));
	TestNotNull(TEXT("Music audio component exists"), Defaults->MusicComponent.Get());
	if (Defaults->MusicComponent)
	{
		TestFalse(TEXT("Music does not auto activate outside manager control"),
			Defaults->MusicComponent->bAutoActivate);
		TestFalse(TEXT("Level music is non-spatial"), Defaults->MusicComponent->bAllowSpatialization);
	}

	for (const FName FunctionName : {TEXT("SetMusicEnabled"), TEXT("IsMusicEnabled"), TEXT("GetPlaybackState")})
	{
		const UFunction* Function = ManagerClass->FindFunctionByName(FunctionName);
		TestNotNull(*FString::Printf(TEXT("%s is exposed to Blueprint"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(TEXT("Music control function is Blueprint callable"),
				Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	for (const FName PropertyName : {
		TEXT("Tracks"), TEXT("bAutoStart"), TEXT("InitialDelay"), TEXT("TimeBetweenTracks"),
		TEXT("Volume"), TEXT("FadeInDuration"), TEXT("FadeOutDuration"),
		TEXT("bAvoidImmediateRepeat")})
	{
		const FProperty* Property = FindFProperty<FProperty>(ManagerClass, PropertyName);
		TestNotNull(*FString::Printf(TEXT("%s property exists"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(TEXT("Music configuration is editor assignable"), Property->HasAnyPropertyFlags(CPF_Edit));
		}
	}

	TestFalse(TEXT("Generic level music waits for an explicit start by default"), Defaults->bAutoStart);
	TestEqual(TEXT("Initial delay defaults to zero"), Defaults->InitialDelay, 0.0f);
	TestEqual(TEXT("Track gap defaults to zero"), Defaults->TimeBetweenTracks, 0.0f);
	TestEqual(TEXT("Volume defaults to full"), Defaults->Volume, 1.0f);
	TestEqual(TEXT("Fade in defaults to one second"), Defaults->FadeInDuration, 1.0f);
	TestEqual(TEXT("Fade out defaults to one second"), Defaults->FadeOutDuration, 1.0f);
	TestTrue(TEXT("Immediate repeats are avoided by default"), Defaults->bAvoidImmediateRepeat);
	TestEqual(TEXT("Manager starts disabled"), Defaults->GetPlaybackState(), ELevelMusicPlaybackState::Disabled);
	TestFalse(TEXT("Manager starts with music disabled"), Defaults->IsMusicEnabled());
	TestFalse(TEXT("Manager never needs Actor Tick"), Defaults->PrimaryActorTick.bCanEverTick);

	for (const FName NumericPropertyName : {
		TEXT("InitialDelay"), TEXT("TimeBetweenTracks"), TEXT("Volume"),
		TEXT("FadeInDuration"), TEXT("FadeOutDuration")})
	{
		const FProperty* Property = FindFProperty<FProperty>(ManagerClass, NumericPropertyName);
		TestNotNull(*FString::Printf(TEXT("%s numeric property exists"), *NumericPropertyName.ToString()), Property);
		if (Property)
		{
			TestEqual(*FString::Printf(TEXT("%s clamps at zero"), *NumericPropertyName.ToString()),
				FCString::Atof(*Property->GetMetaData(TEXT("ClampMin"))), 0.0f);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FLevelMusicManagerSelectionTest,
	"Dispatch.Audio.LevelMusicManager.Selection.AvoidsImmediateRepeat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLevelMusicManagerSelectionTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("No tracks produces no selection"),
		ALevelMusicManager::ChooseTrackIndex(0, INDEX_NONE, true), INDEX_NONE);
	TestEqual(TEXT("One track remains selectable"),
		ALevelMusicManager::ChooseTrackIndex(1, 0, true), 0);

	for (int32 Attempt = 0; Attempt < 64; ++Attempt)
	{
		const int32 SelectedIndex = ALevelMusicManager::ChooseTrackIndex(4, 2, true);
		TestTrue(TEXT("Selection stays inside the playlist"), SelectedIndex >= 0 && SelectedIndex < 4);
		TestNotEqual(TEXT("Selection does not immediately repeat the previous track"), SelectedIndex, 2);
	}

	return true;
}

#endif

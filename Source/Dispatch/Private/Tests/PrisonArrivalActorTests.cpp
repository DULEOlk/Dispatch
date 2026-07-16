#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Story/PrisonArrival/PrisonArrivalSequenceActor.h"

#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPrisonArrivalSequenceActorApiTest,
	"Dispatch.Story.PrisonArrival.Actor.ApiAndDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPrisonArrivalSequenceActorApiTest::RunTest(const FString& Parameters)
{
	const UClass* ActorClass = APrisonArrivalSequenceActor::StaticClass();
	const APrisonArrivalSequenceActor* Defaults = GetDefault<APrisonArrivalSequenceActor>();
	TestNotNull(TEXT("Prison arrival actor class exists"), ActorClass);
	TestNotNull(TEXT("Prison arrival defaults exist"), Defaults);

	for (const FName FunctionName : {
		TEXT("StartSequence"), TEXT("AbortSequence"), TEXT("GetCurrentState"), TEXT("IsSequencePlaying"),
		TEXT("GetEscortMotionDuration")})
	{
		TestNotNull(*FString::Printf(TEXT("%s is exposed"), *FunctionName.ToString()),
			ActorClass->FindFunctionByName(FunctionName));
	}

	const FMulticastDelegateProperty* FinishedDelegate =
		FindFProperty<FMulticastDelegateProperty>(ActorClass, TEXT("OnSequenceFinished"));
	TestNotNull(TEXT("Sequence finished delegate exists"), FinishedDelegate);
	if (FinishedDelegate)
	{
		TestTrue(TEXT("Sequence finished delegate is Blueprint assignable"),
			FinishedDelegate->HasAnyPropertyFlags(CPF_BlueprintAssignable));
	}

	TestEqual(TEXT("Actor waits for the intro by default"),
		Defaults->GetCurrentState(), EPrisonArrivalState::WaitingForIntro);
	TestFalse(TEXT("Sequence is not playing by default"), Defaults->IsSequencePlaying());
	TestFalse(TEXT("Actor tick starts disabled"), Defaults->PrimaryActorTick.bStartWithTickEnabled);
	TestTrue(TEXT("Finished opening starts the level music manager by default"),
		Defaults->bStartLevelMusicOnFinish);

	APrisonArrivalSequenceActor* UnworldedActor = NewObject<APrisonArrivalSequenceActor>();
	TestFalse(TEXT("Sequence refuses to start without required world references"), UnworldedActor->StartSequence());
	TestEqual(TEXT("Failed start enters the aborted state"),
		UnworldedActor->GetCurrentState(), EPrisonArrivalState::Aborted);

	for (const FName PropertyName : {
		TEXT("IntroSequence"), TEXT("GuardNPC"), TEXT("WalkStartMarker"), TEXT("WalkEndMarker"),
		TEXT("CageMarker"), TEXT("CageCameraMarker"), TEXT("CageCloseSound"), TEXT("FootstepSound"),
		TEXT("StepDistance"), TEXT("WalkBobHeight"), TEXT("WalkBobSideAmount"),
		TEXT("WalkBobRollAmount"), TEXT("FootstepVolume"), TEXT("MorningBlackoutHoldDuration"),
		TEXT("GuardWalkStartMarker"), TEXT("GuardWalkEndMarker"), TEXT("GuardCageMarker"),
		TEXT("GuardWalkAnimation"), TEXT("GuardIdleAnimation"), TEXT("GuardFootstepSound"),
		TEXT("GuardFootstepVolume"), TEXT("GuardStepDistance"), TEXT("EscortGuardSubtitle"),
		TEXT("EscortGuardDialogueSound"), TEXT("GuardDialogueSound"), TEXT("bStartArrivalAtNight"),
		TEXT("bStartLevelMusicOnFinish")})
	{
		const FProperty* Property = FindFProperty<FProperty>(ActorClass, PropertyName);
		TestNotNull(*FString::Printf(TEXT("%s property exists"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestTrue(TEXT("Sequence configuration is editor assignable"), Property->HasAnyPropertyFlags(CPF_Edit));
		}
	}

	return true;
}

#endif

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Story/Navigation/StoryNavigationSubsystem.h"
#include "Story/Navigation/StoryNavigationTargetComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryNavigationRegistryTest,
	"Dispatch.Story.Navigation.Registry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryNavigationRegistryTest::RunTest(const FString& Parameters)
{
	UStoryNavigationSubsystem* Registry = NewObject<UStoryNavigationSubsystem>();
	AActor* TargetActor = NewObject<AActor>();
	UStoryNavigationTargetComponent* Target = NewObject<UStoryNavigationTargetComponent>(TargetActor);
	Target->TargetID = TEXT("Location.Mailbox.Main");

	Registry->RegisterTarget(Target);
	FVector Location = FVector::OneVector;
	TestTrue(TEXT("Registered target resolves"), Registry->ResolveTargetLocation(Target->TargetID, Location));
	TestEqual(TEXT("Resolved location belongs to target owner"), Location, TargetActor->GetActorLocation());

	Registry->UnregisterTarget(Target);
	TestFalse(TEXT("Unregistered target no longer resolves"), Registry->ResolveTargetLocation(Target->TargetID, Location));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryNavigationInvalidIDTest,
	"Dispatch.Story.Navigation.InvalidIDs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryNavigationInvalidIDTest::RunTest(const FString& Parameters)
{
	UStoryNavigationSubsystem* Registry = NewObject<UStoryNavigationSubsystem>();
	AActor* FirstActor = NewObject<AActor>();
	AActor* SecondActor = NewObject<AActor>();
	UStoryNavigationTargetComponent* Empty = NewObject<UStoryNavigationTargetComponent>(FirstActor);
	UStoryNavigationTargetComponent* First = NewObject<UStoryNavigationTargetComponent>(FirstActor);
	UStoryNavigationTargetComponent* Duplicate = NewObject<UStoryNavigationTargetComponent>(SecondActor);
	First->TargetID = TEXT("Location.Shared");
	Duplicate->TargetID = First->TargetID;

	Registry->RegisterTarget(Empty);
	FVector Location = FVector::ZeroVector;
	TestFalse(TEXT("Empty IDs are ignored"), Registry->ResolveTargetLocation(NAME_None, Location));

	Registry->RegisterTarget(First);
	AddExpectedError(TEXT("Duplicate story navigation TargetID"), EAutomationExpectedErrorFlags::Contains, 1);
	Registry->RegisterTarget(Duplicate);
	TestTrue(TEXT("Original target remains registered after duplicate"),
		Registry->ResolveTargetLocation(First->TargetID, Location));
	TestEqual(TEXT("Duplicate registration does not replace original"), Location, FirstActor->GetActorLocation());
	return true;
}

#endif

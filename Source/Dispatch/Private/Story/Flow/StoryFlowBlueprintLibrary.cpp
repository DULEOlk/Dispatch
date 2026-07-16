#include "Story/Flow/StoryFlowBlueprintLibrary.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Story/State/StoryWorldStateSubsystem.h"
#include "Story/StoryDirector.h"

AStoryDirector* UStoryFlowBlueprintLibrary::GetStoryDirector(const UObject* WorldContextObject)
{
	if (!WorldContextObject) return nullptr;
	return Cast<AStoryDirector>(UGameplayStatics::GetActorOfClass(WorldContextObject, AStoryDirector::StaticClass()));
}

bool UStoryFlowBlueprintLibrary::SubmitStorySignal(const UObject* WorldContextObject, const FGameplayTag Trigger, const FName SourceID, const FName ContextName, const int32 ContextValue)
{
	AStoryDirector* Director = GetStoryDirector(WorldContextObject);
	if (!Director) return false;
	FStorySignal Signal;
	Signal.Trigger = Trigger;
	Signal.SourceID = SourceID;
	Signal.ContextName = ContextName;
	Signal.ContextValue = ContextValue;
	return Director->SubmitStorySignal(Signal);
}

UStoryWorldStateSubsystem* UStoryFlowBlueprintLibrary::GetStoryWorldState(const UObject* WorldContextObject)
{
	if (!WorldContextObject || !GEngine) return nullptr;
	const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UStoryWorldStateSubsystem>() : nullptr;
}

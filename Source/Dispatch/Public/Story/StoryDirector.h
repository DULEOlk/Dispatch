#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story/State/StoryStateTypes.h"
#include "StoryDirector.generated.h"

class AStoryEventBase;
class UStoryEventRuleAsset;

USTRUCT(BlueprintType)
struct DISPATCH_API FStoryEventDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story Event")
	FName EventID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story Event")
	TSubclassOf<AStoryEventBase> EventClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story Event")
	bool bRunOnce = true;
};

UCLASS(Blueprintable)
class DISPATCH_API AStoryDirector : public AActor
{
	GENERATED_BODY()

public:
	AStoryDirector();

	/** 本关卡中可由 ID 启动的剧情事件。 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	TArray<FStoryEventDefinition> StoryEventDefinitions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Story")
	TArray<TSoftObjectPtr<UStoryEventRuleAsset>> EventRuleCatalog;

	/** 已完成的一次性剧情；后续可由存档系统恢复此数组。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Story")
	TArray<FName> CompletedStoryEventIDs;

	UFUNCTION(BlueprintCallable, Category = "Story")
	bool TryStartStoryEvent(FName EventID);

	UFUNCTION(BlueprintCallable, Category = "Story")
	bool SubmitStorySignal(const FStorySignal& Signal);

	UFUNCTION(BlueprintPure, Category = "Story")
	bool IsStoryEventCompleted(FName EventID) const;

	UFUNCTION(BlueprintCallable, Category = "Story")
	void MarkStoryEventCompleted(FName EventID);

	/** 仅供运行中的 StoryEvent 在完成时通知 Director。 */
	void NotifyStoryEventCompleted(AStoryEventBase* CompletedEvent);

private:
	const FStoryEventDefinition* FindStoryEventDefinition(FName EventID) const;

	/** 弱引用不会阻止事件销毁，同时用于阻止同 ID 并发播放。 */
	TMap<FName, TWeakObjectPtr<AStoryEventBase>> RunningStoryEvents;
};

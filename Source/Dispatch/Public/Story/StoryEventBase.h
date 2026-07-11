#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StoryEventBase.generated.h"

class AStoryDirector;

UCLASS(Abstract, Blueprintable)
class DISPATCH_API AStoryEventBase : public AActor
{
	GENERATED_BODY()

public:
	AStoryEventBase();

	/** 由 StoryDirector 在生成后调用，不向普通蓝图暴露。 */
	void InitializeStoryEvent(AStoryDirector* InStoryDirector, FName InEventID);

	UFUNCTION(BlueprintNativeEvent, Category = "Story")
	bool CanStartStoryEvent() const;
	virtual bool CanStartStoryEvent_Implementation() const;

	UFUNCTION(BlueprintNativeEvent, Category = "Story")
	void StartStoryEvent();
	virtual void StartStoryEvent_Implementation();

	UFUNCTION(BlueprintCallable, Category = "Story")
	void CompleteStoryEvent();

	UFUNCTION(BlueprintPure, Category = "Story")
	FName GetStoryEventID() const;

	UFUNCTION(BlueprintPure, Category = "Story")
	AStoryDirector* GetStoryDirector() const;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Story")
	FName StoryEventID = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Story")
	TObjectPtr<AStoryDirector> StoryDirector = nullptr;
};

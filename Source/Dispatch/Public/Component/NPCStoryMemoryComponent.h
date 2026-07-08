#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPCStoryMemoryComponent.generated.h"

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCStoryMemory
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Story")
	FName StoryID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Story")
	FText HookText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Story")
	FText StoryText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Story")
	int32 RequiredTrust = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Story")
	TArray<FName> RelatedTags;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCStoryMemoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCStoryMemoryComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Story")
	TArray<FNPCStoryMemory> KnownStories;

	UFUNCTION(BlueprintCallable, Category = "NPC|Story")
	FText GetAvailableHook(int32 CurrentTrust) const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Story")
	FText GetAvailableStory(int32 CurrentTrust) const;
};

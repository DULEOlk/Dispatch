#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NPCDialogueComponent.generated.h"

UENUM(BlueprintType)
enum class ENPCDialogueContext : uint8
{
	Greeting,
	ProactiveHook,
	StoryAccepted,
	StoryDeclined,
	AskOutside,
	AskPersonal,
	AskRecentEvent,
	NormalTalk,
	QuestOffer,
	CommissionAssigned,
	Busy,
	OnCommission,
	CommissionIntro,
	CommissionOpinion,
	SupplyResponse,
	ReturnReport,
	QuestFinished,
	Goodbye
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCDialogueLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	ENPCDialogueContext Context = ENPCDialogueContext::NormalTalk;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	FText Line;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UNPCDialogueComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNPCDialogueComponent();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	TArray<FNPCDialogueLine> DialogueLines;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	FName StoryDialogueTreeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	FName DailyDialogueTreeID = NAME_None;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "NPC|Dialogue")
	FName SceneInteractionDialogueTreeID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Dialogue")
	FName DefaultInteractionSetID = NAME_None;

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	FText GetDialogueLine(ENPCDialogueContext Context) const;

	UFUNCTION(BlueprintPure, Category = "NPC|Dialogue")
	FName GetStoryDialogueTreeID() const { return StoryDialogueTreeID; }

	UFUNCTION(BlueprintPure, Category = "NPC|Dialogue")
	FName GetDailyDialogueTreeID() const { return DailyDialogueTreeID; }

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	void SetSceneInteractionDialogueTreeID(FName DialogueTreeID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	void ClearSceneInteractionDialogueTreeID();

	UFUNCTION(BlueprintPure, Category = "NPC|Dialogue")
	FName GetSceneInteractionDialogueTreeID() const { return SceneInteractionDialogueTreeID; }

	UFUNCTION(BlueprintPure, Category = "NPC|Dialogue")
	FName GetInteractionDialogueTreeID() const;

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	void SetSceneInteractionSetID(FName InInteractionSetID);

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	void ClearSceneInteractionSetID();

	UFUNCTION(BlueprintPure, Category = "NPC|Dialogue")
	FName GetSceneInteractionSetID() const { return SceneInteractionSetID; }

	UFUNCTION(BlueprintPure, Category = "NPC|Dialogue")
	FName GetInteractionSetID() const;

private:
	UPROPERTY(Transient)
	FName SceneInteractionSetID = NAME_None;
};

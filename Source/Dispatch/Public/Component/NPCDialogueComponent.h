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

	UFUNCTION(BlueprintCallable, Category = "NPC|Dialogue")
	FText GetDialogueLine(ENPCDialogueContext Context) const;
};

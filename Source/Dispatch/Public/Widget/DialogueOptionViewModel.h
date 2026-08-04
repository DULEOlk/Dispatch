#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "DialogueOptionViewModel.generated.h"

enum class ENPCInteractionActionType : uint8;

UCLASS(BlueprintType)
class DISPATCH_API UDialogueOptionViewModel : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Option")
	FName OptionID;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Option")
	FText OptionText;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Option")
	ENPCInteractionActionType ActionType;

	UPROPERTY(BlueprintReadOnly, Category = "Dialogue|Option")
	bool bIsDialogueChoice;

	void SetFromInteractionOption(const struct FNPCInteractionOption& Option);
	void SetFromDialogueChoice(const struct FDialogueChoiceOption& Choice);
};

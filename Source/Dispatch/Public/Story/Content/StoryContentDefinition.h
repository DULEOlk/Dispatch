#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "StoryContentDefinition.generated.h"

class UTexture2D;

UENUM(BlueprintType)
enum class EStoryContentType : uint8
{
	Letter,
	Dialogue,
	NPC,
	Clue,
	Inference,
	Commission,
	Day
};

UINTERFACE(MinimalAPI)
class UStoryContentDefinition : public UInterface
{
	GENERATED_BODY()
};

class DISPATCH_API IStoryContentDefinition
{
	GENERATED_BODY()

public:
	virtual FName GetStoryContentID() const = 0;
	virtual FText GetStoryContentDisplayName() const = 0;
	virtual EStoryContentType GetStoryContentType() const = 0;
	virtual TSoftObjectPtr<UTexture2D> GetStoryContentIcon() const { return nullptr; }
	virtual void GetDirectStoryContentReferences(TArray<TSoftObjectPtr<UObject>>& OutReferences) const
	{
		OutReferences.Reset();
	}
	virtual bool ValidateStoryContent(TArray<FText>& OutErrors) const = 0;
};

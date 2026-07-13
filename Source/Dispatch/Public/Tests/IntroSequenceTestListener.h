#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IntroSequenceTestListener.generated.h"

UCLASS()
class DISPATCH_API UIntroSequenceTestListener : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 BroadcastCount = 0;

	UFUNCTION()
	void HandleIntroFinished()
	{
		++BroadcastCount;
	}
};

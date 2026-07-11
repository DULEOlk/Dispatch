#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "DayNightTestListener.generated.h"

UCLASS()
class DISPATCH_API UDayNightTestListener : public UObject
{
	GENERATED_BODY()

public:
	int32 ReceivedDay = 0;
	bool bReceivedIsDay = false;
	int32 BroadcastCount = 0;

	UFUNCTION()
	void HandleDayNightChanged(int32 NewCurrentDay, bool bNewIsDay)
	{
		ReceivedDay = NewCurrentDay;
		bReceivedIsDay = bNewIsDay;
		++BroadcastCount;
	}
};

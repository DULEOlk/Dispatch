#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "InteractInterface.generated.h"

class AActor;

UINTERFACE(MinimalAPI)
class UInteractInterface : public UInterface
{
	GENERATED_BODY()
};

class DISPATCH_API IInteractInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Interaction")
	FText GetInteractText() const;

	virtual void Interact(AActor* Interactor) = 0;

	static FText GetInteractTextFromObject(const UObject* Object);
	static void InteractWithObject(UObject* Object, AActor* Interactor = nullptr);
	static void Execute_Interact(UObject* Object, AActor* Interactor);
};
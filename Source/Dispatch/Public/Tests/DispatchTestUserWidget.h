#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Widget/LetterWidgetBase.h"
#include "DispatchTestUserWidget.generated.h"

UCLASS()
class DISPATCH_API UDispatchTestUserWidget : public UUserWidget
{
	GENERATED_BODY()
};

UCLASS()
class DISPATCH_API ADispatchTestPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void SetInputMode(const FInputModeDataBase& InData) override
	{
#if UE_ENABLE_DEBUG_DRAWING
		LastInputModeDebugName = InData.GetDebugDisplayName();
#endif
	}

	const FString& GetLastInputModeDebugName() const
	{
		return LastInputModeDebugName;
	}

private:
	FString LastInputModeDebugName;
};

UCLASS()
class DISPATCH_API UDispatchTestLetterWidget : public ULetterWidgetBase
{
	GENERATED_BODY()

public:
	void SetPlayerControllerForTest(APlayerController* InPlayerController)
	{
		TestPlayerController = InPlayerController;
	}

	void SetReturnWidgetActiveForTest(const bool bInReturnWidgetActive)
	{
		bReturnWidgetActive = bInReturnWidgetActive;
	}

	virtual APlayerController* GetOwningPlayer() const override
	{
		return TestPlayerController;
	}

	void ActivateInputModeForTest()
	{
		NativeConstruct();
	}

protected:
	virtual bool IsReturnWidgetActive() const override
	{
		return bReturnWidgetActive;
	}

private:
	APlayerController* TestPlayerController = nullptr;
	bool bReturnWidgetActive = false;
};

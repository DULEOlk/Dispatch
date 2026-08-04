#pragma once

#include "CoreMinimal.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "Blueprint/UserWidget.h"
#include "DialogueOptionEntryWidget.generated.h"

class UDialogueOptionViewModel;

UCLASS(Abstract)
class DISPATCH_API UDialogueOptionEntryWidget : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<class UButton> Button_Option;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<class UTextBlock> Text_Option;

	virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
	virtual void NativeOnEntryReleased() override;

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void ActivateOption();

protected:
	UFUNCTION()
	void OnOptionClicked();

	UPROPERTY(Transient)
	TObjectPtr<UDialogueOptionViewModel> CurrentViewModel;
};

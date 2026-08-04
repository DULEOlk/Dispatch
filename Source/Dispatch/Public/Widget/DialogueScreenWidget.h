#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DialogueScreenWidget.generated.h"

class UDialogueSubsystem;
class UDialogueOptionViewModel;
class UButton;
class UListView;
class UTextBlock;
class UPanelWidget;

UCLASS(Abstract)
class DISPATCH_API UDialogueScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_SpeakerName;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UTextBlock> Text_Dialogue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UListView> List_Options;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidget))
	TObjectPtr<UPanelWidget> Panel_Continue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> Button_Continue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
	TObjectPtr<UButton> Button_Close;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void SynchronizeFromSubsystem();

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void ShowLine(const FText& SpeakerName, const FText& Line);

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void ShowInteractionMenu(const TArray<struct FNPCInteractionOption>& Options);

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void ShowDialogueChoices(const TArray<struct FDialogueChoiceOption>& Choices);

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void HideDialogue();

	static bool ShouldDisplayCloseButton(const UDialogueSubsystem* DialogueSubsystem);

protected:
	UFUNCTION()
	void OnOptionClicked(UObject* Item);

	UFUNCTION()
	void OnContinueClicked();

	UFUNCTION()
	void OnCloseClicked();

	void BindToDialogueSubsystem();
	void UnbindFromDialogueSubsystem();
	void OnDialogueNodeStarted(FName NodeID, const struct FDialogueNodeRow& Node);
	void OnDialogueEnded(FName DialogueTreeID);
	void OnInteractionMenuChanged();
	void PopulateOptionList(const TArray<TObjectPtr<UDialogueOptionViewModel>>& ViewModels);
	void RefreshCloseButtonVisibility();

	UPROPERTY(Transient)
	TObjectPtr<UDialogueSubsystem> BoundSubsystem;

	FDelegateHandle NodeStartedHandle;
	FDelegateHandle DialogueEndedHandle;
	FDelegateHandle InteractionMenuHandle;
};

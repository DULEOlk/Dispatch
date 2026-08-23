#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Quest/ClueSubsystem.h"
#include "ClueRecordItemWidget.generated.h"

class UButton;
class UImage;
class UPlayerNotebookWidget;
class UTextBlock;

UCLASS()
class DISPATCH_API UClueRecordItemWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void ConfigureClueRecord(
		const FCollectedClueRecord& InRecord,
		const FClueDefinitionRow& InDefinition,
		bool bInInteractive);

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void SetClueSelected(bool bSelected);

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void SetClueInteractive(bool bInteractive);

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FName GetClueID() const { return Record.ClueID; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	bool IsClueSelected() const { return bClueSelected; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	bool IsClueInteractive() const { return bClueInteractive; }

	void SetNotebookOwner(UPlayerNotebookWidget* InOwner) { NotebookOwner = InOwner; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UButton> Button_Clue;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UImage> Image_Selected;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UImage> Image_ClueIcon;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueTitle;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueDescription;

private:
	UFUNCTION()
	void HandleClueClicked();

	UPROPERTY(Transient)
	FCollectedClueRecord Record;

	UPROPERTY(Transient)
	FClueDefinitionRow Definition;

	UPROPERTY(Transient)
	TObjectPtr<UPlayerNotebookWidget> NotebookOwner;

	bool bClueSelected = false;
	bool bClueInteractive = false;
};

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Quest/QuestTypes.h"
#include "PlayerNotebookWidget.generated.h"

class ADispatchPlayerController;
class UBackgroundBlur;
class UImage;
class UPanelWidget;
class UQuestListItemWidget;
class URichTextBlock;
class UScrollBox;
class UTextBlock;
class UTexture2D;

UCLASS()
class DISPATCH_API UPlayerNotebookWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void BuildQuestList(const TArray<FQuestInfo>& QuestArray);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	bool RegisterQuestItem(UQuestListItemWidget* QuestItem);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	bool SelectQuestItem(UQuestListItemWidget* QuestItem);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ClearQuestSelection();

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	UQuestListItemWidget* GetSelectedQuestItem() const { return SelectedQuestItem; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	bool HasQuestSelection() const { return SelectedQuestItem != nullptr; }

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ActivateModalPresentation(ADispatchPlayerController* InPlayerController);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void DeactivateModalPresentation();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Quest|Notebook")
	TSubclassOf<UQuestListItemWidget> QuestListItemClass;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UScrollBox> ScrollBox_QuestList;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UPanelWidget> Panel_QuestDetailContent;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<URichTextBlock> Text_Description;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Meta;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> QuestDetailImage;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> QuestMapImage;


private:
	UFUNCTION()
	void HandleQuestItemClicked(UQuestListItemWidget* QuestItem);

	void EnsureModalBackground();
	void PopulateQuestDetails(const FQuestInfo& QuestData);
	void ApplyQuestTexture(
		UImage* TargetImage,
		const TSoftObjectPtr<UTexture2D>& Texture,
		FName QuestID,
		const TCHAR* FieldName) const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQuestListItemWidget>> RegisteredQuestItems;

	UPROPERTY(Transient)
	TObjectPtr<UQuestListItemWidget> SelectedQuestItem;

	UPROPERTY(Transient)
	TObjectPtr<ADispatchPlayerController> ModalPlayerController;

	UPROPERTY(Transient)
	TObjectPtr<UBackgroundBlur> ModalBackgroundBlur;

	bool bModalPresentationActive = false;
	bool bRestorePlayerHUDOnDeactivate = false;
	bool bPlayerHUDWasVisibleBeforeNotebook = true;
};

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Quest/QuestTypes.h"
#include "QuestListItemWidget.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UTexture2D;
class UQuestListItemWidget;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FOnQuestItemClicked,
	UQuestListItemWidget*,
	QuestItem);

UCLASS()
class DISPATCH_API UQuestListItemWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ConfigureQuestItem(const FQuestInfo& InQuestData);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void SetQuestSelected(bool bSelected);

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	bool IsQuestSelected() const { return bQuestSelected; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	FQuestInfo GetQuestData() const { return QuestData; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	static FText GetQuestStateDisplayText(EQuestRuntimeState State);

	UPROPERTY(BlueprintAssignable, Category = "Quest|Notebook")
	FOnQuestItemClicked OnQuestItemClicked;

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UButton> Button_Quest;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> Image_Selected;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> Image_QuestIcon;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Summary;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Location;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Status;

private:
	UFUNCTION()
	void HandleQuestButtonClicked();

	void ApplyQuestTexture(
		UImage* TargetImage,
		const TSoftObjectPtr<UTexture2D>& Texture,
		const TCHAR* FieldName) const;

	UPROPERTY(Transient)
	FQuestInfo QuestData;

	UPROPERTY(Transient)
	bool bQuestSelected = false;
};

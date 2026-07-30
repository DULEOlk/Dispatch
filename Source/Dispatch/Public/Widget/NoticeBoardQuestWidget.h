#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Quest/QuestTypes.h"
#include "NoticeBoardQuestWidget.generated.h"

class UImage;
class URichTextBlock;
class UTextBlock;

UCLASS()
class DISPATCH_API UNoticeBoardQuestWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Quest|Notice")
	void DisplayQuestInfo(const FQuestInfo& InQuestInfo);

	UFUNCTION(BlueprintPure, Category = "Quest|Notice")
	FQuestInfo GetDisplayedQuestInfo() const { return DisplayedQuestInfo; }

protected:
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notice")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notice")
	TObjectPtr<URichTextBlock> Text_Description;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notice")
	TObjectPtr<UTextBlock> Text_Meta;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notice")
	TObjectPtr<UImage> QuestDetailImage;

private:
	void ApplyDetailImage();

	UPROPERTY(Transient)
	FQuestInfo DisplayedQuestInfo;
};

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GuideCommentWidget.generated.h"

class UBorder;
class USoundBase;
class UTextBlock;

/**
 * Presentation-only narration widget.
 * Widget Blueprints provide the artwork and the two named bindings; C++ owns
 * visibility, typewriter timing, and one optional sound per presented line.
 */
UCLASS(Blueprintable)
class DISPATCH_API UGuideCommentWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void PresentComment(
		const FText& Comment,
		float TypeSpeed = 0.04f,
		USoundBase* TypeSound = nullptr,
		float TypeSoundVolume = 0.45f);

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void DismissComment();

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void AdvanceTypewriter();

	UFUNCTION(BlueprintPure, Category = "Guide Comment")
	bool IsTypewriterActive() const { return bTypewriterActive; }

	/** Splits one logical comment across designer-defined irregular line capacities. */
	static TArray<FString> DistributeTextByCapacities(
		const FString& Text,
		const TArray<int32>& LineCapacities);

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Keep the narrator frame on screen between lines; only its text is cleared. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guide Comment")
	bool bKeepFrameVisibleWhenEmpty = true;

	/** Legacy rectangular text binding; used only when the shaped five-line layout is absent. */
	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment")
	TObjectPtr<UTextBlock> Text_Comment;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment|Shaped Text")
	TObjectPtr<UTextBlock> Text_Line01;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment|Shaped Text")
	TObjectPtr<UTextBlock> Text_Line02;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment|Shaped Text")
	TObjectPtr<UTextBlock> Text_Line03;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment|Shaped Text")
	TObjectPtr<UTextBlock> Text_Line04;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment|Shaped Text")
	TObjectPtr<UTextBlock> Text_Line05;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment")
	TObjectPtr<UBorder> Border_CommentBox;

private:
	void ShowEmptyFrame();
	void StopTypewriter();
	void ResolveCommentLines();
	void BuildCommentLines();
	void RefreshRenderedText();
	int32 GetLineCharacterCapacity(const UTextBlock* Line) const;

	FString FullCommentString;
	TArray<TObjectPtr<UTextBlock>> CommentLineWidgets;
	TArray<FString> WrappedCommentLines;
	int32 CurrentCharIndex = 0;
	int32 TotalRevealCharacters = 0;
	FTimerHandle TypeTimerHandle;
	bool bTypewriterActive = false;
};

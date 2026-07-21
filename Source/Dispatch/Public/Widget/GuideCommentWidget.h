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
 * visibility, typewriter timing, and optional writing sounds.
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
		int32 SoundEveryChars = 2,
		float TypeSoundVolume = 0.45f);

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void DismissComment();

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void AdvanceTypewriter();

	UFUNCTION(BlueprintPure, Category = "Guide Comment")
	bool IsTypewriterActive() const { return bTypewriterActive; }

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Keep the narrator frame on screen between lines; only its text is cleared. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Guide Comment")
	bool bKeepFrameVisibleWhenEmpty = true;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment")
	TObjectPtr<UTextBlock> Text_Comment;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Guide Comment")
	TObjectPtr<UBorder> Border_CommentBox;

private:
	void ShowEmptyFrame();
	void StopTypewriter();

	FString FullCommentString;
	int32 CurrentCharIndex = 0;
	int32 ActiveSoundEveryChars = 2;
	float ActiveTypeSoundVolume = 0.45f;
	TObjectPtr<USoundBase> ActiveTypeSound;
	FTimerHandle TypeTimerHandle;
	bool bTypewriterActive = false;
};

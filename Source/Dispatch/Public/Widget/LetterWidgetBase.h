#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LetterWidgetBase.generated.h"

class AMailbox;
class APlayerCharacter;
class UButton;
class ULetterDefinition;
class UTextBlock;

UCLASS(Blueprintable)
class DISPATCH_API ULetterWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
	DECLARE_MULTICAST_DELEGATE_OneParam(FReadingFinished, bool);
	FReadingFinished OnReadingFinishedNative;
	UFUNCTION(BlueprintCallable, Category = "Letter|UI")
	bool InitializeLetter(
		ULetterDefinition* InLetter,
		AMailbox* InSourceMailbox,
		APlayerCharacter* InReader);

	UFUNCTION(BlueprintCallable, Category = "Letter|UI")
	bool CloseLetter();

	UFUNCTION(BlueprintCallable, Category = "Letter|UI")
	void SetReturnWidget(UUserWidget* InReturnWidget);

	UFUNCTION(BlueprintPure, Category = "Letter|UI")
	UUserWidget* GetReturnWidget() const { return ReturnWidget; }

	UFUNCTION(BlueprintPure, Category = "Letter|UI")
	ULetterDefinition* GetCurrentLetter() const { return LetterDefinition; }

	UFUNCTION(BlueprintPure, Category = "Letter|UI")
	static FText BuildLetterBody(const ULetterDefinition* Letter);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual bool IsReturnWidgetActive() const;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Letter|UI")
	TObjectPtr<UTextBlock> Text_Name;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Letter|UI")
	TObjectPtr<UTextBlock> Text_Description;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Letter|UI")
	TObjectPtr<UButton> Button_Close;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Letter|UI")
	TObjectPtr<ULetterDefinition> LetterDefinition;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Letter|UI")
	TObjectPtr<AMailbox> SourceMailbox;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Letter|UI")
	TObjectPtr<APlayerCharacter> Reader;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Letter|UI")
	TObjectPtr<UUserWidget> ReturnWidget;

private:
	UFUNCTION()
	void HandleCloseClicked();

	void RefreshPresentation();
	void ActivateLetterInputMode();
	void RestoreGameInputMode();

	bool bRequiresMailboxCompletion = false;
	bool bCloseCompleted = false;
	bool bOwnsInputMode = false;
};

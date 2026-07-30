#pragma once

#include "CoreMinimal.h"
#include "Components/RichTextBlock.h"
#include "Styling/SlateTypes.h"
#include "ClueRichTextBlock.generated.h"

class UClueSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FClueTextClickedSignature,
	FName, ClueID,
	bool, bCollected);

namespace Dispatch::ClueText
{
DISPATCH_API bool TryGetClueID(const TMap<FString, FString>& Metadata, FName& OutClueID);
}

UCLASS(meta = (DisplayName = "Clue Rich Text Block"))
class DISPATCH_API UClueRichTextBlock : public URichTextBlock
{
	GENERATED_BODY()

public:
	UClueRichTextBlock(const FObjectInitializer& ObjectInitializer);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

	UPROPERTY(BlueprintAssignable, Category = "Clue")
	FClueTextClickedSignature OnClueClicked;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clue|Appearance")
	FSlateColor CollectedClueColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clue|Appearance", meta = (DeprecatedProperty, DeprecationMessage = "Undiscovered clues now use the normal body text color."))
	FSlateColor ClueColor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Clue|Appearance", meta = (DeprecatedProperty, DeprecationMessage = "Undiscovered clues no longer expose an underline."))
	FButtonStyle ClueUnderlineStyle;

	UFUNCTION(BlueprintCallable, Category = "Clue")
	bool CollectClue(FName ClueID);

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool IsClueCollected(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool HasClueDefinition(FName ClueID) const;

	UFUNCTION(BlueprintPure, Category = "Clue")
	bool CanCollectClue(FName ClueID) const;

	FHyperlinkStyle BuildUndiscoveredClueStyle() const;
	FTextBlockStyle BuildCollectedClueStyle() const;

	FTextBlockStyle GetSafeDefaultTextStyle() const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem);
#endif

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void CreateDecorators(TArray<TSharedRef<ITextDecorator>>& OutDecorators) override;

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

private:
	UClueSubsystem* ResolveClueSubsystem() const;
	void BindToClueSubsystem();
	void UnbindFromClueSubsystem();
	void HandleClueCollected(FName ClueID);

	TWeakObjectPtr<UClueSubsystem> BoundClueSubsystem;
	FDelegateHandle ClueCollectedHandle;

	UPROPERTY(Transient)
	TObjectPtr<UClueSubsystem> ClueSubsystemForTesting;
};


#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArchiveEventCardWidget.generated.h"

class UTexture2D;
class SArchiveEventPaper;

/** Editable paper variant for each archive card instance. */
UCLASS()
class DISPATCH_API UArchiveEventCardWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Archive Card")
    TObjectPtr<UTexture2D> CardTexture;

    virtual void SynchronizeProperties() override;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UFUNCTION()
    void HandleCardPressed();

    TWeakPtr<SArchiveEventPaper> PaperSurface;
};

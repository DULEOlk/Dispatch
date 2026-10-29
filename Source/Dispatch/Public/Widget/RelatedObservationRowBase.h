#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RelatedObservationRowBase.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UObservationRichTextBlock;
class USizeBox;

/** An editable visual row; deliberately has no collection, report or inventory behavior. */
UCLASS()
class DISPATCH_API URelatedObservationRowBase : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Observation|Display", meta=(MultiLine=true))
    FText SourceLine;

    /** Use <mark>重点文字</> for visual emphasis. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Observation|Display", meta=(MultiLine=true))
    FText BodyText;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Observation|Display")
    TObjectPtr<UTexture2D> Illustration;

    /** Disable on the final entry: separators belong between observations. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Observation|Display")
    bool bShowDivider = true;

    virtual void SynchronizeProperties() override;
protected:
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UTextBlock> Text_Source;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UObservationRichTextBlock> Text_Body;
    UPROPERTY(meta=(BindWidget)) TObjectPtr<UImage> Image_Illustration;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<USizeBox> Size_Divider;
};

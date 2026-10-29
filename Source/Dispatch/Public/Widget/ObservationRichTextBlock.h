#pragma once

#include "CoreMinimal.h"
#include "Components/RichTextBlock.h"
#include "ObservationRichTextBlock.generated.h"

/** Visual emphasis only. <mark>text</> paints an ink-wash background, with normal wrapping. */
UCLASS(meta=(DisplayName="Observation Rich Text"))
class DISPATCH_API UObservationRichTextBlock : public URichTextBlock
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance")
    FLinearColor MarkColor = FLinearColor(.65f, .49f, .08f, .32f);
    /** <red>text</> uses red ink with an underline that follows wrapped fragments. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Appearance")
    FLinearColor RedUnderlineColor = FLinearColor(.28f,.025f,.012f,1.f);
protected:
    virtual void CreateDecorators(TArray<TSharedRef<ITextDecorator>>& OutDecorators) override;
};

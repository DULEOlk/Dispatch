#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CommissionDispatchUIBase.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UCommissionDefinition;
class UNPCDefinition;

/** Display data only. Data assets and preview/runtime adapters supply this later. */
USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionDispatchPresentation
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText CommissionTitle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UTexture2D> CommissionImage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText CommissionDescription;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText SpecialRequirements;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText NPCName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UTexture2D> NPCPortrait;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText NPCDescription;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText NPCStatus;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText NPCReaction;
};

/** Stage-two presentation only: no inventory, acceptance, dispatch or save side effects. */
UCLASS()
class DISPATCH_API UCommissionDispatchUIBase : public UUserWidget
{
	GENERATED_BODY()
public:
	UFUNCTION(BlueprintCallable, Category="Commission|Presentation")
	void ApplyPresentation(const FCommissionDispatchPresentation& InPresentation);

	/** Same display mapping for editor previews and future runtime callers. No state is modified. */
	UFUNCTION(BlueprintCallable, Category="Commission|Presentation")
	bool InitializeFromDefinitions(const UCommissionDefinition* Commission, const UNPCDefinition* NPC);

	UPROPERTY(BlueprintReadOnly, Transient, Category="Commission|Presentation")
	FCommissionDispatchPresentation Presentation;

protected:
	virtual void NativePreConstruct() override;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_CommissionTitle;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UImage> Image_Commission;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_CommissionDescription;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_SpecialRequirements;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_NPCName;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UImage> Image_NPCPortrait;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_NPCDescription;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_NPCStatus;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_NPCReaction;

private:
	void RefreshPresentation();
	bool bHasPresentation = false;
};

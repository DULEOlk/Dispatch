// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "GuideCommentSystemComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGuideCommentShownSignature, FText, CommentText, float, Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGuideCommentHiddenSignature);

USTRUCT(BlueprintType)
struct DISPATCH_API FGuideCommentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName EventID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName NeedStage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName NextStage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText CommentText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Duration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bOnlyOnce = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Priority = 0;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UGuideCommentSystemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGuideCommentSystemComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment")
	UDataTable* GuideCommentTable = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment")
	FName CurrentGuideStage;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guide Comment")
	TSet<FName> ShownCommentIDs;

	UPROPERTY(BlueprintAssignable, Category = "Guide Comment")
	FGuideCommentShownSignature OnGuideCommentShown;

	UPROPERTY(BlueprintAssignable, Category = "Guide Comment")
	FGuideCommentHiddenSignature OnGuideCommentHidden;

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void InitGuideCommentSystem();

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void HandleGuideEvent(FName EventID);

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void HideCurrentComment();

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	FTimerHandle HideCommentTimerHandle;
};
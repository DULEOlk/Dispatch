// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interface/InteractInterface.h"
#include "Item.generated.h"

class UBoxComponent;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTexture2D;
class ULetterDefinition;
struct FHitResult;

USTRUCT(BlueprintType, meta = (DisplayName = "DispatchItemInfo", HasNativeBreak = "/Script/Dispatch.Item.BreakDispatchItemInfo"))
struct FDispatchItemInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FName ItemID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText ItemName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	UTexture2D* Icon = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 Count = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Item")
	int32 MaxStack = 99;

	/** Optional source content for a collected letter. Null for ordinary material items. */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Letter")
	TObjectPtr<ULetterDefinition> LetterDefinition = nullptr;
};

UCLASS(Blueprintable)
class DISPATCH_API AItem : public AActor, public IInteractInterface
{
	GENERATED_BODY()
	
public:	
	AItem();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item")
	USceneComponent* SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item")
	UStaticMeshComponent* ItemMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	UBoxComponent* InteractionBox;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FDispatchItemInfo ItemInfo;

	virtual FText GetInteractText_Implementation() const override;

	UFUNCTION(BlueprintCallable, Category = "Interaction")
	virtual void Interact(AActor* Interactor) override;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Item")
	FDispatchItemInfo GetItemInfo() const;

	UFUNCTION(BlueprintPure, Category = "Item", meta = (DisplayName = "Break DispatchItemInfo", NativeBreakFunc))
	static void BreakDispatchItemInfo(const FDispatchItemInfo& InItemInfo, FName& ItemID, FText& ItemName, FText& Description, UTexture2D*& Icon, int32& Count, int32& MaxStack);

	UFUNCTION(BlueprintPure, Category = "Item|Letter")
	static ULetterDefinition* GetLetterDefinitionFromItemInfo(const FDispatchItemInfo& InItemInfo);

	UFUNCTION()
	void OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	bool IsInteractorInRange(const AActor* Interactor) const;

	TSet<TWeakObjectPtr<AActor>> InteractorsInRange;
};

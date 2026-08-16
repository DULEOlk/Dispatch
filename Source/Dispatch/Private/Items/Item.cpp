// Fill out your copyright notice in the Description page of Project Settings.

#include "Items/Item.h"

#include "Quest/LetterDefinition.h"

#include "Characters/PlayerCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"

DEFINE_LOG_CATEGORY_STATIC(LogItem, Log, All);

AItem::AItem()
{
	PrimaryActorTick.bCanEverTick = false;

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	ItemMesh->SetupAttachment(SceneRoot);

	InteractionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("InteractionBox"));
	InteractionBox->SetupAttachment(SceneRoot);
	InteractionBox->SetBoxExtent(FVector(100.0f, 100.0f, 100.0f));
	InteractionBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionBox->SetCollisionObjectType(ECC_WorldDynamic);
	InteractionBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	InteractionBox->SetGenerateOverlapEvents(true);
	InteractionBox->OnComponentBeginOverlap.AddDynamic(this, &AItem::OnInteractionBoxBeginOverlap);
	InteractionBox->OnComponentEndOverlap.AddDynamic(this, &AItem::OnInteractionBoxEndOverlap);
}

FText AItem::GetInteractText_Implementation() const
{
	return FText::FromString(TEXT("E \u62FE\u53D6"));
}

void AItem::Interact(AActor* Interactor)
{
	if (Interactor && !IsInteractorInRange(Interactor))
	{
		return;
	}

	UE_LOG(LogItem, Log, TEXT("Interact Item"));

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Green, TEXT("Interact Item"));
	}
}

FDispatchItemInfo AItem::GetItemInfo() const
{
	return ItemInfo;
}

void AItem::BreakDispatchItemInfo(const FDispatchItemInfo& InItemInfo, FName& ItemID, FText& ItemName, FText& Description, UTexture2D*& Icon, int32& Count, int32& MaxStack)
{
	ItemID = InItemInfo.ItemID;
	ItemName = InItemInfo.ItemName;
	Description = InItemInfo.Description;
	Icon = InItemInfo.Icon;
	Count = InItemInfo.Count;
	MaxStack = InItemInfo.MaxStack;
}

ULetterDefinition* AItem::GetLetterDefinitionFromItemInfo(const FDispatchItemInfo& InItemInfo)
{
	return IsValid(InItemInfo.LetterDefinition) ? InItemInfo.LetterDefinition.Get() : nullptr;
}

void AItem::OnInteractionBoxBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Add(PlayerCharacter);

	TScriptInterface<IInteractInterface> ItemInteractable;
	ItemInteractable.SetObject(this);
	ItemInteractable.SetInterface(Cast<IInteractInterface>(this));
	PlayerCharacter->SetCurrentInteractable(ItemInteractable);
}

void AItem::OnInteractionBoxEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(OtherActor);
	if (!PlayerCharacter)
	{
		return;
	}

	InteractorsInRange.Remove(PlayerCharacter);
	PlayerCharacter->ClearCurrentInteractable(this);
}

bool AItem::IsInteractorInRange(const AActor* Interactor) const
{
	return Interactor && InteractorsInRange.Contains(Interactor);
}

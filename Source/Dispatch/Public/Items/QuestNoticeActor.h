#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Items/NoticeBoard.h"
#include "QuestNoticeActor.generated.h"

UCLASS(Blueprintable)
class DISPATCH_API AQuestNoticeActor : public AActor
{
	GENERATED_BODY()

public:
	AQuestNoticeActor();

	UFUNCTION(BlueprintCallable, Category = "Quest|Notice")
	void SetNoticeQuestData(const FNoticeQuest& InQuest, ANoticeBoard* InSourceBoard);

	UFUNCTION(BlueprintPure, Category = "Quest|Notice")
	FQuestInfo GetQuestInfo() const { return QuestInfo; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notice")
	ANoticeBoard* GetSourceNoticeBoard() const { return SourceBoardWeak.Get(); }

	UFUNCTION(BlueprintImplementableEvent, Category = "Quest|Notice")
	void OnNoticeQuestDataChanged();

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notice")
	FNoticeQuest NoticeQuestData;

	UPROPERTY(BlueprintReadOnly, Category = "Quest|Notice")
	FQuestInfo QuestInfo;

	UPROPERTY(Transient)
	TWeakObjectPtr<ANoticeBoard> SourceBoardWeak;
};

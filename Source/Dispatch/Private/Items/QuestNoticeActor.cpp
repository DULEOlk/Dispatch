#include "Items/QuestNoticeActor.h"

AQuestNoticeActor::AQuestNoticeActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AQuestNoticeActor::SetNoticeQuestData(
	const FNoticeQuest& InQuest,
	ANoticeBoard* InSourceBoard)
{
	NoticeQuestData = InQuest;
	QuestInfo = ANoticeBoard::MakeQuestInfoFromNoticeQuest(InQuest);
	SourceBoardWeak = InSourceBoard;
	OnNoticeQuestDataChanged();
}

#include "Component/NPCStoryMemoryComponent.h"

namespace
{
const FNPCStoryMemory* FindAvailableStory(const TArray<FNPCStoryMemory>& KnownStories, int32 CurrentTrust)
{
	for (const FNPCStoryMemory& StoryMemory : KnownStories)
	{
		if (StoryMemory.RequiredTrust <= CurrentTrust)
		{
			return &StoryMemory;
		}
	}

	return nullptr;
}
}

UNPCStoryMemoryComponent::UNPCStoryMemoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FText UNPCStoryMemoryComponent::GetAvailableHook(int32 CurrentTrust) const
{
	if (const FNPCStoryMemory* StoryMemory = FindAvailableStory(KnownStories, CurrentTrust))
	{
		return StoryMemory->HookText;
	}

	return FText::FromString(TEXT("\u6211\u6709\u4E9B\u4E8B\u60F3\u544A\u8BC9\u4F60\u3002"));
}

FText UNPCStoryMemoryComponent::GetAvailableStory(int32 CurrentTrust) const
{
	if (const FNPCStoryMemory* StoryMemory = FindAvailableStory(KnownStories, CurrentTrust))
	{
		return StoryMemory->StoryText;
	}

	return FText::FromString(TEXT("\u6211\u73B0\u5728\u8FD8\u6CA1\u6709\u66F4\u591A\u6D88\u606F\u3002"));
}

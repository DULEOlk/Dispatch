#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

enum class EStoryContentCategory : uint8
{
	Letter,
	Dialogue,
	NPC,
	Clue,
	Inference,
	Commission,
	Item,
	Day
};

struct DISPATCHEDITOR_API FStoryContentListItem
{
	FSoftObjectPath AssetPath;
	FName ContentID = NAME_None;
	FText DisplayName;
	EStoryContentCategory Category = EStoryContentCategory::Letter;
	bool bLoaded = false;
};

enum class EStoryContentValidationSeverity : uint8
{
	Info,
	Warning,
	Error
};

struct DISPATCHEDITOR_API FStoryContentValidationMessage
{
	EStoryContentValidationSeverity Severity = EStoryContentValidationSeverity::Info;
	FText Message;
	FSoftObjectPath AssetPath;
};

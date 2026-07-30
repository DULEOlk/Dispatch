#include "Quest/QuestSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/DispatchContentSettings.h"
#include "Quest/QuestTypes.h"

bool UQuestSubsystem::PublishQuest(const FQuestDefinition& Quest)
{
	if (!IsQuestDefinitionValid(Quest))
	{
		return false;
	}

	ActiveQuest = Quest;
	ActiveQuestState = EQuestRuntimeState::Available;
	SelectedWritingOptions.Reset();
	return true;
}

bool UQuestSubsystem::PublishQuestByID(const FName QuestID)
{
	if (QuestID.IsNone())
	{
		return false;
	}

	const UDataTable* Table = nullptr;
#if WITH_DEV_AUTOMATION_TESTS
	if (WritingDefinitionTableForTesting)
	{
		Table = WritingDefinitionTableForTesting;
	}
#endif
	if (!Table)
	{
		Table = GetDefault<UDispatchContentSettings>()->LoadWritingDefinitionTable();
	}
	if (!Table)
	{
		UE_LOG(LogTemp, Warning, TEXT("PublishQuestByID: Writing definition table not configured."));
		return false;
	}

	static const FString Context(TEXT("PublishQuestByID"));
	const FQuestDefinition* Definition = Table->FindRow<FQuestDefinition>(QuestID, Context, false);
	if (!Definition)
	{
		UE_LOG(LogTemp, Warning, TEXT("PublishQuestByID: No writing definition for QuestID '%s'."), *QuestID.ToString());
		return false;
	}

	return PublishQuest(*Definition);
}

bool UQuestSubsystem::AcceptActiveQuest()
{
	if (ActiveQuestState != EQuestRuntimeState::Available)
	{
		return false;
	}

	ActiveQuestState = EQuestRuntimeState::Accepted;
	return true;
}

bool UQuestSubsystem::CanWriteActiveQuest() const
{
	return ActiveQuestState == EQuestRuntimeState::Accepted;
}

bool UQuestSubsystem::SelectWritingOption(const FName SectionID, const int32 OptionIndex)
{
	if (!CanWriteActiveQuest())
	{
		return false;
	}

	const FQuestWritingSection* Section = FindWritingSection(SectionID);
	if (!Section || !Section->Options.IsValidIndex(OptionIndex) || !IsOptionUnlocked(Section->Options[OptionIndex]))
	{
		return false;
	}

	SelectedWritingOptions.Add(SectionID, OptionIndex);
	return true;
}

bool UQuestSubsystem::CollectClue(const FName ClueID)
{
	UClueSubsystem* ClueSubsystem = ResolveClueSubsystem();
	return ClueSubsystem && ClueSubsystem->CollectClue(ClueID);
}

bool UQuestSubsystem::HasClue(const FName ClueID) const
{
	const UClueSubsystem* ClueSubsystem = ResolveClueSubsystem();
	return ClueSubsystem && ClueSubsystem->HasClue(ClueID);
}

TArray<FQuestWritingOption> UQuestSubsystem::GetAvailableWritingOptions(const FName SectionID) const
{
	TArray<FQuestWritingOption> AvailableOptions;
	const FQuestWritingSection* Section = FindWritingSection(SectionID);
	if (!Section)
	{
		return AvailableOptions;
	}

	for (const FQuestWritingOption& Option : Section->Options)
	{
		if (IsOptionUnlocked(Option))
		{
			AvailableOptions.Add(Option);
		}
	}

	return AvailableOptions;
}

bool UQuestSubsystem::SealActiveReport()
{
	if (!CanWriteActiveQuest())
	{
		return false;
	}

	for (const FQuestWritingSection& Section : ActiveQuest.WritingSections)
	{
		if (!SelectedWritingOptions.Contains(Section.SectionID))
		{
			return false;
		}
	}

	ActiveQuestState = EQuestRuntimeState::Sealed;
	return true;
}

int32 UQuestSubsystem::GetSelectedOption(const FName SectionID) const
{
	const int32* SelectedOption = SelectedWritingOptions.Find(SectionID);
	return SelectedOption ? *SelectedOption : INDEX_NONE;
}

bool UQuestSubsystem::BuildWrittenLetter(FWrittenLetter& OutWrittenLetter) const
{
	if (ActiveQuestState != EQuestRuntimeState::Sealed)
	{
		return false;
	}

	FWrittenLetter Result;
	Result.LetterID = ActiveQuest.ResultLetterID.IsNone() ? ActiveQuest.QuestID : ActiveQuest.ResultLetterID;
	Result.SourceQuestID = ActiveQuest.QuestID;
	Result.Title = ActiveQuest.QuestTitle;

	TArray<FString> Paragraphs;
	TSet<FName> UsedClues;
	for (const FQuestWritingSection& Section : ActiveQuest.WritingSections)
	{
		const int32* OptionIndex = SelectedWritingOptions.Find(Section.SectionID);
		if (!OptionIndex || !Section.Options.IsValidIndex(*OptionIndex))
		{
			return false;
		}

		const FQuestWritingOption& Option = Section.Options[*OptionIndex];
		Paragraphs.Add(Option.Text.ToString());
		for (const FName ClueID : Option.RequiredClueIDs)
		{
			UsedClues.Add(ClueID);
		}
	}

	Result.Body = FText::FromString(FString::Join(Paragraphs, TEXT("\n")));
	Result.UsedClueIDs = UsedClues.Array();
	OutWrittenLetter = MoveTemp(Result);
	return true;
}

const FQuestWritingSection* UQuestSubsystem::FindWritingSection(const FName SectionID) const
{
	return ActiveQuest.WritingSections.FindByPredicate(
		[SectionID](const FQuestWritingSection& Section)
		{
			return Section.SectionID == SectionID;
		});
}

bool UQuestSubsystem::IsOptionUnlocked(const FQuestWritingOption& Option) const
{
	for (const FName RequiredClueID : Option.RequiredClueIDs)
	{
		if (!HasClue(RequiredClueID))
		{
			return false;
		}
	}

	return true;
}

bool UQuestSubsystem::IsQuestDefinitionValid(const FQuestDefinition& Quest) const
{
	if (Quest.QuestID.IsNone() || Quest.WritingSections.IsEmpty())
	{
		return false;
	}

	TSet<FName> SectionIDs;
	for (const FQuestWritingSection& Section : Quest.WritingSections)
	{
		if (Section.SectionID.IsNone() || Section.Options.IsEmpty() || SectionIDs.Contains(Section.SectionID))
		{
			return false;
		}

		SectionIDs.Add(Section.SectionID);

		TSet<FName> OptionIDs;
		for (const FQuestWritingOption& Option : Section.Options)
		{
			if (Option.OptionID.IsNone() || Option.Text.IsEmpty() || OptionIDs.Contains(Option.OptionID))
			{
				return false;
			}

			OptionIDs.Add(Option.OptionID);
		}
	}

	return true;
}

UClueSubsystem* UQuestSubsystem::ResolveClueSubsystem() const
{
	if (ClueSubsystemForTesting)
	{
		return ClueSubsystemForTesting;
	}

	UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UClueSubsystem>() : nullptr;
}

#if WITH_DEV_AUTOMATION_TESTS
void UQuestSubsystem::SetClueSubsystemForTesting(UClueSubsystem* InClueSubsystem)
{
	ClueSubsystemForTesting = InClueSubsystem;
}

void UQuestSubsystem::SetWritingDefinitionTableForTesting(UDataTable* InTable)
{
	WritingDefinitionTableForTesting = InTable;
}
#endif


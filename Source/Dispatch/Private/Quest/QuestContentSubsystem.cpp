#include "Quest/QuestContentSubsystem.h"

#include "Engine/DataTable.h"
#include "Quest/DispatchContentSettings.h"

bool UQuestContentSubsystem::ResolveQuestContent(const FName QuestID, FResolvedQuestContent& OutContent) const
{
	OutContent = FResolvedQuestContent();
	if (QuestID.IsNone())
	{
		return false;
	}

	const UDataTable* QuestTable = ResolveQuestTable();
	if (!QuestTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Quest content table is not configured."));
		return false;
	}

	const FQuestContentRow* Quest = QuestTable->FindRow<FQuestContentRow>(
		QuestID,
		TEXT("Resolve quest content"),
		false);
	if (!Quest)
	{
		UE_LOG(LogTemp, Warning, TEXT("Unknown quest ID: %s"), *QuestID.ToString());
		return false;
	}

	FText Description;
	if (!BuildDocumentRichText(Quest->DocumentID, Description))
	{
		return false;
	}

	OutContent.QuestID = QuestID;
	OutContent.Title = Quest->Title;
	OutContent.Description = MoveTemp(Description);
	OutContent.QuestMeta = Quest->QuestMeta;
	return true;
}

bool UQuestContentSubsystem::BuildDocumentRichText(const FName DocumentID, FText& OutRichText) const
{
	OutRichText = FText::GetEmpty();
	if (DocumentID.IsNone())
	{
		return false;
	}

	const UDataTable* DocumentTable = ResolveDocumentTable();
	if (!DocumentTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Readable document table is not configured."));
		return false;
	}

	const FReadableDocumentRow* Document = DocumentTable->FindRow<FReadableDocumentRow>(
		DocumentID,
		TEXT("Build readable document"),
		false);
	if (!Document)
	{
		UE_LOG(LogTemp, Warning, TEXT("Unknown document ID: %s"), *DocumentID.ToString());
		return false;
	}

	const UDataTable* ClueTable = ResolveClueTable();
	FString Result;
	for (const FReadableTextSegment& Segment : Document->Segments)
	{
		const FString EscapedText = EscapeRichText(Segment.Text.ToString());
		if (!Segment.bIsClue)
		{
			Result += EscapedText;
			continue;
		}

		const FClueDefinitionRow* Clue = ClueTable && !Segment.ClueID.IsNone()
			? ClueTable->FindRow<FClueDefinitionRow>(Segment.ClueID, TEXT("Validate readable clue"), false)
			: nullptr;
		if (!Clue)
		{
			UE_LOG(LogTemp, Warning, TEXT("Unknown clue ID in document %s: %s"), *DocumentID.ToString(), *Segment.ClueID.ToString());
			Result += EscapedText;
			continue;
		}

		Result += FString::Printf(
			TEXT("<clue id=\"%s\">%s</>"),
			*EscapeRichText(Segment.ClueID.ToString()),
			*EscapedText);
	}

	OutRichText = FText::FromString(Result);
	return true;
}

const UDataTable* UQuestContentSubsystem::ResolveQuestTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseTablesForTesting)
	{
		return QuestTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadQuestTable();
}

const UDataTable* UQuestContentSubsystem::ResolveDocumentTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseTablesForTesting)
	{
		return DocumentTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadDocumentTable();
}

const UDataTable* UQuestContentSubsystem::ResolveClueTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseTablesForTesting)
	{
		return ClueTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadClueTable();
}

FString UQuestContentSubsystem::EscapeRichText(const FString& Text)
{
	FString Escaped = Text;
	Escaped.ReplaceInline(TEXT("&"), TEXT("&amp;"));
	Escaped.ReplaceInline(TEXT("<"), TEXT("&lt;"));
	Escaped.ReplaceInline(TEXT(">"), TEXT("&gt;"));
	Escaped.ReplaceInline(TEXT("\""), TEXT("&quot;"));
	Escaped.ReplaceInline(TEXT("'"), TEXT("&apos;"));
	return Escaped;
}

#if WITH_DEV_AUTOMATION_TESTS
void UQuestContentSubsystem::SetTablesForTesting(
	UDataTable* InQuestTable,
	UDataTable* InDocumentTable,
	UDataTable* InClueTable)
{
	bUseTablesForTesting = true;
	QuestTableForTesting = InQuestTable;
	DocumentTableForTesting = InDocumentTable;
	ClueTableForTesting = InClueTable;
}
#endif


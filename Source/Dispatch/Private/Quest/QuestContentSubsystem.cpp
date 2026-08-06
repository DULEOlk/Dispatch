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
	OutContent.QuestSummary = Quest->QuestSummary;
	OutContent.Description = MoveTemp(Description);
	OutContent.QuestMeta = Quest->QuestMeta;
	OutContent.QuestLocation = Quest->QuestLocation;
	OutContent.QuestListIcon = Quest->QuestListIcon;
	OutContent.QuestDetailImage = Quest->QuestDetailImage;
	OutContent.QuestMapImage = Quest->QuestMapImage;
	return true;
}

bool UQuestContentSubsystem::ResolveQuestDispatchRuleID(const FName QuestID, FName& OutRuleSetID) const
{
	OutRuleSetID = NAME_None;
	if (QuestID.IsNone())
	{
		UE_LOG(LogTemp, Warning, TEXT("ResolveQuestDispatchRuleID failed: QuestID is empty."));
		return false;
	}

	const UDataTable* QuestTable = ResolveQuestTable();
	if (!QuestTable || QuestTable->GetRowStruct() != FQuestContentRow::StaticStruct())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("ResolveQuestDispatchRuleID failed for CommissionID=%s: quest table is missing or has the wrong row type."),
			*QuestID.ToString());
		return false;
	}

	const FQuestContentRow* Quest = QuestTable->FindRow<FQuestContentRow>(
		QuestID, TEXT("Resolve quest dispatch rule"), false);
	if (!Quest)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("ResolveQuestDispatchRuleID failed for CommissionID=%s: quest row was not found."),
			*QuestID.ToString());
		return false;
	}
	if (Quest->DispatchRuleID.IsNone())
	{
		UE_LOG(LogTemp, Warning,
			TEXT("ResolveQuestDispatchRuleID failed for CommissionID=%s: DispatchRuleID is empty."),
			*QuestID.ToString());
		return false;
	}

	OutRuleSetID = Quest->DispatchRuleID;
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

bool UQuestContentSubsystem::BuildQuestDefinition(const FName QuestID, FQuestDefinition& OutDefinition) const
{
	OutDefinition = FQuestDefinition();
	if (QuestID.IsNone())
	{
		return false;
	}

	const UDataTable* TemplateTable = ResolveReportTemplateTable();
	if (!TemplateTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Report template table is not configured."));
		return false;
	}

	const FReportTemplateRow* Template = TemplateTable->FindRow<FReportTemplateRow>(QuestID, TEXT("Build quest definition"), false);
	if (!Template)
	{
		UE_LOG(LogTemp, Warning, TEXT("Unknown report template ID: %s"), *QuestID.ToString());
		return false;
	}

	const UDataTable* SectionTable = ResolveReportSectionTable();
	const UDataTable* OptionTable = ResolveReportOptionTable();
	if (!SectionTable || !OptionTable)
	{
		UE_LOG(LogTemp, Warning, TEXT("Report section or option table is not configured."));
		return false;
	}

	TArray<FQuestWritingSection> WritingSections;
	for (const FName SectionID : Template->SectionOrder)
	{
		const FReportSectionRow* Section = SectionTable->FindRow<FReportSectionRow>(SectionID, TEXT("Build quest definition"), false);
		if (!Section)
		{
			UE_LOG(LogTemp, Warning, TEXT("Unknown report section ID: %s"), *SectionID.ToString());
			continue;
		}

		FQuestWritingSection WritingSection;
		WritingSection.SectionID = SectionID;
		WritingSection.Heading = Section->Heading;

		for (const FName OptionID : Section->OptionIDs)
		{
			const FReportOptionRow* Option = OptionTable->FindRow<FReportOptionRow>(OptionID, TEXT("Build quest definition"), false);
			if (!Option)
			{
				UE_LOG(LogTemp, Warning, TEXT("Unknown report option ID: %s"), *OptionID.ToString());
				continue;
			}

			FQuestWritingOption WritingOption;
			WritingOption.OptionID = OptionID;
			WritingOption.Text = Option->Text;
			WritingOption.RequiredClueIDs = Option->RequiredClueIDs;
			WritingSection.Options.Add(MoveTemp(WritingOption));
		}

		if (WritingSection.Options.Num() > 0)
		{
			WritingSections.Add(MoveTemp(WritingSection));
		}
	}

	if (WritingSections.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("No valid writing sections found for template: %s"), *QuestID.ToString());
		return false;
	}

	OutDefinition.QuestID = QuestID;
	OutDefinition.QuestTitle = Template->QuestID.IsNone()
		? FText::FromString(QuestID.ToString())
		: FText::FromName(Template->QuestID);
	OutDefinition.ResultLetterID = Template->ResultLetterID;
	OutDefinition.WritingSections = MoveTemp(WritingSections);
	return true;
}

const UDataTable* UQuestContentSubsystem::ResolveReportTemplateTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseReportTablesForTesting)
	{
		return ReportTemplateTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadReportTemplateTable();
}

const UDataTable* UQuestContentSubsystem::ResolveReportSectionTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseReportTablesForTesting)
	{
		return ReportSectionTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadReportSectionTable();
}

const UDataTable* UQuestContentSubsystem::ResolveReportOptionTable() const
{
#if WITH_DEV_AUTOMATION_TESTS
	if (bUseReportTablesForTesting)
	{
		return ReportOptionTableForTesting;
	}
#endif
	return GetDefault<UDispatchContentSettings>()->LoadReportOptionTable();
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

void UQuestContentSubsystem::SetReportTablesForTesting(
	UDataTable* InTemplateTable,
	UDataTable* InSectionTable,
	UDataTable* InOptionTable)
{
	bUseReportTablesForTesting = true;
	ReportTemplateTableForTesting = InTemplateTable;
	ReportSectionTableForTesting = InSectionTable;
	ReportOptionTableForTesting = InOptionTable;
}
#endif


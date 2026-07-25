#pragma once

#include "CoreMinimal.h"
#include "Quest/ReadableContentTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "QuestContentSubsystem.generated.h"

class UDataTable;

UCLASS(BlueprintType)
class DISPATCH_API UQuestContentSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Quest|Content")
	bool ResolveQuestContent(FName QuestID, FResolvedQuestContent& OutContent) const;

	UFUNCTION(BlueprintPure, Category = "Quest|Content")
	bool BuildDocumentRichText(FName DocumentID, FText& OutRichText) const;

#if WITH_DEV_AUTOMATION_TESTS
	void SetTablesForTesting(UDataTable* InQuestTable, UDataTable* InDocumentTable, UDataTable* InClueTable);
#endif

private:
	const UDataTable* ResolveQuestTable() const;
	const UDataTable* ResolveDocumentTable() const;
	const UDataTable* ResolveClueTable() const;
	static FString EscapeRichText(const FString& Text);

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> QuestTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> DocumentTableForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ClueTableForTesting;

	bool bUseTablesForTesting = false;
};


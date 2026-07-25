#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DispatchContentSettings.generated.h"

class UDataTable;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Dispatch Content"))
class DISPATCH_API UDispatchContentSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> QuestTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> DocumentTable;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Content")
	TSoftObjectPtr<UDataTable> ClueTable;

	const UDataTable* LoadQuestTable() const;
	const UDataTable* LoadDocumentTable() const;
	const UDataTable* LoadClueTable() const;
};


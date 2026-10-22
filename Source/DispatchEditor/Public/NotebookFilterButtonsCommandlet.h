#pragma once

#include "Commandlets/Commandlet.h"
#include "NotebookFilterButtonsCommandlet.generated.h"

UCLASS()
class UNotebookFilterButtonsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	virtual int32 Main(const FString& Params) override;
};

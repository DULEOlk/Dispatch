#pragma once
#include "Commandlets/Commandlet.h"
#include "NotebookPreviewExamplesCommandlet.generated.h"

/** Read-only verification of the six saved notebook commission records; legacy sample generation is retired. */
UCLASS()
class UNotebookPreviewExamplesCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};


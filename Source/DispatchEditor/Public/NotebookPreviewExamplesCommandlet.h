#pragma once
#include "Commandlets/Commandlet.h"
#include "NotebookPreviewExamplesCommandlet.generated.h"

/** Creates development-only notebook UI examples without registering story content. */
UCLASS()
class UNotebookPreviewExamplesCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};

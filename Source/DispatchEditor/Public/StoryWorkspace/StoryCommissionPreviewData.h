#pragma once

#include "CoreMinimal.h"

class UCommissionDefinition;

/** Builds the in-memory-only commissions used by the isolated selection preview. */
class DISPATCHEDITOR_API FStoryCommissionPreviewData final
{
public:
	static TArray<UCommissionDefinition*> CreateTransientDefinitions(UObject* Outer);
};


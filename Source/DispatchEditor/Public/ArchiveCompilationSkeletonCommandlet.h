#pragma once
#include "Commandlets/Commandlet.h"
#include "ArchiveCompilationSkeletonCommandlet.generated.h"

/** Creates only new, isolated presentation assets; never modifies existing assets. */
UCLASS()
class UArchiveCompilationSkeletonCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};

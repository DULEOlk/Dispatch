#pragma once
#include "Commandlets/Commandlet.h"
#include "CommissionCardEffectsCommandlet.generated.h"

// Explicit, opt-in asset authoring utility. Never runs during normal editor startup.
UCLASS()
class UCommissionCardEffectsCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    virtual int32 Main(const FString& Params) override;
};

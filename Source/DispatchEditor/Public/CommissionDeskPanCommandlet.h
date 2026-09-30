#pragma once
#include "Commandlets/Commandlet.h"
#include "CommissionDeskPanCommandlet.generated.h"
UCLASS()
class UCommissionDeskPanCommandlet : public UCommandlet
{
    GENERATED_BODY()
public:
    static bool ValidateOriginalLayout(class UCanvasPanel* Root);
    virtual int32 Main(const FString& Params) override;
};

#include "Widget/CommissionPreparationViewModel.h"

void UCommissionPreparationViewModel::Initialize(const FCommissionPreparationViewData& ViewData)
{
	Preparation = ViewData.Preparation;
	DisplayName = ViewData.DisplayName;
	Description = ViewData.Description;
	Icon = ViewData.Icon;
	AvailableCount = ViewData.AvailableCount;
}

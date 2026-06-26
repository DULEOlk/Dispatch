#include "Interface/InteractInterface.h"

FText IInteractInterface::GetInteractTextFromObject(const UObject* Object)
{
	if (!Object || !Object->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()))
	{
		return FText::GetEmpty();
	}

	if (const IInteractInterface* NativeInterface = Cast<IInteractInterface>(Object))
	{
		return NativeInterface->GetInteractText_Implementation();
	}

	return Execute_GetInteractText(Object);
}

void IInteractInterface::InteractWithObject(UObject* Object)
{
	if (!Object || !Object->GetClass()->ImplementsInterface(UInteractInterface::StaticClass()))
	{
		return;
	}

	if (IInteractInterface* NativeInterface = Cast<IInteractInterface>(Object))
	{
		NativeInterface->Interact_Implementation();
		return;
	}

	Execute_Interact(Object);
}
#include "Story/Navigation/StoryNavigationSubsystem.h"

#include "Story/Navigation/StoryNavigationTargetComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogStoryNavigation, Log, All);

void UStoryNavigationSubsystem::RegisterTarget(UStoryNavigationTargetComponent* Target)
{
	if (!IsValid(Target) || Target->TargetID.IsNone())
	{
		return;
	}

	if (const TWeakObjectPtr<UStoryNavigationTargetComponent>* Existing = RegisteredTargets.Find(Target->TargetID))
	{
		if (Existing->IsValid() && Existing->Get() != Target)
		{
			UE_LOG(LogStoryNavigation, Error,
				TEXT("Duplicate story navigation TargetID '%s': keeping '%s', ignoring '%s'."),
				*Target->TargetID.ToString(), *GetNameSafe(Existing->Get()), *GetNameSafe(Target));
			return;
		}
	}

	RegisteredTargets.Add(Target->TargetID, Target);
}

void UStoryNavigationSubsystem::UnregisterTarget(UStoryNavigationTargetComponent* Target)
{
	if (!Target || Target->TargetID.IsNone())
	{
		return;
	}

	if (const TWeakObjectPtr<UStoryNavigationTargetComponent>* Existing = RegisteredTargets.Find(Target->TargetID))
	{
		if (Existing->Get() == Target)
		{
			RegisteredTargets.Remove(Target->TargetID);
		}
	}
}

bool UStoryNavigationSubsystem::ResolveTargetLocation(const FName TargetID, FVector& OutLocation) const
{
	if (TargetID.IsNone())
	{
		return false;
	}

	const TWeakObjectPtr<UStoryNavigationTargetComponent>* Target = RegisteredTargets.Find(TargetID);
	if (!Target || !Target->IsValid() || !IsValid((*Target)->GetOwner()))
	{
		return false;
	}

	OutLocation = (*Target)->GetOwner()->GetActorLocation();
	return true;
}

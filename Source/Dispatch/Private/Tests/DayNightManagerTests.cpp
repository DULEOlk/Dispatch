#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "DayNight/ADayNightManager.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"
#include "UObject/UnrealType.h"

namespace Dispatch::Tests
{
static bool SetActorArray(UObject* Object, const FName PropertyName, const TArray<AActor*>& Actors)
{
	FArrayProperty* ArrayProperty = FindFProperty<FArrayProperty>(Object->GetClass(), PropertyName);
	if (!ArrayProperty)
	{
		return false;
	}
	FObjectPropertyBase* InnerObjectProperty = CastField<FObjectPropertyBase>(ArrayProperty->Inner);
	if (!InnerObjectProperty || !InnerObjectProperty->PropertyClass->IsChildOf(AActor::StaticClass()))
	{
		return false;
	}
	FScriptArrayHelper ArrayHelper(ArrayProperty, ArrayProperty->ContainerPtrToValuePtr<void>(Object));
	ArrayHelper.EmptyValues();
	for (AActor* Actor : Actors)
	{
		const int32 NewIndex = ArrayHelper.AddValue();
		InnerObjectProperty->SetObjectPropertyValue(ArrayHelper.GetRawPtr(NewIndex), Actor);
	}
	return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayNightManagerEnvironmentApiTest,
	"Dispatch.DayNight.Manager.EnvironmentOnlyApi",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayNightManagerEnvironmentApiTest::RunTest(const FString& Parameters)
{
	const UClass* ManagerClass = ADayNightManager::StaticClass();
	const ADayNightManager* Defaults = GetDefault<ADayNightManager>();
	TestNotNull(TEXT("SetDayNight remains available"), ManagerClass->FindFunctionByName(TEXT("SetDayNight")));
	TestNull(TEXT("Environment manager no longer ends a story day"), ManagerClass->FindFunctionByName(TEXT("EndCurrentDay")));
	TestNull(TEXT("Environment manager no longer starts a story day"), ManagerClass->FindFunctionByName(TEXT("StartNextDay")));
	TestNull(TEXT("Environment manager no longer stores story day"), FindFProperty<FIntProperty>(ManagerClass, TEXT("CurrentDay")));
	TestNull(TEXT("Environment manager no longer formats story day"), ManagerClass->FindFunctionByName(TEXT("GetCurrentDayText")));
	TestNull(TEXT("Environment manager no longer owns HUD time text"), ManagerClass->FindFunctionByName(TEXT("GetTimeOfDayText")));

	FBoolProperty* IsDayProperty = FindFProperty<FBoolProperty>(ManagerClass, TEXT("bIsDay"));
	TestNotNull(TEXT("bIsDay environment property exists"), IsDayProperty);
	if (IsDayProperty)
	{
		TestTrue(TEXT("bIsDay is Blueprint editable"), IsDayProperty->HasAnyPropertyFlags(CPF_BlueprintVisible | CPF_Edit));
		TestTrue(TEXT("Environment defaults to day"), IsDayProperty->GetPropertyValue_InContainer(Defaults));
	}
	TestNotNull(TEXT("OnDayNightChanged delegate exists"),
		FindFProperty<FMulticastDelegateProperty>(ManagerClass, TEXT("OnDayNightChanged")));
	TestFalse(TEXT("Environment manager does not tick"), Defaults->PrimaryActorTick.bCanEverTick);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayNightManagerEnvironmentBehaviorTest,
	"Dispatch.DayNight.Manager.EnvironmentBehavior",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayNightManagerEnvironmentBehaviorTest::RunTest(const FString& Parameters)
{
	FAutomationEditorCommonUtils::CreateNewMap();
	UWorld* TestWorld = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
	TestNotNull(TEXT("Test world exists"), TestWorld);
	if (!TestWorld)
	{
		return false;
	}
	ADayNightManager* Manager = TestWorld->SpawnActor<ADayNightManager>();
	AActor* DayActor = TestWorld->SpawnActor<AActor>();
	AActor* NightActor = TestWorld->SpawnActor<AActor>();
	if (!Manager || !DayActor || !NightActor)
	{
		return false;
	}
	USceneComponent* DayComponent = NewObject<USceneComponent>(DayActor);
	DayActor->AddInstanceComponent(DayComponent);
	DayComponent->RegisterComponent();
	USceneComponent* NightComponent = NewObject<USceneComponent>(NightActor);
	NightActor->AddInstanceComponent(NightComponent);
	NightComponent->RegisterComponent();
	TestTrue(TEXT("Day actor array can be configured"), Dispatch::Tests::SetActorArray(Manager, TEXT("DayActors"), {DayActor}));
	TestTrue(TEXT("Night actor array can be configured"), Dispatch::Tests::SetActorArray(Manager, TEXT("NightActors"), {NightActor}));

	Manager->SetDayNight(false);
	TestFalse(TEXT("Explicit transition stores night"), Manager->bIsDay);
	TestTrue(TEXT("Day actor is hidden at night"), DayActor->IsHidden());
	TestFalse(TEXT("Night actor is visible at night"), NightActor->IsHidden());
	Manager->SetDayNight(true);
	TestTrue(TEXT("Explicit transition stores day"), Manager->bIsDay);
	TestFalse(TEXT("Day actor is visible during day"), DayActor->IsHidden());
	TestTrue(TEXT("Night actor is hidden during day"), NightActor->IsHidden());
	return true;
}

#endif

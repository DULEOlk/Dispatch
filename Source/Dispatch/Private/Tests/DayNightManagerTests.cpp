#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Components/SceneComponent.h"
#include "DayNight/ADayNightManager.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Tests/AutomationEditorCommon.h"
#include "Tests/DayNightTestListener.h"
#include "UObject/UnrealType.h"

namespace Dispatch::Tests
{
static bool HasBlueprintEditableInstanceProperty(FAutomationTestBase& Test, FProperty* Property, const TCHAR* PropertyName)
{
	Test.TestNotNull(FString::Printf(TEXT("%s property exists"), PropertyName), Property);
	if (!Property)
	{
		return false;
	}

	Test.TestTrue(FString::Printf(TEXT("%s is blueprint visible"), PropertyName), Property->HasAnyPropertyFlags(CPF_BlueprintVisible));
	Test.TestTrue(FString::Printf(TEXT("%s is editable"), PropertyName), Property->HasAnyPropertyFlags(CPF_Edit));
	Test.TestFalse(FString::Printf(TEXT("%s is editable on placed instances"), PropertyName), Property->HasAnyPropertyFlags(CPF_DisableEditOnInstance));

	return true;
}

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

static bool GetBoolPropertyValue(UObject* Object, const FName PropertyName, bool& OutValue)
{
	const FBoolProperty* BoolProperty = FindFProperty<FBoolProperty>(Object->GetClass(), PropertyName);
	if (!BoolProperty)
	{
		return false;
	}

	OutValue = BoolProperty->GetPropertyValue_InContainer(Object);
	return true;
}

static bool GetIntPropertyValue(UObject* Object, const FName PropertyName, int32& OutValue)
{
	const FIntProperty* IntProperty = FindFProperty<FIntProperty>(Object->GetClass(), PropertyName);
	if (!IntProperty)
	{
		return false;
	}

	OutValue = IntProperty->GetPropertyValue_InContainer(Object);
	return true;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDayNightManagerApiTest, "Dispatch.DayNight.Manager.Api", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayNightManagerApiTest::RunTest(const FString& Parameters)
{
	const UClass* ManagerClass = ADayNightManager::StaticClass();
	const ADayNightManager* Defaults = GetDefault<ADayNightManager>();

	FIntProperty* CurrentDayProperty = FindFProperty<FIntProperty>(ManagerClass, TEXT("CurrentDay"));
	if (Dispatch::Tests::HasBlueprintEditableInstanceProperty(*this, CurrentDayProperty, TEXT("CurrentDay")))
	{
		TestEqual(TEXT("CurrentDay defaults to 1"), CurrentDayProperty->GetPropertyValue_InContainer(Defaults), 1);
	}

	FBoolProperty* IsDayProperty = FindFProperty<FBoolProperty>(ManagerClass, TEXT("bIsDay"));
	if (Dispatch::Tests::HasBlueprintEditableInstanceProperty(*this, IsDayProperty, TEXT("bIsDay")))
	{
		TestTrue(TEXT("bIsDay defaults to true"), IsDayProperty->GetPropertyValue_InContainer(Defaults));
	}

	for (const FName ArrayPropertyName : {TEXT("DayActors"), TEXT("NightActors")})
	{
		FArrayProperty* ActorArrayProperty = FindFProperty<FArrayProperty>(ManagerClass, ArrayPropertyName);
		if (Dispatch::Tests::HasBlueprintEditableInstanceProperty(*this, ActorArrayProperty, *ArrayPropertyName.ToString()))
		{
			FObjectPropertyBase* InnerObjectProperty = CastField<FObjectPropertyBase>(ActorArrayProperty->Inner);
			TestNotNull(FString::Printf(TEXT("%s stores object references"), *ArrayPropertyName.ToString()), InnerObjectProperty);
			if (InnerObjectProperty)
			{
				TestTrue(FString::Printf(TEXT("%s stores actor references"), *ArrayPropertyName.ToString()), InnerObjectProperty->PropertyClass->IsChildOf(AActor::StaticClass()));
			}
		}
	}

	for (const FName FunctionName : {TEXT("SetDayNight"), TEXT("EndCurrentDay"), TEXT("StartNextDay")})
	{
		UFunction* Function = ManagerClass->FindFunctionByName(FunctionName);
		TestNotNull(FString::Printf(TEXT("%s function exists"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint callable"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		}
	}

	for (const FName FunctionName : {TEXT("GetCurrentDayText"), TEXT("GetTimeOfDayText")})
	{
		UFunction* Function = ManagerClass->FindFunctionByName(FunctionName);
		TestNotNull(FString::Printf(TEXT("%s UI text function exists"), *FunctionName.ToString()), Function);
		if (Function)
		{
			TestTrue(FString::Printf(TEXT("%s is blueprint pure"), *FunctionName.ToString()), Function->HasAnyFunctionFlags(FUNC_BlueprintPure));
		}
	}

	FMulticastDelegateProperty* ChangedProperty = FindFProperty<FMulticastDelegateProperty>(ManagerClass, TEXT("OnDayNightChanged"));
	TestNotNull(TEXT("OnDayNightChanged delegate exists"), ChangedProperty);
	if (ChangedProperty)
	{
		TestTrue(TEXT("OnDayNightChanged is blueprint assignable"), ChangedProperty->HasAnyPropertyFlags(CPF_BlueprintAssignable));
	}

	TestFalse(TEXT("Day night manager does not tick by default"), Defaults->PrimaryActorTick.bCanEverTick);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDayNightManagerBehaviorTest, "Dispatch.DayNight.Manager.Behavior", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDayNightManagerBehaviorTest::RunTest(const FString& Parameters)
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
	TestNotNull(TEXT("Day night manager spawned"), Manager);
	TestNotNull(TEXT("Day actor spawned"), DayActor);
	TestNotNull(TEXT("Night actor spawned"), NightActor);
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

	TestTrue(TEXT("DayActors can be assigned through reflected array"), Dispatch::Tests::SetActorArray(Manager, TEXT("DayActors"), {DayActor}));
	TestTrue(TEXT("NightActors can be assigned through reflected array"), Dispatch::Tests::SetActorArray(Manager, TEXT("NightActors"), {NightActor}));

	Manager->SetDayNight(false);

	bool bIsDay = true;
	TestTrue(TEXT("bIsDay can be read after night switch"), Dispatch::Tests::GetBoolPropertyValue(Manager, TEXT("bIsDay"), bIsDay));
	TestFalse(TEXT("SetDayNight(false) stores night state"), bIsDay);
	TestTrue(TEXT("Day actor hidden at night"), DayActor->IsHidden());
	TestFalse(TEXT("Night actor visible at night"), NightActor->IsHidden());
	TestFalse(TEXT("Day component hidden at night"), DayComponent->IsVisible());
	TestTrue(TEXT("Night component visible at night"), NightComponent->IsVisible());
	TestEqual(TEXT("Night time text is localized for HUD"), Manager->GetTimeOfDayText().ToString(), FString(TEXT("黑夜")));

	UDayNightTestListener* Listener = NewObject<UDayNightTestListener>();
	TestNotNull(TEXT("Day night event listener can be created"), Listener);
	if (Listener)
	{
		Manager->OnDayNightChanged.AddDynamic(Listener, &UDayNightTestListener::HandleDayNightChanged);
	}

	Manager->EndCurrentDay();
	TestTrue(TEXT("bIsDay can be read after EndCurrentDay"), Dispatch::Tests::GetBoolPropertyValue(Manager, TEXT("bIsDay"), bIsDay));
	TestFalse(TEXT("EndCurrentDay switches to night"), bIsDay);
	if (Listener)
	{
		TestEqual(TEXT("Night event keeps the current day"), Listener->ReceivedDay, 1);
		TestFalse(TEXT("Night event reports night"), Listener->bReceivedIsDay);
		TestEqual(TEXT("Night transition broadcasts once"), Listener->BroadcastCount, 1);
	}

	Manager->StartNextDay();
	int32 CurrentDay = 0;
	TestTrue(TEXT("CurrentDay can be read after StartNextDay"), Dispatch::Tests::GetIntPropertyValue(Manager, TEXT("CurrentDay"), CurrentDay));
	TestEqual(TEXT("StartNextDay increments the day"), CurrentDay, 2);
	TestTrue(TEXT("bIsDay can be read after StartNextDay"), Dispatch::Tests::GetBoolPropertyValue(Manager, TEXT("bIsDay"), bIsDay));
	TestTrue(TEXT("StartNextDay switches to day"), bIsDay);
	TestFalse(TEXT("Day actor visible during day"), DayActor->IsHidden());
	TestTrue(TEXT("Night actor hidden during day"), NightActor->IsHidden());
	TestTrue(TEXT("Day component visible during day"), DayComponent->IsVisible());
	TestFalse(TEXT("Night component hidden during day"), NightComponent->IsVisible());
	if (Listener)
	{
		TestEqual(TEXT("Day event reports the incremented date"), Listener->ReceivedDay, 2);
		TestTrue(TEXT("Day event reports daytime"), Listener->bReceivedIsDay);
		TestEqual(TEXT("Both transitions broadcast"), Listener->BroadcastCount, 2);
	}

	TestEqual(TEXT("Current day text is suitable for HUD day binding"), Manager->GetCurrentDayText().ToString(), FString(TEXT("2")));
	TestEqual(TEXT("Time text is suitable for HUD time binding"), Manager->GetTimeOfDayText().ToString(), FString(TEXT("白天")));

	return true;
}
#endif


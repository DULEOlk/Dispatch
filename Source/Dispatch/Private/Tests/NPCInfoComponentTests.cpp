#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/NPCInfoComponent.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCInfoSchemaTest,
	"Dispatch.NPC.Info.Schema",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCInfoSchemaTest::RunTest(const FString& Parameters)
{
	auto TestEnumEntry = [this](const UEnum* Enum, int32 Index, const TCHAR* ExpectedName, const TCHAR* ExpectedDisplayName)
	{
		if (!Enum)
		{
			return;
		}

		TestEqual(
			FString::Printf(TEXT("%s entry %d name"), *Enum->GetName(), Index),
			Enum->GetNameStringByIndex(Index),
			FString(ExpectedName));
		TestEqual(
			FString::Printf(TEXT("%s entry %d display name"), *Enum->GetName(), Index),
			Enum->GetDisplayNameTextByIndex(Index).ToString(),
			FString(ExpectedDisplayName));
	};

	const UEnum* BodyStateEnum = FindObject<UEnum>(nullptr, TEXT("/Script/Dispatch.ENPCBodyState"));
	TestNotNull(TEXT("ENPCBodyState exists"), BodyStateEnum);
	if (BodyStateEnum)
	{
		TestTrue(TEXT("ENPCBodyState is BlueprintType"), BodyStateEnum->HasMetaData(TEXT("BlueprintType")));
	}
	TestEnumEntry(BodyStateEnum, 0, TEXT("Healthy"), TEXT("健康"));
	TestEnumEntry(BodyStateEnum, 1, TEXT("Fatigued"), TEXT("疲劳"));
	TestEnumEntry(BodyStateEnum, 2, TEXT("Injured"), TEXT("受伤"));
	TestEnumEntry(BodyStateEnum, 3, TEXT("SeriouslyInjured"), TEXT("重伤"));

	const UEnum* CurrentStateEnum = FindObject<UEnum>(nullptr, TEXT("/Script/Dispatch.ENPCCurrentState"));
	TestNotNull(TEXT("ENPCCurrentState exists"), CurrentStateEnum);
	if (CurrentStateEnum)
	{
		TestTrue(TEXT("ENPCCurrentState is BlueprintType"), CurrentStateEnum->HasMetaData(TEXT("BlueprintType")));
	}
	TestEnumEntry(CurrentStateEnum, 0, TEXT("Idle"), TEXT("空闲"));
	TestEnumEntry(CurrentStateEnum, 1, TEXT("Talking"), TEXT("交谈中"));
	TestEnumEntry(CurrentStateEnum, 2, TEXT("Working"), TEXT("工作中"));
	TestEnumEntry(CurrentStateEnum, 3, TEXT("OnCommission"), TEXT("执行委托中"));
	TestEnumEntry(CurrentStateEnum, 4, TEXT("Resting"), TEXT("休息中"));
	TestEnumEntry(CurrentStateEnum, 5, TEXT("Unavailable"), TEXT("不可派遣"));

	const UEnum* TrustLevelEnum = FindObject<UEnum>(nullptr, TEXT("/Script/Dispatch.ENPCTrustLevel"));
	TestNotNull(TEXT("ENPCTrustLevel exists"), TrustLevelEnum);
	if (TrustLevelEnum)
	{
		TestTrue(TEXT("ENPCTrustLevel is BlueprintType"), TrustLevelEnum->HasMetaData(TEXT("BlueprintType")));
	}
	TestEnumEntry(TrustLevelEnum, 0, TEXT("Stranger"), TEXT("陌生"));
	TestEnumEntry(TrustLevelEnum, 1, TEXT("Neutral"), TEXT("普通"));
	TestEnumEntry(TrustLevelEnum, 2, TEXT("Friendly"), TEXT("友好"));
	TestEnumEntry(TrustLevelEnum, 3, TEXT("Trusted"), TEXT("信任"));
	TestEnumEntry(TrustLevelEnum, 4, TEXT("Close"), TEXT("亲密"));

	UScriptStruct* NPCInfoStruct = FNPCInfo::StaticStruct();
	TestNotNull(TEXT("FNPCInfo exists"), NPCInfoStruct);
	if (!NPCInfoStruct)
	{
		return false;
	}

	const FNameProperty* NPCIDProperty = FindFProperty<FNameProperty>(NPCInfoStruct, TEXT("NPCID"));
	TestNotNull(TEXT("NPCID is an FName"), NPCIDProperty);
	if (NPCIDProperty)
	{
		TestEqual(TEXT("NPCID category"), NPCIDProperty->GetMetaData(TEXT("Category")), FString(TEXT("NPC|Internal")));
		TestTrue(TEXT("NPCID is advanced"), NPCIDProperty->HasAnyPropertyFlags(CPF_AdvancedDisplay));
	}

	for (const FName PropertyName : {TEXT("DisplayName"), TEXT("BodyState"), TEXT("CurrentState"), TEXT("TrustLevel"), TEXT("Description")})
	{
		const FProperty* Property = FindFProperty<FProperty>(NPCInfoStruct, PropertyName);
		TestNotNull(FString::Printf(TEXT("%s exists"), *PropertyName.ToString()), Property);
		if (Property)
		{
			TestEqual(
				FString::Printf(TEXT("%s category"), *PropertyName.ToString()),
				Property->GetMetaData(TEXT("Category")),
				FString(TEXT("NPC|Info")));
		}
	}

	const FTextProperty* DescriptionProperty = FindFProperty<FTextProperty>(NPCInfoStruct, TEXT("Description"));
	TestNotNull(TEXT("Description is FText"), DescriptionProperty);
	if (DescriptionProperty)
	{
		TestTrue(TEXT("Description is multiline"), DescriptionProperty->HasMetaData(TEXT("MultiLine")));
	}

	for (const FName LegacyPropertyName : {TEXT("JobTitle"), TEXT("Personality"), TEXT("Trust"), TEXT("Energy"), TEXT("Skills"), TEXT("Weaknesses")})
	{
		TestNull(
			FString::Printf(TEXT("Legacy property %s is removed"), *LegacyPropertyName.ToString()),
			FindFProperty<FProperty>(NPCInfoStruct, LegacyPropertyName));
	}

	const UFunction* GetNPCInfoFunction = UNPCInfoComponent::StaticClass()->FindFunctionByName(TEXT("GetNPCInfo"));
	TestNotNull(TEXT("GetNPCInfo remains available"), GetNPCInfoFunction);
	if (GetNPCInfoFunction)
	{
		TestTrue(TEXT("GetNPCInfo remains BlueprintCallable"), GetNPCInfoFunction->HasAnyFunctionFlags(FUNC_BlueprintCallable));
	}

	for (const FName LegacyFunctionName : {TEXT("SetTrust"), TEXT("AddTrust"), TEXT("SetEnergy"), TEXT("HasSkill")})
	{
		TestNull(
			FString::Printf(TEXT("Legacy function %s is removed"), *LegacyFunctionName.ToString()),
			UNPCInfoComponent::StaticClass()->FindFunctionByName(LegacyFunctionName));
	}

	return true;
}

#endif

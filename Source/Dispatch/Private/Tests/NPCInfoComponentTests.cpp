#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Component/NPCInfoComponent.h"
#include "NPC/NPCDefinition.h"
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

	const UEnum* MoodStateEnum = FindObject<UEnum>(nullptr, TEXT("/Script/Dispatch.ENPCMoodState"));
	TestNotNull(TEXT("ENPCMoodState exists"), MoodStateEnum);
	if (MoodStateEnum)
	{
		TestTrue(TEXT("ENPCMoodState is BlueprintType"), MoodStateEnum->HasMetaData(TEXT("BlueprintType")));
	}
	TestEnumEntry(MoodStateEnum, 0, TEXT("Calm"), TEXT("平静"));
	TestEnumEntry(MoodStateEnum, 1, TEXT("Alert"), TEXT("警惕"));
	TestEnumEntry(MoodStateEnum, 2, TEXT("Uplifted"), TEXT("振奋"));
	TestEnumEntry(MoodStateEnum, 3, TEXT("Uneasy"), TEXT("不安"));
	TestEnumEntry(MoodStateEnum, 4, TEXT("Downcast"), TEXT("低落"));
	TestEnumEntry(MoodStateEnum, 5, TEXT("Unstable"), TEXT("失控"));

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

	for (const FName PropertyName : {TEXT("DisplayName"), TEXT("BodyState"), TEXT("CurrentState"), TEXT("MoodState"), TEXT("TrustLevel"), TEXT("Description")})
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCInfoDefinitionRuntimeBoundaryTest,
	"Dispatch.NPC.Info.DefinitionRuntimeBoundary",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCInfoDefinitionRuntimeBoundaryTest::RunTest(const FString& Parameters)
{
	UNPCDefinition* Definition = NewObject<UNPCDefinition>();
	Definition->NPCID = TEXT("NPC.Stage5.Runtime");
	Definition->DisplayName = FText::FromString(TEXT("Initial Name"));
	Definition->Description = FText::FromString(TEXT("Initial Description"));
	Definition->InitialBodyState = ENPCBodyState::Fatigued;
	Definition->InitialCurrentState = ENPCCurrentState::Working;
	Definition->InitialMoodState = ENPCMoodState::Alert;
	Definition->InitialTrustLevel = ENPCTrustLevel::Friendly;

	UNPCInfoComponent* Component = NewObject<UNPCInfoComponent>();
	TestTrue(TEXT("A valid definition initializes the component"), Component->InitializeFromDefinition(Definition));
	TestEqual(TEXT("The component retains its definition"), Component->GetNPCDefinition(), Definition);

	Component->NPCInfo.BodyState = ENPCBodyState::Injured;
	Component->NPCInfo.CurrentState = ENPCCurrentState::Resting;
	Component->NPCInfo.MoodState = ENPCMoodState::Uneasy;
	Component->NPCInfo.TrustLevel = ENPCTrustLevel::Trusted;
	Definition->DisplayName = FText::FromString(TEXT("Authored Name"));
	Definition->Description = FText::FromString(TEXT("Authored Description"));
	Definition->InitialBodyState = ENPCBodyState::Healthy;
	Definition->InitialCurrentState = ENPCCurrentState::Idle;
	Definition->InitialMoodState = ENPCMoodState::Calm;
	Definition->InitialTrustLevel = ENPCTrustLevel::Stranger;

	const FNPCInfo RuntimeInfo = Component->GetNPCInfo();
	TestEqual(TEXT("Fixed ID comes from the definition"), RuntimeInfo.NPCID, Definition->NPCID);
	TestEqual(TEXT("Fixed name comes from the definition"), RuntimeInfo.DisplayName.ToString(), Definition->DisplayName.ToString());
	TestEqual(TEXT("Fixed description comes from the definition"), RuntimeInfo.Description.ToString(), Definition->Description.ToString());
	TestEqual(TEXT("Runtime body state is not reset by definition edits"), RuntimeInfo.BodyState, ENPCBodyState::Injured);
	TestEqual(TEXT("Runtime current state is not reset by definition edits"), RuntimeInfo.CurrentState, ENPCCurrentState::Resting);
	TestEqual(TEXT("Runtime mood state is not reset by definition edits"), RuntimeInfo.MoodState, ENPCMoodState::Uneasy);
	TestEqual(TEXT("Runtime trust is not reset by definition edits"), RuntimeInfo.TrustLevel, ENPCTrustLevel::Trusted);

	TestFalse(TEXT("A null definition is rejected"), Component->InitializeFromDefinition(nullptr));
	TestEqual(TEXT("A rejected definition does not replace the binding"), Component->GetNPCDefinition(), Definition);

	UNPCInfoComponent* LegacyComponent = NewObject<UNPCInfoComponent>();
	LegacyComponent->NPCInfo.NPCID = TEXT("NPC.Legacy");
	LegacyComponent->NPCInfo.DisplayName = FText::FromString(TEXT("Legacy Name"));
	TestEqual(TEXT("An unbound component preserves legacy authored info"), LegacyComponent->GetNPCInfo().NPCID, FName(TEXT("NPC.Legacy")));
	TestEqual(TEXT("An unbound component preserves legacy authored display name"), LegacyComponent->GetNPCInfo().DisplayName.ToString(), FString(TEXT("Legacy Name")));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNPCInfoRuntimeStateNotificationTest,
	"Dispatch.NPC.Info.RuntimeStateNotification",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNPCInfoRuntimeStateNotificationTest::RunTest(const FString& Parameters)
{
	UNPCInfoComponent* Component = NewObject<UNPCInfoComponent>();
	int32 NotificationCount = 0;
	FNPCInfo LastPrevious;
	FNPCInfo LastCurrent;
	const FDelegateHandle Handle = Component->OnNPCInfoChangedNative.AddLambda(
		[&NotificationCount, &LastPrevious, &LastCurrent](const FNPCInfo& Previous, const FNPCInfo& Current)
		{
			++NotificationCount;
			LastPrevious = Previous;
			LastCurrent = Current;
		});

	TestTrue(TEXT("Body state changes once"), Component->SetBodyState(ENPCBodyState::Injured));
	TestFalse(TEXT("Repeating the body state is idempotent"), Component->SetBodyState(ENPCBodyState::Injured));
	TestTrue(TEXT("Current state changes once"), Component->SetCurrentState(ENPCCurrentState::Resting));
	TestFalse(TEXT("Repeating the current state is idempotent"), Component->SetCurrentState(ENPCCurrentState::Resting));
	TestTrue(TEXT("Mood state changes once"), Component->SetMoodState(ENPCMoodState::Alert));
	TestFalse(TEXT("Repeating the mood state is idempotent"), Component->SetMoodState(ENPCMoodState::Alert));
	TestTrue(TEXT("Trust changes once"), Component->SetTrustLevel(ENPCTrustLevel::Friendly));
	TestFalse(TEXT("Repeating trust is idempotent"), Component->SetTrustLevel(ENPCTrustLevel::Friendly));

	Component->OnNPCInfoChangedNative.Remove(Handle);
	TestEqual(TEXT("Only real mutations notify"), NotificationCount, 4);
	TestEqual(TEXT("The last notification includes previous trust"), LastPrevious.TrustLevel, ENPCTrustLevel::Stranger);
	TestEqual(TEXT("The last notification includes current trust"), LastCurrent.TrustLevel, ENPCTrustLevel::Friendly);
	TestEqual(TEXT("Earlier runtime state remains in the notification"), LastCurrent.BodyState, ENPCBodyState::Injured);
	TestEqual(TEXT("Current runtime state remains in the notification"), LastCurrent.CurrentState, ENPCCurrentState::Resting);
	TestEqual(TEXT("Current mood remains in the notification"), LastCurrent.MoodState, ENPCMoodState::Alert);

	return true;
}

#endif

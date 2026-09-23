#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"

#include "Commission/CommissionDefinition.h"
#include "StoryWorkspace/StoryCommissionPreviewData.h"
#include "Widget/CommissionSelectionUIBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FStoryCommissionPreviewDataIsolationTest,
	"Dispatch.Editor.StoryWorkspace.CommissionPreviewData.Isolation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStoryCommissionPreviewDataIsolationTest::RunTest(const FString& Parameters)
{
	UCommissionSelectionUIBase* SessionOwner = NewObject<UCommissionSelectionUIBase>(
		GetTransientPackage(), NAME_None, RF_Transient);
	const TArray<UCommissionDefinition*> Definitions =
		FStoryCommissionPreviewData::CreateTransientDefinitions(SessionOwner);

	TestEqual(TEXT("Preview creates exactly three commission cards"),
		Definitions.Num(), 3);
	const TArray<FName> ExpectedIDs = {
		TEXT("Preview.Commission.HeartlessDeer"),
		TEXT("Preview.Commission.SilentBell"),
		TEXT("Preview.Commission.MissingMerchant")};
	const TArray<FString> ExpectedTitles = {
		TEXT("没有心脏的鹿"),
		TEXT("不能敲响的钟"),
		TEXT("消失的商队")};

	for (int32 Index = 0; Index < Definitions.Num(); ++Index)
	{
		UCommissionDefinition* Definition = Definitions[Index];
		TestNotNull(FString::Printf(TEXT("Definition %d exists"), Index), Definition);
		if (!Definition)
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("Definition %d has stable preview ID"), Index),
			Definition->CommissionID, ExpectedIDs[Index]);
		TestEqual(FString::Printf(TEXT("Definition %d has recognizable title"), Index),
			Definition->GetResolvedPresentation().Title.ToString(), ExpectedTitles[Index]);
		TestTrue(FString::Printf(TEXT("Definition %d is owned by the preview session"), Index),
			Definition->GetOuter() == SessionOwner);
		TestTrue(FString::Printf(TEXT("Definition %d is transient"), Index),
			Definition->HasAnyFlags(RF_Transient));
		TestFalse(FString::Printf(TEXT("Definition %d is not a savable asset"), Index),
			Definition->HasAnyFlags(RF_Public | RF_Standalone));
		TestEqual(FString::Printf(TEXT("Definition %d keeps three preparation slots"), Index),
			Definition->MaxPreparationSlots, 3);
	}

	TestFalse(TEXT("Transient preview data never dirties the transient package"),
		GetTransientPackage()->IsDirty());
	return true;
}

#endif

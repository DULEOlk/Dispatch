#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StoryWorkspace/StoryCommissionPreviewSession.h"
#include "StoryWorkspace/SStoryValidationPreview.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Engine/Texture2D.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryCommissionPreviewPreparationAuthoringTest,
	"Dispatch.Editor.StoryWorkspace.CommissionAssets.PreviewPreparationsEditable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryCommissionPreviewPreparationAuthoringTest::RunTest(const FString& Parameters)
{
	const UScriptStruct* EntryStruct = FStoryCommissionPreviewAssetEntry::StaticStruct();
	const FProperty* PreviewArray = EntryStruct->FindPropertyByName(TEXT("PreviewPreparations"));
	if (!TestNotNull(TEXT("Preview preparations appear in the Story Workspace entry"), PreviewArray)) return false;
	TestTrue(TEXT("Designer can add preview preparations"), PreviewArray->HasAnyPropertyFlags(CPF_Edit));

	const UScriptStruct* ViewStruct = FCommissionPreparationViewData::StaticStruct();
	for (const TCHAR* FieldName : {TEXT("Preparation"), TEXT("DisplayName"), TEXT("Description"), TEXT("Icon"), TEXT("AvailableCount")})
	{
		const FProperty* Field = ViewStruct->FindPropertyByName(FieldName);
		if (!TestNotNull(FString::Printf(TEXT("%s field exists"), FieldName), Field)) continue;
		TestTrue(FString::Printf(TEXT("%s is editable in the preview array"), FieldName),
			Field->HasAnyPropertyFlags(CPF_Edit) && !Field->HasAnyPropertyFlags(CPF_EditConst));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryCommissionPreviewPreparationDetailsTest,
	"Dispatch.Editor.StoryWorkspace.CommissionAssets.PreviewPreparationDetailsVisible",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryCommissionPreviewPreparationDetailsTest::RunTest(const FString& Parameters)
{
	const FProperty* Root = UStoryWorkspaceEditorSettings::StaticClass()->FindPropertyByName(TEXT("CommissionPreviewAssets"));
	const FProperty* ItemName = FCommissionPreparationViewData::StaticStruct()->FindPropertyByName(TEXT("DisplayName"));
	const FProperty* ItemID = FCommissionPreparationRef::StaticStruct()->FindPropertyByName(TEXT("ContentID"));
	if (!TestNotNull(TEXT("Commission settings array"), Root)
		|| !TestNotNull(TEXT("Preview item name"), ItemName)
		|| !TestNotNull(TEXT("Preview item ID"), ItemID)) return false;
	TestTrue(TEXT("Commission array remains visible"), SStoryValidationPreview::IsCommissionPreviewPropertyVisible(*Root));
	TestTrue(TEXT("Nested preview name is visible"), SStoryValidationPreview::IsCommissionPreviewPropertyVisible(*ItemName));
	TestTrue(TEXT("Nested preparation ID is visible"), SStoryValidationPreview::IsCommissionPreviewPropertyVisible(*ItemID));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStoryCommissionAssetSessionTest,
	"Dispatch.Editor.StoryWorkspace.CommissionAssets.SnapshotAndRefresh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FStoryCommissionAssetSessionTest::RunTest(const FString& Parameters)
{
	auto* Source = NewObject<UCommissionDefinition>();
	Source->CommissionID = TEXT("AuthoredCommission");
	Source->Presentation.Title = FText::FromString(TEXT("Edited title A"));
	Source->Presentation.Description = FText::FromString(TEXT("Authored description"));
	Source->SpecialRequirements = FText::FromString(TEXT("Authored requirement"));
	Source->DefaultPreviewReactionText = FText::FromString(TEXT("Authored reaction"));
	auto* Image = NewObject<UTexture2D>();
	Source->Presentation.DetailImage = Image;
	auto* NPC = NewObject<UNPCDefinition>();
	NPC->NPCID = TEXT("AuthoredNPC");
	NPC->DisplayName = FText::FromString(TEXT("Authored name"));
	NPC->Profession = FText::FromString(TEXT("Authored profession"));
	NPC->Description = FText::FromString(TEXT("Authored biography"));
	NPC->DispatchStatusText = FText::FromString(TEXT("Authored state"));
	auto* Portrait = NewObject<UTexture2D>();
	NPC->Portrait = Portrait;
	FStoryCommissionPreviewAssetEntry Entry;
	Entry.Commission = Source;
	Entry.NPC = NPC;
	auto* Session = NewObject<UStoryCommissionPreviewSession>();
	FText Error;
	Source->GetPackage()->SetDirtyFlag(false);
	if (!TestTrue(TEXT("Reads supplied asset references"), Session->Initialize(true, {Entry}, Error))) return false;
	TestFalse(TEXT("Initialization does not dirty formal source packages"), Source->GetPackage()->IsDirty());
	auto Choices = Session->GetCommissions();
	if (!TestEqual(TEXT("One configured choice stays one"), Choices.Num(), 1)) return false;
	TestNotEqual(TEXT("Does not expose source for runtime mutation"), Choices[0], Source);
	TestTrue(TEXT("Snapshot transient"), Choices[0]->HasAnyFlags(RF_Transient));
	TestFalse(TEXT("Snapshot cannot be saved as asset"), Choices[0]->HasAnyFlags(RF_Public | RF_Standalone));
	auto* Widget = NewObject<UCommissionDispatchUIBase>();
	if (!TestTrue(TEXT("Selected snapshot reaches stage two"), Session->Present(Choices[0], Widget))) return false;
	TestEqual(TEXT("Title from DA"), Widget->Presentation.CommissionTitle.ToString(), FString(TEXT("Edited title A")));
	TestEqual(TEXT("Description from DA"), Widget->Presentation.CommissionDescription.ToString(), FString(TEXT("Authored description")));
	TestEqual(TEXT("Requirement from DA"), Widget->Presentation.SpecialRequirements.ToString(), FString(TEXT("Authored requirement")));
	TestEqual(TEXT("Commission image from DA"), Widget->Presentation.CommissionImage.Get(), Image);
	TestEqual(TEXT("NPC name and profession"), Widget->Presentation.NPCName.ToString(), FString(TEXT("Authored name · Authored profession")));
	TestEqual(TEXT("NPC image from DA"), Widget->Presentation.NPCPortrait.Get(), Portrait);
	TestEqual(TEXT("NPC biography from DA"), Widget->Presentation.NPCDescription.ToString(), FString(TEXT("Authored biography")));
	TestEqual(TEXT("NPC state from DA"), Widget->Presentation.NPCStatus.ToString(), FString(TEXT("Authored state")));
	TestEqual(TEXT("Reaction from selected commission"), Widget->Presentation.NPCReaction.ToString(), FString(TEXT("Authored reaction")));
	Choices[0]->Presentation.Title = FText::FromString(TEXT("Runtime mutation"));
	TestEqual(TEXT("Runtime changes do not write source"), Source->Presentation.Title.ToString(), FString(TEXT("Edited title A")));
	TestFalse(TEXT("Runtime snapshot mutation does not dirty formal source packages"), Source->GetPackage()->IsDirty());
	Source->Presentation.Title = FText::FromString(TEXT("Edited title B"));
	NPC->Description = FText::FromString(TEXT("Edited biography B"));
	NPC->Portrait.Reset();
	TestTrue(TEXT("Reopen reads latest authoring values"), Session->Initialize(true, {Entry}, Error));
	TestTrue(TEXT("Reopened choice can be displayed"), Session->Present(Session->GetCommissions()[0], Widget));
	TestEqual(TEXT("Edited title refreshed"), Widget->Presentation.CommissionTitle.ToString(), FString(TEXT("Edited title B")));
	TestEqual(TEXT("Edited NPC refreshed"), Widget->Presentation.NPCDescription.ToString(), FString(TEXT("Edited biography B")));
	TestNull(TEXT("Cleared portrait does not retain designer image"), Widget->Presentation.NPCPortrait.Get());
	TestFalse(TEXT("Foreign or expired selection rejected"), Session->Present(Choices[0], Widget));
	Session->Reset();
	TestTrue(TEXT("Session state released"), Session->GetCommissions().IsEmpty());
	TestFalse(TEXT("Reset does not dirty formal source packages"), Source->GetPackage()->IsDirty());
	TestFalse(TEXT("Fallback mode is rejected instead of creating C++ prose"), Session->Initialize(false, {}, Error));
	TestTrue(TEXT("Fallback rejection tells the designer to select formal DA pairs"),
		Error.ToString().Contains(TEXT("DA")));
	TestFalse(TEXT("Empty DA mode fails, never uses seeded text"), Session->Initialize(true, {}, Error));
	TestFalse(TEXT("Missing NPC fails"), Session->Initialize(true, {FStoryCommissionPreviewAssetEntry{Entry.Commission, nullptr}}, Error));
	return true;
}
#endif

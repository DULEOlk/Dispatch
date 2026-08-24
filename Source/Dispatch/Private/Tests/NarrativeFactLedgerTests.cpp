#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Story/Narrative/NarrativeFactLedger.h"

namespace Dispatch::NarrativeFactLedgerTests
{
static FStoryFactKey MakeKey(
	const EStoryFactType Type,
	const TCHAR* SourceAssetPath,
	const TCHAR* SubjectAssetPath,
	const FName SubID)
{
	FStoryFactKey Key;
	Key.Type = Type;
	Key.SourceAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(SourceAssetPath));
	Key.SubjectAsset = TSoftObjectPtr<UObject>(FSoftObjectPath(SubjectAssetPath));
	Key.SubID = SubID;
	return Key;
}

static FStoryFactRecord MakeRecord(const FStoryFactKey& Key, const FStoryFactValue& Value)
{
	FStoryFactRecord Record;
	Record.Key = Key;
	Record.Value = Value;
	Record.DayNumber = 4;
	Record.SourceEpisodeID = TEXT("Episode_04");
	Record.SourceNodeID = TEXT("Node_Choice");
	Record.Sequence = 99;
	return Record;
}

static FStoryFactRecord MakeSavedRecord(
	const FStoryFactKey& Key,
	const FStoryFactValue& Value,
	const int64 Sequence)
{
	FStoryFactRecord Record = MakeRecord(Key, Value);
	Record.Sequence = Sequence;
	return Record;
}

static void TestRecordEquals(
	FAutomationTestBase& Test,
	const TCHAR* What,
	const FStoryFactRecord& Actual,
	const FStoryFactRecord& Expected)
{
	Test.TestEqual(*FString::Printf(TEXT("%s key"), What), Actual.Key, Expected.Key);
	Test.TestEqual(*FString::Printf(TEXT("%s value"), What), Actual.Value, Expected.Value);
	Test.TestEqual(*FString::Printf(TEXT("%s day"), What), Actual.DayNumber, Expected.DayNumber);
	Test.TestEqual(*FString::Printf(TEXT("%s episode"), What), Actual.SourceEpisodeID, Expected.SourceEpisodeID);
	Test.TestEqual(*FString::Printf(TEXT("%s node"), What), Actual.SourceNodeID, Expected.SourceNodeID);
	Test.TestEqual(*FString::Printf(TEXT("%s sequence"), What), Actual.Sequence, Expected.Sequence);
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNarrativeFactLedgerTest, "Dispatch.Narrative.Facts.RecordFact", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeFactLedgerTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeFactLedgerTests;

	FNarrativeFactLedger Ledger;
	const FStoryFactKey BaseKey = MakeKey(
		EStoryFactType::DialogueChoice,
		TEXT("/Game/Test/DA_Episode.DA_Episode"),
		TEXT("/Game/Test/DA_Character.DA_Character"),
		TEXT("QuestionOne"));
	const FStoryFactRecord FirstRecord = MakeRecord(BaseKey, FStoryFactValue::MakeName(TEXT("Accepted")));
	FStoryFactRecord InvalidKeyRecord = FirstRecord;
	InvalidKeyRecord.Key.SourceAsset.Reset();
	FStoryFactRecord UnknownKeyTypeRecord = FirstRecord;
	UnknownKeyTypeRecord.Key.Type = static_cast<EStoryFactType>(255);
	FStoryFactRecord NoneValueRecord = FirstRecord;
	NoneValueRecord.Value = FStoryFactValue();
	FStoryFactRecord UnknownValueTypeRecord = FirstRecord;
	UnknownValueTypeRecord.Value.ValueType = static_cast<EStoryFactValueType>(255);

	TestFalse(TEXT("A live fact with a null source key is rejected"), Ledger.RecordFact(InvalidKeyRecord));
	TestFalse(TEXT("A live fact with an unknown key type is rejected"), Ledger.RecordFact(UnknownKeyTypeRecord));
	TestFalse(TEXT("A live fact with a None value is rejected"), Ledger.RecordFact(NoneValueRecord));
	TestFalse(TEXT("A live fact with an unknown value type is rejected"), Ledger.RecordFact(UnknownValueTypeRecord));
	TestEqual(TEXT("Rejected malformed live facts leave history empty"), Ledger.GetHistory().Num(), 0);

	TestTrue(TEXT("First fact write changes the ledger"), Ledger.RecordFact(FirstRecord));
	FStoryFactRecord LatestRecord;
	TestTrue(TEXT("First fact can be read as latest"), Ledger.TryGetLatestFact(BaseKey, LatestRecord));
	TestEqual(TEXT("Latest value is the first written value"), LatestRecord.Value, FStoryFactValue::MakeName(TEXT("Accepted")));
	TestEqual(TEXT("First changed fact receives sequence one"), LatestRecord.Sequence, static_cast<int64>(1));

	TestFalse(TEXT("Writing an identical fact does not change the ledger"), Ledger.RecordFact(FirstRecord));
	TestEqual(TEXT("Identical fact does not add history"), Ledger.GetHistory().Num(), 1);

	const FStoryFactRecord ChangedRecord = MakeRecord(BaseKey, FStoryFactValue::MakeName(TEXT("Declined")));
	TestTrue(TEXT("Writing a different value changes the ledger"), Ledger.RecordFact(ChangedRecord));
	TestTrue(TEXT("Changed fact updates latest value"), Ledger.TryGetLatestFact(BaseKey, LatestRecord));
	TestEqual(TEXT("Latest value reflects the changed fact"), LatestRecord.Value, FStoryFactValue::MakeName(TEXT("Declined")));
	TestEqual(TEXT("History retains both changed values"), Ledger.GetHistory().Num(), 2);
	TestEqual(TEXT("History retains the original value"), Ledger.GetHistory()[0].Value, FStoryFactValue::MakeName(TEXT("Accepted")));
	TestEqual(TEXT("History retains the changed value"), Ledger.GetHistory()[1].Value, FStoryFactValue::MakeName(TEXT("Declined")));
	TestEqual(TEXT("Changed fact receives sequence two"), Ledger.GetHistory()[1].Sequence, static_cast<int64>(2));

	const FStoryFactKey DifferentSourceKey = MakeKey(EStoryFactType::DialogueChoice, TEXT("/Game/Test/DA_OtherEpisode.DA_OtherEpisode"), TEXT("/Game/Test/DA_Character.DA_Character"), TEXT("QuestionOne"));
	const FStoryFactKey DifferentSubjectKey = MakeKey(EStoryFactType::DialogueChoice, TEXT("/Game/Test/DA_Episode.DA_Episode"), TEXT("/Game/Test/DA_OtherCharacter.DA_OtherCharacter"), TEXT("QuestionOne"));
	const FStoryFactKey DifferentSubIDKey = MakeKey(EStoryFactType::DialogueChoice, TEXT("/Game/Test/DA_Episode.DA_Episode"), TEXT("/Game/Test/DA_Character.DA_Character"), TEXT("QuestionTwo"));
	TestTrue(TEXT("Different source asset is a separate fact"), Ledger.RecordFact(MakeRecord(DifferentSourceKey, FStoryFactValue::MakeBool(true))));
	TestTrue(TEXT("Different subject asset is a separate fact"), Ledger.RecordFact(MakeRecord(DifferentSubjectKey, FStoryFactValue::MakeBool(true))));
	TestTrue(TEXT("Different sub-ID is a separate fact"), Ledger.RecordFact(MakeRecord(DifferentSubIDKey, FStoryFactValue::MakeBool(true))));
	TestEqual(TEXT("Distinct asset identities do not overwrite the base fact"), Ledger.GetHistory().Num(), 5);
	TestTrue(TEXT("Original key remains present"), Ledger.TryGetLatestFact(BaseKey, LatestRecord));
	TestEqual(TEXT("Original key retains its changed value"), LatestRecord.Value, FStoryFactValue::MakeName(TEXT("Declined")));

	Ledger.Reset();
	TestFalse(TEXT("Reset clears latest values"), Ledger.HasFact(BaseKey));
	TestFalse(TEXT("Reset prevents reading cleared latest values"), Ledger.TryGetLatestFact(BaseKey, LatestRecord));
	TestEqual(TEXT("Reset clears history"), Ledger.GetHistory().Num(), 0);
	TestTrue(TEXT("First write after reset changes the ledger"), Ledger.RecordFact(FirstRecord));
	TestEqual(TEXT("Reset restarts the sequence"), Ledger.GetHistory()[0].Sequence, static_cast<int64>(1));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeFactLedgerEventTest,
	"Dispatch.Narrative.Facts.RecordEvent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeFactLedgerEventTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeFactLedgerTests;

	FNarrativeFactLedger Ledger;
	const FStoryFactKey StateKey = MakeKey(
		EStoryFactType::StoryValue,
		TEXT("/Game/Test/DA_EventEpisode.DA_EventEpisode"),
		TEXT(""),
		TEXT("State"));
	const FStoryFactKey ExitKey = MakeKey(
		EStoryFactType::EpisodeExit,
		TEXT("/Game/Test/DA_EventEpisode.DA_EventEpisode"),
		TEXT("/Game/Test/DA_NextEpisode.DA_NextEpisode"),
		TEXT("Continue"));
	const FStoryFactRecord StateFact = MakeRecord(StateKey, FStoryFactValue::MakeInteger(1));
	const FStoryFactRecord ExitEvent = MakeRecord(ExitKey, FStoryFactValue::MakeName(TEXT("NextEntry")));
	FStoryFactRecord InvalidExitEvent = ExitEvent;
	InvalidExitEvent.Value = FStoryFactValue();

	TestFalse(TEXT("The event API rejects an ordinary state fact"), Ledger.RecordEvent(StateFact));
	TestFalse(TEXT("The state API rejects a runtime-owned EpisodeExit event"), Ledger.RecordFact(ExitEvent));
	TestFalse(TEXT("The event API rejects a malformed EpisodeExit event"), Ledger.RecordEvent(InvalidExitEvent));
	TestEqual(TEXT("Rejected writes leave event history empty"), Ledger.GetHistory().Num(), 0);
	TestTrue(TEXT("The event API appends the first EpisodeExit"), Ledger.RecordEvent(ExitEvent));
	TestTrue(TEXT("The event API appends an identical later EpisodeExit"), Ledger.RecordEvent(ExitEvent));
	TestEqual(TEXT("Identical EpisodeExit events remain chronological records"), Ledger.GetHistory().Num(), 2);
	if (Ledger.GetHistory().Num() == 2)
	{
		TestEqual(TEXT("The first event receives sequence one"), Ledger.GetHistory()[0].Sequence, static_cast<int64>(1));
		TestEqual(TEXT("The repeated event receives sequence two"), Ledger.GetHistory()[1].Sequence, static_cast<int64>(2));
	}
	FStoryFactRecord LatestExit;
	TestTrue(TEXT("The repeated event remains queryable as the latest exit"), Ledger.TryGetLatestFact(ExitKey, LatestExit));
	TestEqual(TEXT("The latest event carries the newest sequence"), LatestExit.Sequence, static_cast<int64>(2));

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNarrativeFactLedgerRestoreHistoryTest,
	"Dispatch.Narrative.Facts.RestoreHistory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNarrativeFactLedgerRestoreHistoryTest::RunTest(const FString& Parameters)
{
	using namespace Dispatch::NarrativeFactLedgerTests;

	const FStoryFactKey ChoiceKey = MakeKey(
		EStoryFactType::DialogueChoice,
		TEXT("/Game/Test/DA_RestoredEpisode.DA_RestoredEpisode"),
		TEXT("/Game/Test/DA_Character.DA_Character"),
		TEXT("QuestionOne"));
	const FStoryFactKey CounterKey = MakeKey(
		EStoryFactType::StoryValue,
		TEXT("/Game/Test/DA_RestoredEpisode.DA_RestoredEpisode"),
		TEXT("/Game/Test/DA_Character.DA_Character"),
		TEXT("Counter"));
	const FStoryFactKey CampaignEndKey = MakeKey(
		EStoryFactType::EpisodeExit,
		TEXT("/Game/Test/DA_RestoredEpisode.DA_RestoredEpisode"),
		TEXT(""),
		TEXT("CampaignEnd"));
	const TArray<FStoryFactRecord> SavedHistory = {
		MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeName(TEXT("Accepted")), 1),
		MakeSavedRecord(CounterKey, FStoryFactValue::MakeInteger(4), 2),
		MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeName(TEXT("Declined")), 3),
		MakeSavedRecord(CampaignEndKey, FStoryFactValue::MakeName(NAME_None), 4),
		MakeSavedRecord(CampaignEndKey, FStoryFactValue::MakeName(NAME_None), 5)
	};

	FNarrativeFactLedger RestoredLedger;
	FText Error;
	TestTrue(TEXT("A valid saved history restores atomically"), RestoredLedger.RestoreHistory(SavedHistory, Error));
	TestTrue(TEXT("A successful restore clears its error"), Error.IsEmpty());
	TestEqual(TEXT("Restore preserves the exact history size"), RestoredLedger.GetHistory().Num(), SavedHistory.Num());
	for (int32 Index = 0; Index < SavedHistory.Num() && Index < RestoredLedger.GetHistory().Num(); ++Index)
	{
		TestRecordEquals(
			*this,
			*FString::Printf(TEXT("Restored history record %d"), Index),
			RestoredLedger.GetHistory()[Index],
			SavedHistory[Index]);
	}

	FStoryFactRecord LatestChoice;
	TestTrue(TEXT("Restore rebuilds the latest-value index"), RestoredLedger.TryGetLatestFact(ChoiceKey, LatestChoice));
	TestEqual(TEXT("The latest restored value comes from the last matching record"), LatestChoice.Value, FStoryFactValue::MakeName(TEXT("Declined")));
	TestEqual(TEXT("The latest restored record preserves its sequence"), LatestChoice.Sequence, static_cast<int64>(3));
	const FStoryFactKey AfterRestoreKey = MakeKey(
		EStoryFactType::StoryTag,
		TEXT("/Game/Test/DA_RestoredEpisode.DA_RestoredEpisode"),
		TEXT(""),
		TEXT("AfterRestore"));
	TestTrue(TEXT("A new fact can follow restored history"), RestoredLedger.RecordFact(MakeRecord(AfterRestoreKey, FStoryFactValue::MakeBool(true))));
	TestEqual(TEXT("The next fact continues after the saved sequence"), RestoredLedger.GetHistory().Last().Sequence, static_cast<int64>(6));

	struct FInvalidHistoryCase
	{
		const TCHAR* Description;
		TArray<FStoryFactRecord> History;
	};
	FStoryFactRecord InvalidKey = MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeBool(true), 1);
	InvalidKey.Key.SourceAsset.Reset();
	FStoryFactRecord InvalidKeyType = MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeBool(true), 1);
	InvalidKeyType.Key.Type = static_cast<EStoryFactType>(255);
	FStoryFactRecord NoneValue = MakeSavedRecord(ChoiceKey, FStoryFactValue(), 1);
	FStoryFactRecord InvalidValue = MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeBool(true), 1);
	InvalidValue.Value.ValueType = static_cast<EStoryFactValueType>(255);
	const TArray<FInvalidHistoryCase> InvalidCases = {
		{ TEXT("A history with a null source key is rejected"), { InvalidKey } },
		{ TEXT("A history with an unknown key type is rejected"), { InvalidKeyType } },
		{ TEXT("A history with a None value is rejected"), { NoneValue } },
		{ TEXT("A history with an unknown value type is rejected"), { InvalidValue } },
		{ TEXT("A history with a non-positive sequence is rejected"), { MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeBool(true), 0) } },
		{ TEXT("A history that does not start at sequence one is rejected"), { MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeBool(true), 2) } },
		{
			TEXT("A history with a sequence gap is rejected"),
			{
				MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeBool(true), 1),
				MakeSavedRecord(CounterKey, FStoryFactValue::MakeInteger(1), 3)
			}
		},
		{
			TEXT("A duplicate identical no-change record is rejected"),
			{
				MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeName(TEXT("Accepted")), 1),
				MakeSavedRecord(CounterKey, FStoryFactValue::MakeInteger(1), 2),
				MakeSavedRecord(ChoiceKey, FStoryFactValue::MakeName(TEXT("Accepted")), 3)
			}
		}
	};

	for (const FInvalidHistoryCase& InvalidCase : InvalidCases)
	{
		FNarrativeFactLedger ExistingLedger;
		const FStoryFactKey ExistingKey = MakeKey(
			EStoryFactType::StoryTag,
			TEXT("/Game/Test/DA_ExistingEpisode.DA_ExistingEpisode"),
			TEXT(""),
			TEXT("PreserveMe"));
		const FStoryFactRecord ExistingRecord = MakeRecord(ExistingKey, FStoryFactValue::MakeBool(true));
		ExistingLedger.RecordFact(ExistingRecord);
		Error = FText::GetEmpty();
		TestFalse(InvalidCase.Description, ExistingLedger.RestoreHistory(InvalidCase.History, Error));
		TestTrue(TEXT("A rejected history reports an actionable error"), !Error.IsEmpty());
		TestEqual(TEXT("A rejected history preserves the existing history size"), ExistingLedger.GetHistory().Num(), 1);
		if (ExistingLedger.GetHistory().Num() == 1)
		{
			FStoryFactRecord ExpectedExistingRecord = ExistingRecord;
			ExpectedExistingRecord.Sequence = 1;
			TestRecordEquals(*this, TEXT("Preserved existing record"), ExistingLedger.GetHistory()[0], ExpectedExistingRecord);
		}
		TestTrue(TEXT("A rejected history preserves the existing latest value"), ExistingLedger.HasFact(ExistingKey));
		TestTrue(TEXT("A new write succeeds after a rejected restore"), ExistingLedger.RecordFact(MakeRecord(CounterKey, FStoryFactValue::MakeInteger(2))));
		TestEqual(TEXT("A rejected restore preserves the existing next sequence"), ExistingLedger.GetHistory().Last().Sequence, static_cast<int64>(2));
	}

	FNarrativeFactLedger LiveLedger;
	TestTrue(
		TEXT("A valid ordinary live record is accepted before roundtrip"),
		LiveLedger.RecordFact(MakeRecord(ChoiceKey, FStoryFactValue::MakeName(TEXT("Accepted")))));
	TestTrue(
		TEXT("A valid live event is accepted before roundtrip"),
		LiveLedger.RecordEvent(MakeRecord(CampaignEndKey, FStoryFactValue::MakeName(NAME_None))));
	const TArray<FStoryFactRecord> LiveHistory = LiveLedger.GetHistory();
	FNarrativeFactLedger RoundTrippedLedger;
	TestTrue(
		TEXT("Every accepted live record roundtrips through RestoreHistory"),
		RoundTrippedLedger.RestoreHistory(LiveHistory, Error));
	TestEqual(TEXT("The live-history roundtrip preserves record count"), RoundTrippedLedger.GetHistory().Num(), LiveHistory.Num());
	for (int32 Index = 0; Index < LiveHistory.Num() && Index < RoundTrippedLedger.GetHistory().Num(); ++Index)
	{
		TestRecordEquals(
			*this,
			*FString::Printf(TEXT("Roundtripped live record %d"), Index),
			RoundTrippedLedger.GetHistory()[Index],
			LiveHistory[Index]);
	}

	return true;
}

#endif

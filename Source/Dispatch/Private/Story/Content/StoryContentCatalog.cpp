#include "Story/Content/StoryContentCatalog.h"

#include "Quest/ClueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Story/Content/StoryContentDefinition.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

namespace
{
template <typename DefinitionType>
void AppendContent(TArray<TSoftObjectPtr<UObject>>& OutContent, const TArray<TSoftObjectPtr<DefinitionType>>& Definitions)
{
	for (const TSoftObjectPtr<DefinitionType>& Definition : Definitions)
	{
		OutContent.Add(TSoftObjectPtr<UObject>(Definition.ToSoftObjectPath()));
	}
}

FString DescribeContent(const TSoftObjectPtr<UObject>& Content)
{
	return Content.IsNull() ? TEXT("<null>") : Content.ToSoftObjectPath().ToString();
}

struct FInferencePairKey
{
	FName First;
	FName Second;

	friend bool operator==(const FInferencePairKey& Left, const FInferencePairKey& Right)
	{
		return Left.First == Right.First && Left.Second == Right.Second;
	}

	friend uint32 GetTypeHash(const FInferencePairKey& Key)
	{
		return HashCombine(GetTypeHash(Key.First), GetTypeHash(Key.Second));
	}
};

FInferencePairKey MakeInferencePairKey(const FName FirstClueID, const FName SecondClueID)
{
	return FirstClueID.LexicalLess(SecondClueID)
		? FInferencePairKey{FirstClueID, SecondClueID}
		: FInferencePairKey{SecondClueID, FirstClueID};
}
}

void UStoryContentCatalog::GetAllContent(TArray<TSoftObjectPtr<UObject>>& OutContent) const
{
	OutContent.Reset();
	AppendContent(OutContent, Letters);
	AppendContent(OutContent, Dialogues);
	AppendContent(OutContent, NPCs);
	AppendContent(OutContent, Clues);
	AppendContent(OutContent, Inferences);
	AppendContent(OutContent, Commissions);
	AppendContent(OutContent, Days);
}

UObject* UStoryContentCatalog::FindContentByID(const FName ContentID) const
{
	if (ContentID.IsNone())
	{
		return nullptr;
	}

	TArray<TSoftObjectPtr<UObject>> Content;
	GetAllContent(Content);
	for (const TSoftObjectPtr<UObject>& Entry : Content)
	{
		if (IStoryContentDefinition* Definition = Cast<IStoryContentDefinition>(Entry.LoadSynchronous()))
		{
			if (Definition->GetStoryContentID() == ContentID)
			{
				return Cast<UObject>(Definition);
			}
		}
	}

	return nullptr;
}

UInferenceDefinition* UStoryContentCatalog::FindInferenceForPair(
	const FName FirstClueID,
	const FName SecondClueID) const
{
	if (FirstClueID.IsNone() || SecondClueID.IsNone() || FirstClueID == SecondClueID)
	{
		return nullptr;
	}

	for (const TSoftObjectPtr<UInferenceDefinition>& InferenceReference : Inferences)
	{
		UInferenceDefinition* Inference = InferenceReference.LoadSynchronous();
		if (Inference != nullptr && Inference->MatchesClues(FirstClueID, SecondClueID))
		{
			return Inference;
		}
	}
	return nullptr;
}

bool UStoryContentCatalog::ContainsContent(const UObject* Content) const
{
	return Content != nullptr && ContainsContent(FSoftObjectPath(Content));
}

bool UStoryContentCatalog::ContainsContent(const FSoftObjectPath& ContentPath) const
{
	if (!ContentPath.IsValid())
	{
		return false;
	}

	TArray<TSoftObjectPtr<UObject>> Content;
	GetAllContent(Content);
	for (const TSoftObjectPtr<UObject>& Entry : Content)
	{
		if (Entry.ToSoftObjectPath() == ContentPath)
		{
			return true;
		}
	}

	return false;
}

bool UStoryContentCatalog::ValidateDefinition(TArray<FText>& OutErrors) const
{
	OutErrors.Reset();
	TArray<TSoftObjectPtr<UObject>> Content;
	GetAllContent(Content);

	TSet<FSoftObjectPath> RegisteredPaths;
	for (const TSoftObjectPtr<UObject>& Entry : Content)
	{
		if (!Entry.IsNull())
		{
			RegisteredPaths.Add(Entry.ToSoftObjectPath());
		}
	}

	TMap<FName, FSoftObjectPath> RegisteredIDs;
	for (const TSoftObjectPtr<UObject>& Entry : Content)
	{
		const FString EntryDescription = DescribeContent(Entry);
		if (Entry.IsNull())
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Catalog entry %s is null."), *EntryDescription)));
			continue;
		}

		UObject* Object = Entry.LoadSynchronous();
		if (Object == nullptr)
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Catalog entry %s could not be loaded."), *EntryDescription)));
			continue;
		}

		IStoryContentDefinition* Definition = Cast<IStoryContentDefinition>(Object);
		if (Definition == nullptr)
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Catalog entry %s does not implement IStoryContentDefinition."), *EntryDescription)));
			continue;
		}

		const FName ContentID = Definition->GetStoryContentID();
		if (ContentID.IsNone())
		{
			OutErrors.Add(FText::FromString(FString::Printf(TEXT("Catalog entry %s has an empty content ID."), *EntryDescription)));
		}
		else if (const FSoftObjectPath* ExistingPath = RegisteredIDs.Find(ContentID))
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Catalog entry %s duplicates content ID '%s' already registered by %s."),
				*EntryDescription,
				*ContentID.ToString(),
				*ExistingPath->ToString())));
		}
		else
		{
			RegisteredIDs.Add(ContentID, Entry.ToSoftObjectPath());
		}

		TArray<FText> ChildErrors;
		if (!Definition->ValidateStoryContent(ChildErrors))
		{
			for (const FText& ChildError : ChildErrors)
			{
				OutErrors.Add(FText::FromString(FString::Printf(
					TEXT("Catalog entry %s is invalid: %s"), *EntryDescription, *ChildError.ToString())));
			}
		}

		TArray<FStoryContentReference> DirectReferences;
		Definition->GetDirectStoryContentReferenceDetails(DirectReferences);
		for (const FStoryContentReference& DirectReference : DirectReferences)
		{
			if (DirectReference.Reference.IsNull()
				|| !RegisteredPaths.Contains(DirectReference.Reference.ToSoftObjectPath()))
			{
				OutErrors.Add(FText::FromString(FString::Printf(
					TEXT("Owner=%s Field=%s Reference=%s Reason=not registered in this Catalog."),
					*EntryDescription,
					*DirectReference.FieldPath,
					*DescribeContent(DirectReference.Reference))));
			}
		}
	}

	TMap<FInferencePairKey, FSoftObjectPath> RegisteredInferencePairs;
	for (const TSoftObjectPtr<UInferenceDefinition>& InferenceReference : Inferences)
	{
		UInferenceDefinition* Inference = InferenceReference.LoadSynchronous();
		if (Inference == nullptr || Inference->RequiredClues.Num() != 2)
		{
			continue;
		}
		const UClueDefinition* FirstClue = Inference->RequiredClues[0].LoadSynchronous();
		const UClueDefinition* SecondClue = Inference->RequiredClues[1].LoadSynchronous();
		if (FirstClue == nullptr || SecondClue == nullptr
			|| FirstClue->ClueID.IsNone() || SecondClue->ClueID.IsNone()
			|| FirstClue->ClueID == SecondClue->ClueID)
		{
			continue;
		}

		const FInferencePairKey PairKey = MakeInferencePairKey(FirstClue->ClueID, SecondClue->ClueID);
		if (const FSoftObjectPath* ExistingPath = RegisteredInferencePairs.Find(PairKey))
		{
			OutErrors.Add(FText::FromString(FString::Printf(
				TEXT("Catalog inference %s targets the same clue pair as %s; only the first Catalog inference can resolve at runtime."),
				*InferenceReference.ToSoftObjectPath().ToString(),
				*ExistingPath->ToString())));
		}
		else
		{
			RegisteredInferencePairs.Add(PairKey, InferenceReference.ToSoftObjectPath());
		}
	}

	return OutErrors.IsEmpty();
}

#if WITH_EDITOR
EDataValidationResult UStoryContentCatalog::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult ParentResult = Super::IsDataValid(Context);
	TArray<FText> Errors;
	if (!ValidateDefinition(Errors))
	{
		for (const FText& Error : Errors)
		{
			Context.AddError(Error);
		}
		return EDataValidationResult::Invalid;
	}

	return ParentResult == EDataValidationResult::Invalid
		? EDataValidationResult::Invalid
		: EDataValidationResult::Valid;
}
#endif

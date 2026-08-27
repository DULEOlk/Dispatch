#include "StoryWorkspace/StoryContentCatalogEditorService.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "Commission/CommissionDefinition.h"
#include "Factories/DataAssetFactory.h"
#include "IAssetTools.h"
#include "Misc/PackageName.h"
#include "Modules/ModuleManager.h"
#include "NPC/NPCDefinition.h"
#include "Quest/ClueDefinition.h"
#include "Quest/DialogueDefinition.h"
#include "Quest/InferenceDefinition.h"
#include "Quest/LetterDefinition.h"
#include "Story/Content/StoryContentCatalog.h"
#include "Story/Content/StoryContentDefinition.h"
#include "Story/Narrative/StoryCampaignDefinition.h"
#include "Story/Rules/StoryRuleTypes.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

#define LOCTEXT_NAMESPACE "StoryContentCatalogEditorService"

namespace
{
const FText ItemUnavailableError = LOCTEXT("ItemUnavailable", "物品尚未迁移为正式 Definition");

template <typename DefinitionType>
void EnumerateArray(
	const TArray<TSoftObjectPtr<DefinitionType>>& Definitions,
	TArray<FSoftObjectPath>& OutPaths)
{
	for (const TSoftObjectPtr<DefinitionType>& Definition : Definitions)
	{
		OutPaths.Add(Definition.ToSoftObjectPath());
	}
}

template <typename DefinitionType>
void AddToArray(
	TArray<TSoftObjectPtr<DefinitionType>>& Definitions,
	const FSoftObjectPath& AssetPath)
{
	Definitions.Add(TSoftObjectPtr<DefinitionType>(AssetPath));
}

template <typename DefinitionType>
bool RemoveFromArray(
	TArray<TSoftObjectPtr<DefinitionType>>& Definitions,
	const FSoftObjectPath& AssetPath)
{
	return Definitions.RemoveAll([&AssetPath](const TSoftObjectPtr<DefinitionType>& Definition)
	{
		return Definition.ToSoftObjectPath() == AssetPath;
	}) > 0;
}

struct FStoryContentCategoryDescriptor
{
	EStoryContentCategory Category;
	UClass* (*ExpectedClass)();
	EStoryContentType ExpectedContentType;
	FText DisplayName;
	TFunction<void(const UStoryContentCatalog&, TArray<FSoftObjectPath>&)> Enumerate;
	TFunction<void(UStoryContentCatalog&, const FSoftObjectPath&)> Add;
	TFunction<bool(UStoryContentCatalog&, const FSoftObjectPath&)> Remove;

	bool IsAvailable() const
	{
		return ExpectedClass != nullptr;
	}

	UClass* GetExpectedClass() const
	{
		return ExpectedClass != nullptr ? ExpectedClass() : nullptr;
	}
};

const TArray<FStoryContentCategoryDescriptor>& GetCategoryDescriptors()
{
	static const TArray<FStoryContentCategoryDescriptor> Descriptors = {
		{
			EStoryContentCategory::Letter,
			[]() { return ULetterDefinition::StaticClass(); },
			EStoryContentType::Letter,
			LOCTEXT("LetterCategory", "信件"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.Letters, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.Letters, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.Letters, Path); }
		},
		{
			EStoryContentCategory::Dialogue,
			[]() { return UDialogueDefinition::StaticClass(); },
			EStoryContentType::Dialogue,
			LOCTEXT("DialogueCategory", "对话"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.Dialogues, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.Dialogues, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.Dialogues, Path); }
		},
		{
			EStoryContentCategory::NPC,
			[]() { return UNPCDefinition::StaticClass(); },
			EStoryContentType::NPC,
			LOCTEXT("NPCCategory", "NPC"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.NPCs, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.NPCs, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.NPCs, Path); }
		},
		{
			EStoryContentCategory::Clue,
			[]() { return UClueDefinition::StaticClass(); },
			EStoryContentType::Clue,
			LOCTEXT("ClueCategory", "线索"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.Clues, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.Clues, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.Clues, Path); }
		},
		{
			EStoryContentCategory::Inference,
			[]() { return UInferenceDefinition::StaticClass(); },
			EStoryContentType::Inference,
			LOCTEXT("InferenceCategory", "推论"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.Inferences, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.Inferences, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.Inferences, Path); }
		},
		{
			EStoryContentCategory::Commission,
			[]() { return UCommissionDefinition::StaticClass(); },
			EStoryContentType::Commission,
			LOCTEXT("CommissionCategory", "委托"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.Commissions, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.Commissions, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.Commissions, Path); }
		},
		{
			EStoryContentCategory::Item,
			nullptr,
			EStoryContentType::Letter,
			LOCTEXT("ItemCategory", "物品"),
			{},
			{},
			{}
		},
		{
			EStoryContentCategory::Day,
			[]() { return UDayDefinition::StaticClass(); },
			EStoryContentType::Day,
			LOCTEXT("DayCategory", "日期与撰写"),
			[](const UStoryContentCatalog& Catalog, TArray<FSoftObjectPath>& OutPaths) { EnumerateArray(Catalog.Days, OutPaths); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { AddToArray(Catalog.Days, Path); },
			[](UStoryContentCatalog& Catalog, const FSoftObjectPath& Path) { return RemoveFromArray(Catalog.Days, Path); }
		}
	};
	return Descriptors;
}

const FStoryContentCategoryDescriptor* FindDescriptor(const EStoryContentCategory Category)
{
	return GetCategoryDescriptors().FindByPredicate([Category](const FStoryContentCategoryDescriptor& Descriptor)
	{
		return Descriptor.Category == Category;
	});
}

bool PrepareDescriptor(
	const EStoryContentCategory Category,
	const FStoryContentCategoryDescriptor*& OutDescriptor,
	FText& OutError)
{
	OutError = FText::GetEmpty();
	OutDescriptor = FindDescriptor(Category);
	if (OutDescriptor == nullptr)
	{
		OutError = LOCTEXT("UnknownCategory", "Unknown story content category.");
		return false;
	}
	if (!OutDescriptor->IsAvailable())
	{
		OutError = ItemUnavailableError;
		return false;
	}
	return true;
}

void CollectRegisteredPaths(const UStoryContentCatalog& Catalog, TSet<FSoftObjectPath>& OutPaths)
{
	for (const FStoryContentCategoryDescriptor& Descriptor : GetCategoryDescriptors())
	{
		if (!Descriptor.IsAvailable())
		{
			continue;
		}

		TArray<FSoftObjectPath> CategoryPaths;
		Descriptor.Enumerate(Catalog, CategoryPaths);
		for (const FSoftObjectPath& Path : CategoryPaths)
		{
			if (Path.IsValid())
			{
				OutPaths.Add(Path);
			}
		}
	}
}

FStoryContentListItem MakeListItem(
	const FSoftObjectPath& AssetPath,
	const EStoryContentCategory Category)
{
	FStoryContentListItem Item;
	Item.AssetPath = AssetPath;
	Item.Category = Category;

	UObject* Asset = AssetPath.ResolveObject();
	if (Asset == nullptr)
	{
		Asset = AssetPath.TryLoad();
	}
	Item.bLoaded = Asset != nullptr;
	if (const IStoryContentDefinition* Definition = Cast<IStoryContentDefinition>(Asset))
	{
		Item.ContentID = Definition->GetStoryContentID();
		Item.DisplayName = Definition->GetStoryContentDisplayName();
	}
	else
	{
		Item.DisplayName = FText::FromString(AssetPath.GetAssetName());
	}
	return Item;
}

void SortItems(TArray<FStoryContentListItem>& Items)
{
	Items.Sort([](const FStoryContentListItem& Left, const FStoryContentListItem& Right)
	{
		if (Left.Category != Right.Category)
		{
			return static_cast<uint8>(Left.Category) < static_cast<uint8>(Right.Category);
		}

		const FString LeftID = Left.ContentID.ToString();
		const FString RightID = Right.ContentID.ToString();
		const int32 IDComparison = LeftID.Compare(RightID, ESearchCase::IgnoreCase);
		if (IDComparison != 0)
		{
			return IDComparison < 0;
		}
		return Left.AssetPath.ToString() < Right.AssetPath.ToString();
	});
}

bool MatchesSearch(const FStoryContentListItem& Item, const FString& SearchText)
{
	return SearchText.IsEmpty()
		|| Item.ContentID.ToString().Contains(SearchText, ESearchCase::IgnoreCase)
		|| Item.DisplayName.ToString().Contains(SearchText, ESearchCase::IgnoreCase)
		|| Item.AssetPath.ToString().Contains(SearchText, ESearchCase::IgnoreCase);
}

FSoftObjectPath FindBestValidationPath(
	const FString& ErrorText,
	const UStoryContentCatalog& Catalog)
{
	FSoftObjectPath BestPath;
	int32 BestMatchIndex = MAX_int32;
	for (const FStoryContentCategoryDescriptor& Descriptor : GetCategoryDescriptors())
	{
		if (!Descriptor.IsAvailable())
		{
			continue;
		}

		TArray<FSoftObjectPath> CategoryPaths;
		Descriptor.Enumerate(Catalog, CategoryPaths);
		for (const FSoftObjectPath& Path : CategoryPaths)
		{
			if (!Path.IsValid())
			{
				continue;
			}

			const int32 MatchIndex = ErrorText.Find(Path.ToString(), ESearchCase::CaseSensitive);
			if (MatchIndex != INDEX_NONE
				&& (MatchIndex < BestMatchIndex
					|| (MatchIndex == BestMatchIndex && Path.ToString() < BestPath.ToString())))
			{
				BestMatchIndex = MatchIndex;
				BestPath = Path;
			}
		}
	}
	return BestPath.IsValid() ? BestPath : FSoftObjectPath(&Catalog);
}

void DiscardCreatedAsset(UObject* CreatedAsset)
{
	if (CreatedAsset == nullptr)
	{
		return;
	}

	UPackage* CreatedPackage = CreatedAsset->GetPackage();
	FAssetRegistryModule::AssetDeleted(CreatedAsset);
	CreatedAsset->ClearFlags(RF_Public | RF_Standalone | RF_Transactional);
	CreatedAsset->Rename(
		nullptr,
		GetTransientPackage(),
		REN_DontCreateRedirectors | REN_NonTransactional | REN_DoNotDirty);
	CreatedAsset->MarkAsGarbage();
	if (CreatedPackage != nullptr && CreatedPackage != GetTransientPackage())
	{
		CreatedPackage->SetDirtyFlag(false);
		CreatedPackage->MarkAsGarbage();
	}
}
}

TArray<FStoryContentListItem> FStoryContentCatalogEditorService::GetItems(
	const UStoryContentCatalog* Catalog,
	const EStoryContentCategory Category,
	const FString& SearchText,
	FText* OutError) const
{
	FText Error;
	const FStoryContentCategoryDescriptor* Descriptor = nullptr;
	if (!PrepareDescriptor(Category, Descriptor, Error))
	{
		if (OutError != nullptr)
		{
			*OutError = Error;
		}
		return {};
	}
	if (Catalog == nullptr)
	{
		if (OutError != nullptr)
		{
			*OutError = LOCTEXT("GetItemsNullCatalog", "A content Catalog is required.");
		}
		return {};
	}
	if (OutError != nullptr)
	{
		*OutError = FText::GetEmpty();
	}

	TArray<FSoftObjectPath> Paths;
	Descriptor->Enumerate(*Catalog, Paths);
	TArray<FStoryContentListItem> Items;
	for (const FSoftObjectPath& Path : Paths)
	{
		FStoryContentListItem Item = MakeListItem(Path, Category);
		if (MatchesSearch(Item, SearchText))
		{
			Items.Add(MoveTemp(Item));
		}
	}
	SortItems(Items);
	return Items;
}

bool FStoryContentCatalogEditorService::AddExisting(
	UStoryContentCatalog* Catalog,
	const EStoryContentCategory Category,
	UObject* Asset,
	FText& OutError) const
{
	const FStoryContentCategoryDescriptor* Descriptor = nullptr;
	if (!PrepareDescriptor(Category, Descriptor, OutError))
	{
		return false;
	}
	if (Catalog == nullptr)
	{
		OutError = LOCTEXT("AddNullCatalog", "A content Catalog is required.");
		return false;
	}
	if (Asset == nullptr)
	{
		OutError = LOCTEXT("AddNullAsset", "A content asset is required.");
		return false;
	}
	if (!Asset->IsA(Descriptor->GetExpectedClass()))
	{
		OutError = FText::Format(
			LOCTEXT("AddWrongClass", "{0} expects assets of class {1}."),
			Descriptor->DisplayName,
			FText::FromString(Descriptor->GetExpectedClass()->GetName()));
		return false;
	}

	const IStoryContentDefinition* Definition = Cast<IStoryContentDefinition>(Asset);
	if (Definition == nullptr || Definition->GetStoryContentType() != Descriptor->ExpectedContentType)
	{
		OutError = LOCTEXT("AddWrongContentType", "The asset's formal story content type does not match the selected category.");
		return false;
	}

	const FSoftObjectPath AssetPath(Asset);
	if (!AssetPath.IsValid())
	{
		OutError = LOCTEXT("AddInvalidPath", "The content asset does not have a valid object path.");
		return false;
	}

	TSet<FSoftObjectPath> RegisteredPaths;
	CollectRegisteredPaths(*Catalog, RegisteredPaths);
	if (RegisteredPaths.Contains(AssetPath))
	{
		OutError = LOCTEXT("AddDuplicate", "The content asset is already registered in this Catalog.");
		return false;
	}

	Catalog->Modify();
	Descriptor->Add(*Catalog, AssetPath);
	Catalog->MarkPackageDirty();
	OutError = FText::GetEmpty();
	return true;
}

bool FStoryContentCatalogEditorService::RemoveReference(
	UStoryContentCatalog* Catalog,
	const UObject* Asset,
	FText& OutError) const
{
	if (Asset == nullptr)
	{
		OutError = LOCTEXT("RemoveNullAsset", "A content asset is required.");
		return false;
	}
	return RemoveReference(Catalog, FSoftObjectPath(Asset), OutError);
}

bool FStoryContentCatalogEditorService::RemoveReference(
	UStoryContentCatalog* Catalog,
	const FSoftObjectPath& AssetPath,
	FText& OutError) const
{
	if (Catalog == nullptr)
	{
		OutError = LOCTEXT("RemoveNullCatalog", "A content Catalog is required.");
		return false;
	}
	if (!AssetPath.IsValid())
	{
		OutError = LOCTEXT("RemoveInvalidPath", "A valid content asset path is required.");
		return false;
	}

	const FStoryContentCategoryDescriptor* MatchingDescriptor = nullptr;
	for (const FStoryContentCategoryDescriptor& Descriptor : GetCategoryDescriptors())
	{
		if (!Descriptor.IsAvailable())
		{
			continue;
		}

		TArray<FSoftObjectPath> CategoryPaths;
		Descriptor.Enumerate(*Catalog, CategoryPaths);
		if (CategoryPaths.Contains(AssetPath))
		{
			MatchingDescriptor = &Descriptor;
			break;
		}
	}
	if (MatchingDescriptor == nullptr)
	{
		OutError = LOCTEXT("RemoveNotRegistered", "The content asset is not registered in this Catalog.");
		return false;
	}

	Catalog->Modify();
	const bool bRemoved = MatchingDescriptor->Remove(*Catalog, AssetPath);
	if (bRemoved)
	{
		Catalog->MarkPackageDirty();
		OutError = FText::GetEmpty();
	}
	return bRemoved;
}

TArray<FStoryContentListItem> FStoryContentCatalogEditorService::ScanUnregistered(
	const UStoryContentCatalog* Catalog,
	const EStoryContentCategory Category,
	FText& OutError) const
{
	const FStoryContentCategoryDescriptor* Descriptor = nullptr;
	if (!PrepareDescriptor(Category, Descriptor, OutError))
	{
		return {};
	}
	if (Catalog == nullptr)
	{
		OutError = LOCTEXT("ScanNullCatalog", "A content Catalog is required.");
		return {};
	}

	const FString ScanRoot = GetDefault<UStoryWorkspaceEditorSettings>()->ContentScanRoot.Path;
	if (!FPackageName::IsValidLongPackageName(ScanRoot)
		|| !(ScanRoot == TEXT("/Game") || ScanRoot.StartsWith(TEXT("/Game/"))))
	{
		OutError = LOCTEXT("ScanInvalidRoot", "The Story Workspace content scan root must be a valid path under /Game.");
		return {};
	}

	TSet<FSoftObjectPath> RegisteredPaths;
	CollectRegisteredPaths(*Catalog, RegisteredPaths);

	FARFilter Filter;
	Filter.PackagePaths.Add(FName(*ScanRoot));
	Filter.ClassPaths.Add(Descriptor->GetExpectedClass()->GetClassPathName());
	Filter.bRecursivePaths = true;
	Filter.bRecursiveClasses = true;

	TArray<FAssetData> AssetData;
	FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"))
		.Get()
		.GetAssets(Filter, AssetData);

	TArray<FStoryContentListItem> Items;
	for (const FAssetData& Asset : AssetData)
	{
		const FSoftObjectPath AssetPath = Asset.GetSoftObjectPath();
		if (!RegisteredPaths.Contains(AssetPath))
		{
			Items.Add(MakeListItem(AssetPath, Category));
		}
	}
	SortItems(Items);
	OutError = FText::GetEmpty();
	return Items;
}

bool FStoryContentCatalogEditorService::CreateUnregisteredAsset(
	const EStoryContentCategory Category,
	const FString& PackagePath,
	const FString& AssetName,
	UObject*& OutAsset,
	FText& OutError) const
{
	OutAsset = nullptr;
	const FStoryContentCategoryDescriptor* Descriptor = nullptr;
	if (!PrepareDescriptor(Category, Descriptor, OutError))
	{
		return false;
	}
	if (AssetName.IsEmpty())
	{
		OutError = LOCTEXT("CreateEmptyName", "An asset name is required.");
		return false;
	}
	FText AssetNameReason;
	if (!FName::IsValidXName(AssetName, INVALID_OBJECTNAME_CHARACTERS, &AssetNameReason))
	{
		OutError = FText::Format(
			LOCTEXT("CreateInvalidAssetName", "The requested asset name is invalid: {0}"),
			AssetNameReason);
		return false;
	}

	const FString LongPackageName = PackagePath / AssetName;
	FText PathReason;
	if (!(PackagePath == TEXT("/Game") || PackagePath.StartsWith(TEXT("/Game/")))
		|| !FPackageName::IsValidLongPackageName(LongPackageName, false, &PathReason))
	{
		OutError = FText::Format(
			LOCTEXT("CreateInvalidPath", "The asset package must be a valid path under /Game: {0}"),
			PathReason);
		return false;
	}

	const FSoftObjectPath RequestedAssetPath(FString::Printf(
		TEXT("%s.%s"), *LongPackageName, *AssetName));
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	if (AssetRegistry.GetAssetByObjectPath(RequestedAssetPath).IsValid()
		|| StaticFindObject(UObject::StaticClass(), nullptr, *RequestedAssetPath.ToString()) != nullptr
		|| FindPackage(nullptr, *LongPackageName) != nullptr
		|| FPackageName::DoesPackageExist(LongPackageName))
	{
		OutError = LOCTEXT("CreateDestinationExists", "An asset or package already exists at the requested destination.");
		return false;
	}

	UDataAssetFactory* Factory = NewObject<UDataAssetFactory>();
	Factory->DataAssetClass = Descriptor->GetExpectedClass();
	UObject* CreatedAsset = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools"))
		.Get()
		.CreateAsset(AssetName, PackagePath, Descriptor->GetExpectedClass(), Factory);
	if (CreatedAsset == nullptr)
	{
		OutError = LOCTEXT("CreateFailed", "Asset creation failed.");
		return false;
	}

	OutAsset = CreatedAsset;
	OutError = FText::GetEmpty();
	return true;
}

void FStoryContentCatalogEditorService::RollBackCreatedUnregisteredAsset(UObject*& InOutAsset) const
{
	DiscardCreatedAsset(InOutAsset);
	InOutAsset = nullptr;
}

bool FStoryContentCatalogEditorService::CreateAndRegister(
	UStoryContentCatalog* Catalog,
	const EStoryContentCategory Category,
	const FString& PackagePath,
	const FString& AssetName,
	UObject*& OutAsset,
	FText& OutError) const
{
	OutAsset = nullptr;
	const FStoryContentCategoryDescriptor* Descriptor = nullptr;
	if (!PrepareDescriptor(Category, Descriptor, OutError))
	{
		return false;
	}
	if (Catalog == nullptr)
	{
		OutError = LOCTEXT("CreateNullCatalog", "A content Catalog is required.");
		return false;
	}

	const FString LongPackageName = PackagePath / AssetName;
	const FSoftObjectPath RequestedAssetPath(FString::Printf(
		TEXT("%s.%s"), *LongPackageName, *AssetName));
	TSet<FSoftObjectPath> RegisteredPaths;
	CollectRegisteredPaths(*Catalog, RegisteredPaths);
	if (RegisteredPaths.Contains(RequestedAssetPath))
	{
		OutError = LOCTEXT("CreateAlreadyRegistered", "The requested asset path is already registered in this Catalog.");
		return false;
	}

	UObject* CreatedAsset = nullptr;
	if (!CreateUnregisteredAsset(Category, PackagePath, AssetName, CreatedAsset, OutError))
	{
		return false;
	}
	if (!AddExisting(Catalog, Category, CreatedAsset, OutError))
	{
		RollBackCreatedUnregisteredAsset(CreatedAsset);
		return false;
	}

	OutAsset = CreatedAsset;
	return true;
}

TArray<FStoryContentValidationMessage> FStoryContentCatalogEditorService::ValidateWorkspace(
	const UStoryCampaignDefinition* Campaign,
	const TOptional<EStoryContentCategory> SelectedCategory) const
{
	TArray<FStoryContentValidationMessage> Messages;
	if (Campaign == nullptr)
	{
		Messages.Add({
			EStoryContentValidationSeverity::Warning,
			LOCTEXT("ValidateNullCampaign", "A Story Campaign is required."),
			{}});
		return Messages;
	}

	const FSoftObjectPath CampaignPath(Campaign);
	if (Campaign->ContentCatalog == nullptr)
	{
		Messages.Add({
			EStoryContentValidationSeverity::Warning,
			LOCTEXT("MissingCatalog", "Campaign has no Content Catalog assigned."),
			CampaignPath});
	}
	else
	{
		TArray<FText> CatalogErrors;
		if (!Campaign->ContentCatalog->ValidateDefinition(CatalogErrors))
		{
			for (const FText& Error : CatalogErrors)
			{
				Messages.Add({
					EStoryContentValidationSeverity::Error,
					Error,
					FindBestValidationPath(Error.ToString(), *Campaign->ContentCatalog)});
			}
		}
	}

	if (Campaign->RootStateTree.IsNull())
	{
		Messages.Add({
			EStoryContentValidationSeverity::Warning,
			LOCTEXT("MissingRootStateTree", "Campaign has no RootStateTree assigned."),
			CampaignPath});
	}

	if (SelectedCategory.IsSet() && SelectedCategory.GetValue() == EStoryContentCategory::Item)
	{
		Messages.Add({
			EStoryContentValidationSeverity::Warning,
			ItemUnavailableError,
			CampaignPath});
	}
	return Messages;
}

#undef LOCTEXT_NAMESPACE

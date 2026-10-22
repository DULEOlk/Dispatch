#include "NotebookFilterButtonsCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetCompilingManager.h"
#include "AssetToolsModule.h"
#include "IAssetTools.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/OverlaySlot.h"
#include "Components/Image.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "EditorFramework/AssetImportData.h"
#include "Engine/Texture2D.h"
#include "EditorReimportHandler.h"
#include "Factories/TextureFactory.h"
#include "HAL/FileManager.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"
#include "Widget/QuestListItemWidget.h"
#include "StoryWorkspace/StoryWorkspaceEditorSettings.h"

namespace
{
constexpr TCHAR NotebookPath[] = TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook");
constexpr TCHAR TextureDirectory[] = TEXT("/Game/UI/Inventory_UI/QuestPage/FilterButtons");

bool SaveAsset(UObject* Asset)
{
	const FString Filename = FPackageName::LongPackageNameToFilename(
		Asset->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	return UPackage::SavePackage(Asset->GetOutermost(), Asset, *Filename, Args);
}

UTexture2D* ImportAtlas(const TCHAR* Name, const FIntPoint ExpectedSize = FIntPoint(2172, 724))
{
	const FString AssetPath = FString(TextureDirectory) / Name;
	if (UTexture2D* Existing = LoadObject<UTexture2D>(nullptr, *(AssetPath + TEXT(".") + Name)))
	{
		return Existing->GetImportedSize() == ExpectedSize ? Existing : nullptr;
	}
	const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Inventory_UI/QuestPage/FilterButtons/SourcePNG") /
		(FString(Name) + TEXT(".png"));
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Source) || Bytes.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("NotebookFilter: source image missing: %s"), *Source);
		return nullptr;
	}
	UTextureFactory* Factory = NewObject<UTextureFactory>();
	Factory->AddToRoot();
	const uint8* Begin = Bytes.GetData();
	UTexture2D* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(
		UTexture2D::StaticClass(), CreatePackage(*AssetPath), FName(Name),
		RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
	Factory->RemoveFromRoot();
	if (!Texture || Texture->GetImportedSize() != ExpectedSize)
	{
		return nullptr;
	}
	Texture->LODGroup = TEXTUREGROUP_UI;
	Texture->CompressionSettings = TC_EditorIcon;
	Texture->MipGenSettings = TMGS_NoMipmaps;
	Texture->SRGB = true;
	Texture->PostEditChange();
	if (!SaveAsset(Texture))
	{
		return nullptr;
	}
	return Texture;
}

FSlateBrush MakeBrush(UTexture2D* Atlas, const int32 StateIndex, const int32 CropLeft,
	const int32 CropRight, const int32 CropTop, const int32 CropBottom)
{
	FSlateBrush Brush;
	Brush.SetResourceObject(Atlas);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = FVector2D(180.f, 70.f);
	const FVector2f Min((StateIndex * 724.f + CropLeft) / 2172.f, CropTop / 724.f);
	const FVector2f Max((StateIndex * 724.f + CropRight) / 2172.f, CropBottom / 724.f);
	Brush.SetUVRegion(FBox2f(Min, Max));
	return Brush;
}

FSlateBrush MakeReplacementBrush(UTexture2D* Atlas, const FIntRect& Crop)
{
	FSlateBrush Brush;
	Brush.SetResourceObject(Atlas);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = FVector2D(180.f, 70.f);
	Brush.SetUVRegion(FBox2f(
		FVector2f(Crop.Min.X / 1672.f, Crop.Min.Y / 941.f),
		FVector2f(Crop.Max.X / 1672.f, Crop.Max.Y / 941.f)));
	return Brush;
}

FSlateBrush MakeSharedBrush(UTexture2D* Atlas, const FIntRect& Crop)
{
	FSlateBrush Brush;
	Brush.SetResourceObject(Atlas);
	Brush.DrawAs = ESlateBrushDrawType::Image;
	Brush.ImageSize = FVector2D(180.f, 70.f);
	Brush.SetUVRegion(FBox2f(
		FVector2f(Crop.Min.X / 2171.f, Crop.Min.Y / 724.f),
		FVector2f(Crop.Max.X / 2171.f, Crop.Max.Y / 724.f)));
	return Brush;
}
}

int32 UNotebookFilterButtonsCommandlet::Main(const FString& Params)
{
	auto* Blueprint = LoadObject<UWidgetBlueprint>(nullptr,
		TEXT("/Game/BluePrints/Widget/Menu/WBP_PlayerNotebook.WBP_PlayerNotebook"));
	if (!Blueprint || !Blueprint->WidgetTree)
	{
		UE_LOG(LogTemp, Error, TEXT("NotebookFilter: notebook blueprint or widget tree missing"));
		return 1;
	}
	const bool bSmoothPendingOnly = FParse::Param(*Params, TEXT("SmoothPendingQuestStamp"));
	if (FParse::Param(*Params, TEXT("UseClearPendingStamp")))
	{
		const FString Package(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/T_NotebookQuest_StampPending"));
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Package);
		auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		if (!Texture || !Row || !Row->GeneratedClass) return 1;
		const FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / TEXT("UI/Inventory_UI/QuestPage/QuestList/SourcePNG/T_NotebookQuest_StampPending_Clear.png"));
		if (!IFileManager::Get().FileExists(*Source)) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("NotebookClearStamp_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		for (UObject* Asset : {static_cast<UObject*>(Texture), static_cast<UObject*>(Row)})
		{
			const FString Filename = FPackageName::LongPackageNameToFilename(Asset->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
			if (IFileManager::Get().Copy(*(Backup / (Asset->GetName() + TEXT(".uasset"))), *Filename, false) != COPY_OK) return 1;
		}
		FReimportManager::Instance()->UpdateReimportPaths(Texture, {Source});
		if (!FReimportManager::Instance()->Reimport(Texture, false, false, Source, nullptr, INDEX_NONE, false, true)) return 1;
		if (Texture->GetImportedSize() != FIntPoint(412, 163)) return 1;
		Texture->Filter = TF_Trilinear; Texture->MipGenSettings = TMGS_SimpleAverage;
		Texture->NeverStream = true; Texture->AddressX = TA_Clamp; Texture->AddressY = TA_Clamp;
		Texture->PostEditChange();
		if (!SaveAsset(Texture)) return 1;
		Row->Modify();
		auto* Defaults = CastChecked<UQuestListItemWidget>(Row->GeneratedClass->GetDefaultObject());
		Defaults->PendingStampBrush.ImageSize = FVector2D(Texture->GetImportedSize());
		if (auto* Image = Cast<UImage>(Row->WidgetTree->FindWidget(TEXT("Image_StatusStamp"))))
		{
			Image->SetBrush(Defaults->PendingStampBrush);
			auto* ImageSlot = CastChecked<UCanvasPanelSlot>(Image->Slot);
			const float Width = ImageSlot->GetSize().X;
			const float Height = Width * 163.f / 412.f;
			const auto* GroupSlot = CastChecked<UCanvasPanelSlot>(Image->GetParent()->Slot);
			ImageSlot->SetSize(FVector2D(Width, Height)); ImageSlot->SetPosition(FVector2D(0.f, (GroupSlot->GetSize().Y - Height) * .5f));
		}
		if (!SaveAsset(Row)) return 1;
		UE_LOG(LogTemp, Display, TEXT("ClearStamp: imported 412x163, preserved group layout/scale/angle; backup=%s"), *Backup);
		return 0;
	}
	const bool bReduceStampTenPercent = FParse::Param(*Params, TEXT("ReduceQuestStampsTenPercent"));
	if (FParse::Param(*Params, TEXT("EnlargeQuestStamps")) || bReduceStampTenPercent)
	{
		auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		auto Find = [Row](const TCHAR* Name) { return Row && Row->WidgetTree ? Row->WidgetTree->FindWidget(Name) : nullptr; };
		UWidget* Group = Find(TEXT("Group_StatusStamp"));
		UImage* Image = Cast<UImage>(Find(TEXT("Image_StatusStamp")));
		UTextBlock* Date = Cast<UTextBlock>(Find(TEXT("Text_StampDate")));
		if (!Group || !Image || !Date) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("NotebookStampSize_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_QuestListItem.uasset")), *Filename, false) != COPY_OK) return 1;
		Row->Modify(); Row->WidgetTree->Modify();
		auto* GroupSlot = CastChecked<UCanvasPanelSlot>(Group->Slot);
		GroupSlot->SetPosition(FVector2D(bReduceStampTenPercent ? 422.5f : 416.f, 17.f)); GroupSlot->SetSize(FVector2D(130.f, 62.f));
		Group->SetRenderScale(FVector2D(bReduceStampTenPercent ? .9f : 1.f));
		auto* ImageSlot = CastChecked<UCanvasPanelSlot>(Image->Slot);
		const float Height = 130.f * Image->GetBrush().ImageSize.Y / Image->GetBrush().ImageSize.X;
		ImageSlot->SetPosition(FVector2D(0.f, (62.f - Height) * .5f)); ImageSlot->SetSize(FVector2D(130.f, Height));
		auto* DateSlot = CastChecked<UCanvasPanelSlot>(Date->Slot);
		DateSlot->SetPosition(FVector2D(4.f, 38.f)); DateSlot->SetSize(FVector2D(122.f, 21.f));
		FSlateFontInfo Font = Date->GetFont(); Font.Size = 12; Date->SetFont(Font);
		Date->SetAutoWrapText(false);
		for (const TCHAR* Name : {TEXT("Text_Title"), TEXT("Text_Location")})
			if (UWidget* Text = Find(Name))
				if (auto* TextSlot = Cast<UCanvasPanelSlot>(Text->Slot))
				{
					TextSlot->SetAutoSize(false);
					TextSlot->SetSize(FVector2D(FMath::Max(1., (bReduceStampTenPercent ? 416. : 402.) - TextSlot->GetPosition().X), TextSlot->GetSize().Y));
					Text->SetClipping(EWidgetClipping::ClipToBounds);
					if (auto* Label = Cast<UTextBlock>(Text)) Label->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
				}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row); FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error || !SaveAsset(Row)) return 1;
		UE_LOG(LogTemp, Display, TEXT("StampSize: saved row visualWidth=%.1f scale=%.2f; backup=%s"), bReduceStampTenPercent ? 117.f : 130.f, bReduceStampTenPercent ? .9f : 1.f, *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("SmoothQuestStamps")) || bSmoothPendingOnly)
	{
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("NotebookStampAA_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		for (const TCHAR* Name : {TEXT("T_NotebookQuest_StampPending"), TEXT("T_NotebookQuest_StampActive"), TEXT("T_NotebookQuest_StampCompleted")})
		{
			if (bSmoothPendingOnly && !FString(Name).EndsWith(TEXT("Pending"))) continue;
			const FString Package = FString(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/")) + Name;
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Package);
			if (!Texture) return 1;
			const FString Filename = FPackageName::LongPackageNameToFilename(Package, FPackageName::GetAssetPackageExtension());
			if (IFileManager::Get().Copy(*(Backup / (FString(Name) + TEXT(".uasset"))), *Filename, false) != COPY_OK) return 1;
			UE_LOG(LogTemp, Display, TEXT("StampAA: %s before filter=%d mips=%d"), Name, (int32)Texture->Filter, Texture->GetNumMips());
			Texture->Modify();
			Texture->Filter = TF_Trilinear;
			Texture->MipGenSettings = FString(Name).EndsWith(TEXT("Pending")) ? TMGS_Blur1 : TMGS_SimpleAverage;
			Texture->NeverStream = true;
			Texture->AddressX = TA_Clamp; Texture->AddressY = TA_Clamp;
			Texture->PostEditChange();
			FAssetCompilingManager::Get().FinishAllCompilation();
			UE_LOG(LogTemp, Display, TEXT("StampAA: %s after filter=%d mips=%d imported=%dx%d"), Name, (int32)Texture->Filter, Texture->GetNumMips(), Texture->GetImportedSize().X, Texture->GetImportedSize().Y);
			if (Texture->GetNumMips() <= 1 || !SaveAsset(Texture)) return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("StampAA: saved %s; backup=%s"), bSmoothPendingOnly ? TEXT("Pending texture only") : TEXT("three textures only"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ApplyQuestStamps")))
	{
		auto* Row = LoadObject<UWidgetBlueprint>(nullptr, TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		UCanvasPanel* Content = Row && Row->WidgetTree ? Cast<UCanvasPanel>(Row->WidgetTree->FindWidget(TEXT("CanvasPanel_Content"))) : nullptr;
		UTextBlock* Title = Content ? Cast<UTextBlock>(Row->WidgetTree->FindWidget(TEXT("Text_Title"))) : nullptr;
		UTextBlock* Location = Content ? Cast<UTextBlock>(Row->WidgetTree->FindWidget(TEXT("Text_Location"))) : nullptr;
		if (!Content || !Title || !Location || Row->WidgetTree->FindWidget(TEXT("Group_StatusStamp"))) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") / (TEXT("NotebookStamps_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString RowFile = FPackageName::LongPackageNameToFilename(Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_QuestListItem.uasset")), *RowFile, false) != COPY_OK) return 1;
		TArray<FSlateBrush> Stamps;
		for (const TCHAR* Name : {TEXT("T_NotebookQuest_StampPending"), TEXT("T_NotebookQuest_StampActive"), TEXT("T_NotebookQuest_StampCompleted")})
		{
			const FString Package = FString(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/")) + Name;
			if (FPackageName::DoesPackageExist(Package)) return 1;
			const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Inventory_UI/QuestPage/QuestList/SourcePNG") / (FString(Name) + TEXT(".png"));
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
			const uint8* Begin = Bytes.GetData();
			UTextureFactory* Factory = NewObject<UTextureFactory>();
			UTexture2D* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(*Package), FName(Name), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
			if (!Texture) return 1;
			Texture->LODGroup = TEXTUREGROUP_UI; Texture->CompressionSettings = TC_EditorIcon;
			Texture->MipGenSettings = FString(Name).EndsWith(TEXT("Pending")) ? TMGS_Blur1 : TMGS_SimpleAverage; Texture->Filter = TF_Trilinear;
			Texture->NeverStream = true; Texture->AddressX = TA_Clamp; Texture->AddressY = TA_Clamp; Texture->SRGB = true;
			Texture->PostEditChange();
			if (!SaveAsset(Texture)) return 1;
			FSlateBrush Brush; Brush.SetResourceObject(Texture); Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.ImageSize = FVector2D(Texture->GetImportedSize()); Stamps.Add(Brush);
		}
		// Replace only existing stamp image prototypes, keeping unrelated authored artwork.
		TArray<UWidget*> Widgets; Row->WidgetTree->GetAllWidgets(Widgets);
		for (UWidget* Widget : Widgets)
			if (UImage* Image = Cast<UImage>(Widget))
				if (UObject* Resource = Image->GetBrush().GetResourceObject())
					if (Resource->GetName().Contains(TEXT("印章")))
					{ UE_LOG(LogTemp, Display, TEXT("NotebookStamps: replacing prototype %s (%s)"), *Image->GetName(), *Resource->GetPathName()); Row->WidgetTree->RemoveWidget(Image); }
		Row->Modify(); Row->WidgetTree->Modify();
		auto Place = [](UWidget* Widget, FVector2D Position, FVector2D Size, int32 Z)
		{
			auto* Slot = CastChecked<UCanvasPanelSlot>(Widget->Slot);
			Slot->SetAnchors(FAnchors(0.f)); Slot->SetAlignment(FVector2D::ZeroVector);
			Slot->SetPosition(Position); Slot->SetSize(Size); Slot->SetZOrder(Z);
		};
		UCanvasPanel* Group = Row->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Group_StatusStamp"));
		Content->AddChildToCanvas(Group); Place(Group, FVector2D(444.f, 22.f), FVector2D(102.f, 50.f), 5);
		Group->SetVisibility(ESlateVisibility::HitTestInvisible);
		Group->SetRenderTransformPivot(FVector2D(.5f)); Group->SetRenderTransformAngle(-6.f);
		UImage* Image = Row->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_StatusStamp"));
		Group->AddChildToCanvas(Image); Place(Image, FVector2D(0.f, 6.8f), FVector2D(102.f, 36.4f), 0);
		Image->SetBrush(Stamps[0]); Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		UTextBlock* Date = Row->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Text_StampDate"));
		Group->AddChildToCanvas(Date); Place(Date, FVector2D(3.f, 29.f), FVector2D(96.f, 17.f), 1);
		FSlateFontInfo Font = Title->GetFont(); Font.Size = 10; Date->SetFont(Font);
		Date->SetJustification(ETextJustify::Center); Date->SetVisibility(ESlateVisibility::Collapsed);
		for (UTextBlock* Text : {Title, Location})
		{
			auto* Slot = CastChecked<UCanvasPanelSlot>(Text->Slot);
			Slot->SetSize(FVector2D(FMath::Max(1., 434. - Slot->GetPosition().X), Slot->GetSize().Y));
			Text->SetAutoWrapText(false); Text->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		}
		for (UWidget* Widget : {static_cast<UWidget*>(Group), static_cast<UWidget*>(Image), static_cast<UWidget*>(Date)}) Row->OnVariableAdded(Widget->GetFName());
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row); FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error) return 1;
		auto* Defaults = CastChecked<UQuestListItemWidget>(Row->GeneratedClass->GetDefaultObject());
		Defaults->PendingStampBrush = Stamps[0]; Defaults->ActiveStampBrush = Stamps[1]; Defaults->CompletedStampBrush = Stamps[2];
		if (!SaveAsset(Row)) return 1;
		if (FParse::Param(*Params, TEXT("SeedStampPreviewDates")))
		{
			if (IFileManager::Get().FileExists(*GEditorPerProjectIni)
				&& IFileManager::Get().Copy(*(Backup / TEXT("EditorPerProjectUserSettings.ini")), *GEditorPerProjectIni, false) != COPY_OK) return 1;
			auto* Settings = GetMutableDefault<UStoryWorkspaceEditorSettings>();
			int32 ActiveIndex = 0;
			for (auto& Entry : Settings->NotebookPreviewQuests)
				if (Entry.Commission.ToSoftObjectPath().ToString().StartsWith(TEXT("/Game/Developers/NotebookPreview/")))
				{
					if (Entry.Stage == EQuestNotebookStage::Active && Entry.DispatchDay == 0) Entry.DispatchDay = 1 + ActiveIndex++;
					if (Entry.Stage == EQuestNotebookStage::Completed)
					{ if (Entry.DispatchDay == 0) Entry.DispatchDay = 1; if (Entry.CompletedDay == 0) Entry.CompletedDay = 3; }
				}
			Settings->SaveConfig(CPF_Config, *GEditorPerProjectIni);
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookStamps: saved three textures and row; backup=%s"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("UseStandaloneQuestStatusClasp")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		UCanvasPanel* Group = Row && Row->WidgetTree ? Cast<UCanvasPanel>(Row->WidgetTree->FindWidget(TEXT("Group_StatusTag"))) : nullptr;
		UImage* Paper = Group ? Cast<UImage>(Row->WidgetTree->FindWidget(TEXT("Image_2"))) : nullptr;
		UTextBlock* Status = Group ? Cast<UTextBlock>(Row->WidgetTree->FindWidget(TEXT("Text_Status"))) : nullptr;
		if (!Group || !Paper || !Status) return 1;
		const FString TexturePath(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/T_NotebookQuest_BrassArrowClasp"));
		const bool bFitExistingClasp = FParse::Param(*Params, TEXT("FitExistingClasp"));
		if (FPackageName::DoesPackageExist(TexturePath) && !bFitExistingClasp) return 1;
		const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Inventory_UI/QuestPage/QuestList/SourcePNG/T_NotebookQuest_BrassArrowClasp.png");
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookStandaloneClasp_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString RowFilename = FPackageName::LongPackageNameToFilename(Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_QuestListItem.uasset")), *RowFilename, false) != COPY_OK) return 1;
		UTexture2D* Texture = bFitExistingClasp ? LoadObject<UTexture2D>(nullptr, *(TexturePath + TEXT(".T_NotebookQuest_BrassArrowClasp"))) : nullptr;
		if (!bFitExistingClasp)
		{
		UTextureFactory* Factory = NewObject<UTextureFactory>();
		const uint8* Begin = Bytes.GetData();
		Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(*TexturePath),
			TEXT("T_NotebookQuest_BrassArrowClasp"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
		if (!Texture || Texture->GetImportedSize() != FIntPoint(216, 260)) return 1;
		Texture->LODGroup = TEXTUREGROUP_UI; Texture->CompressionSettings = TC_EditorIcon;
		Texture->MipGenSettings = TMGS_NoMipmaps; Texture->SRGB = true;
		if (Texture->AssetImportData) Texture->AssetImportData->Update(FPaths::ConvertRelativePathToFull(Source));
		Texture->PostEditChange(); FAssetRegistryModule::AssetCreated(Texture);
		if (!SaveAsset(Texture)) return 1;
		}
		if (!Texture || Texture->GetImportedSize() != FIntPoint(216, 260)) return 1;
		Row->Modify(); Row->WidgetTree->Modify(); Group->Modify();
		UImage* Clasp = Cast<UImage>(Row->WidgetTree->FindWidget(TEXT("Image_StatusClasp")));
		if (!Clasp)
		{
			Clasp = Row->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Image_StatusClasp"));
			Group->AddChildToCanvas(Clasp);
			Clasp->bIsVariable = true; Row->OnVariableAdded(Clasp->GetFName());
		}
		Clasp->Modify(); Clasp->SetDisplayLabel(TEXT("派遣中黄铜箭头扣（独立装饰）"));
		Clasp->SetBrushFromTexture(Texture);
		FSlateBrush ClaspBrush = Clasp->GetBrush();
		ClaspBrush.ImageSize = FVector2D(216.f, 260.f);
		ClaspBrush.SetUVRegion(FBox2f(FVector2f::ZeroVector, FVector2f(1.f)));
		Clasp->SetBrush(ClaspBrush);
		Clasp->SetVisibility(ESlateVisibility::HitTestInvisible);
		const UCanvasPanelSlot* PaperSlot = CastChecked<UCanvasPanelSlot>(Paper->Slot);
		const UCanvasPanelSlot* TextSlot = CastChecked<UCanvasPanelSlot>(Status->Slot);
		const float Height = PaperSlot->GetSize().Y * 0.30f;
		UCanvasPanelSlot* ClaspSlot = CastChecked<UCanvasPanelSlot>(Clasp->Slot);
		ClaspSlot->SetSize(FVector2D(Height * 216.f / 260.f, Height));
		ClaspSlot->SetPosition(FVector2D(TextSlot->GetPosition().X + TextSlot->GetSize().X - 5.f, (PaperSlot->GetSize().Y - Height) * 0.5f));
		ClaspSlot->SetZOrder(2);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error) return 1;
		UQuestListItemWidget* Defaults = Row->GeneratedClass->GetDefaultObject<UQuestListItemWidget>();
		Defaults->Modify(); Defaults->ActiveStatusTagBrush = Clasp->GetBrush();
		if (!SaveAsset(Row)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookStandaloneClasp: SAVED original paper plus independent brass decoration; backup=%s"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("AddQuestStatusTagInteraction")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		UImage* Tag = Row && Row->WidgetTree ? Cast<UImage>(Row->WidgetTree->FindWidget(TEXT("Image_2"))) : nullptr;
		UTextBlock* Text = Row && Row->WidgetTree ? Cast<UTextBlock>(Row->WidgetTree->FindWidget(TEXT("Text_Status"))) : nullptr;
		UButton* Paper = Row && Row->WidgetTree ? Cast<UButton>(Row->WidgetTree->FindWidget(TEXT("Button_Quest"))) : nullptr;
		UCanvasPanel* Surface = Tag ? Cast<UCanvasPanel>(Tag->GetParent()) : nullptr;
		if (!Surface || !Text || !Paper || Text->GetParent() != Surface
			|| Row->WidgetTree->FindWidget(TEXT("Group_StatusTag"))) return 1;
		const FString TexturePath(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList/T_NotebookQuest_StatusTab_Active"));
		if (FPackageName::DoesPackageExist(TexturePath)) return 1;
		const FString Source = FPaths::ProjectContentDir() / TEXT("UI/Inventory_UI/QuestPage/QuestList/SourcePNG/T_NotebookQuest_StatusTab_Active.png");
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *Source)) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookStatusTag_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString RowFilename = FPackageName::LongPackageNameToFilename(Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_QuestListItem.uasset")), *RowFilename, false) != COPY_OK) return 1;
		UTextureFactory* Factory = NewObject<UTextureFactory>();
		const uint8* Begin = Bytes.GetData();
		UTexture2D* Texture = Cast<UTexture2D>(Factory->FactoryCreateBinary(UTexture2D::StaticClass(), CreatePackage(*TexturePath),
			TEXT("T_NotebookQuest_StatusTab_Active"), RF_Public | RF_Standalone, nullptr, TEXT("png"), Begin, Begin + Bytes.Num(), GWarn));
		if (!Texture || Texture->GetImportedSize() != FIntPoint(1180, 1333)) return 1;
		Texture->LODGroup = TEXTUREGROUP_UI; Texture->CompressionSettings = TC_EditorIcon;
		Texture->MipGenSettings = TMGS_NoMipmaps; Texture->SRGB = true;
		if (Texture->AssetImportData) Texture->AssetImportData->Update(FPaths::ConvertRelativePathToFull(Source));
		Texture->PostEditChange();
		FAssetRegistryModule::AssetCreated(Texture);
		if (!SaveAsset(Texture)) return 1;
		Row->Modify(); Row->WidgetTree->Modify(); Surface->Modify(); Tag->Modify(); Text->Modify();
		UCanvasPanelSlot* TagSlot = CastChecked<UCanvasPanelSlot>(Tag->Slot);
		const FAnchorData TagLayout = TagSlot->GetLayout();
		const int32 TagZ = TagSlot->GetZOrder();
		const FVector2D TagPosition = TagSlot->GetPosition(), TagSize = TagSlot->GetSize();
		const FAnchorData TextLayout = CastChecked<UCanvasPanelSlot>(Text->Slot)->GetLayout();
		UCanvasPanel* Group = Row->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Group_StatusTag"));
		Group->bIsVariable = true; Row->OnVariableAdded(Group->GetFName());
		Group->SetDisplayLabel(TEXT("状态签（右滑与回弹）")); Group->bExpandedInDesigner = false;
		Group->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		UCanvasPanelSlot* GroupSlot = Surface->AddChildToCanvas(Group);
		GroupSlot->SetLayout(TagLayout); GroupSlot->SetZOrder(TagZ);
		Tag->RemoveFromParent();
		UCanvasPanelSlot* ImageSlot = Group->AddChildToCanvas(Tag);
		ImageSlot->SetPosition(FVector2D::ZeroVector); ImageSlot->SetSize(TagSize);
		Tag->bIsVariable = true;
		Text->RemoveFromParent();
		UCanvasPanelSlot* TextSlot = Group->AddChildToCanvas(Text);
		TextSlot->SetLayout(TextLayout); TextSlot->SetPosition(TextLayout.Offsets.GetTopLeft() - TagPosition); TextSlot->SetZOrder(1);
		UButton* Button = Row->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_StatusTag"));
		Button->bIsVariable = true; Row->OnVariableAdded(Button->GetFName());
		Button->SetDisplayLabel(TEXT("状态签固定命中区（不随滑动）"));
		if (FBoolProperty* Focusable = FindFProperty<FBoolProperty>(UButton::StaticClass(), TEXT("IsFocusable")))
			Focusable->SetPropertyValue_InContainer(Button, false);
		FSlateBrush Empty; Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
		FButtonStyle Style; Style.SetNormal(Empty).SetHovered(Empty).SetPressed(Empty).SetDisabled(Empty);
		Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f)); Button->SetStyle(Style);
		Button->SetBackgroundColor(FLinearColor::Transparent);
		UCanvasPanelSlot* HitSlot = Surface->AddChildToCanvas(Button);
		const UCanvasPanelSlot* PaperSlot = CastChecked<UCanvasPanelSlot>(Paper->Slot);
		HitSlot->SetPosition(FVector2D(PaperSlot->GetPosition().X + PaperSlot->GetSize().X, TagPosition.Y));
		HitSlot->SetSize(FVector2D(64.f, TagSize.Y)); HitSlot->SetZOrder(6);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error) return 1;
		UQuestListItemWidget* Defaults = Row->GeneratedClass->GetDefaultObject<UQuestListItemWidget>();
		Defaults->Modify();
		FSlateBrush Active;
		Active.SetResourceObject(Texture); Active.DrawAs = ESlateBrushDrawType::Image;
		Active.ImageSize = FVector2D(1180.f, 1333.f);
		Active.SetUVRegion(FBox2f(FVector2f(0.f, 138.f / 1333.f), FVector2f(1.f, 1193.f / 1333.f)));
		Defaults->ActiveStatusTagBrush = Active;
		if (!SaveAsset(Row)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookStatusTag: SAVED group, fixed target and original metal-clasp PNG; backup=%s"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("AddQuestListLiftContainer")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		UWidget* Paper = Row && Row->WidgetTree ? Row->WidgetTree->FindWidget(TEXT("Button_Quest")) : nullptr;
		UCanvasPanel* Root = Paper ? Cast<UCanvasPanel>(Paper->GetParent()) : nullptr;
		if (!Root || Row->WidgetTree->FindWidget(TEXT("Lift_QuestSurface"))) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookListLift_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_QuestListItem.uasset")), *Filename, false) != COPY_OK) return 1;
		Row->Modify(); Row->WidgetTree->Modify(); Root->Modify();
		const TArray<UWidget*> Children = Root->GetAllChildren();
		UCanvasPanel* Surface = Row->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Lift_QuestSurface"));
		Surface->bIsVariable = true;
		Row->OnVariableAdded(Surface->GetFName());
		Surface->SetDisplayLabel(TEXT("委托整卡（悬浮拿起）"));
		Surface->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		Surface->bExpandedInDesigner = false;
		UCanvasPanelSlot* SurfaceSlot = Root->AddChildToCanvas(Surface);
		SurfaceSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		SurfaceSlot->SetOffsets(FMargin(0.f));
		for (UWidget* Child : Children)
		{
			UCanvasPanelSlot* OldSlot = CastChecked<UCanvasPanelSlot>(Child->Slot);
			const FAnchorData Layout = OldSlot->GetLayout();
			const int32 Z = OldSlot->GetZOrder();
			const bool bAutoSize = OldSlot->GetAutoSize();
			Child->Modify(); Child->RemoveFromParent();
			UCanvasPanelSlot* NewSlot = Surface->AddChildToCanvas(Child);
			NewSlot->SetLayout(Layout); NewSlot->SetZOrder(Z); NewSlot->SetAutoSize(bAutoSize);
		}
		UButton* Button = CastChecked<UButton>(Paper);
		FButtonStyle Style = Button->GetStyle();
		Style.Hovered = Style.Pressed = Style.Normal;
		Button->SetStyle(Style);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error || !SaveAsset(Row)) return 1;
		UE_LOG(LogTemp, Display, TEXT("QuestListLift: SAVED shared visual container, original layers/slots preserved; backup=%s"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ExpandQuestClaspViewport")))
	{
		UScrollBox* Scroll = Cast<UScrollBox>(Blueprint->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
		UCanvasPanelSlot* ScrollSlot = Scroll ? Cast<UCanvasPanelSlot>(Scroll->Slot) : nullptr;
		if (!ScrollSlot || !FMath::IsNearlyEqual(ScrollSlot->GetSize().X, 648.0, 0.1)) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookClaspViewport_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify(); ScrollSlot->Modify();
		ScrollSlot->SetSize(FVector2D(680.f, ScrollSlot->GetSize().Y));
		for (int32 Index = 0; Index < Scroll->GetChildrenCount(); ++Index)
		{
			UScrollBoxSlot* RowSlot = CastChecked<UScrollBoxSlot>(Scroll->GetChildAt(Index)->Slot);
			RowSlot->Modify();
			FMargin Padding = RowSlot->GetPadding(); Padding.Right += 32.f;
			RowSlot->SetPadding(Padding);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookClaspViewport: SAVED 32px right clearance, row/card positions retained; backup=%s"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("FixQuestListOverflow")))
	{
		UScrollBox* Scroll = Cast<UScrollBox>(Blueprint->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
		UCanvasPanelSlot* Slot = Scroll ? Cast<UCanvasPanelSlot>(Scroll->Slot) : nullptr;
		if (!Slot || !Slot->GetPosition().Equals(FVector2D(-34.f, 168.f), 0.1f)
			|| !Slot->GetSize().Equals(FVector2D(616.f, 520.f), 0.1f)) return 1;
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookListOverflow_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(Backup / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify(); Slot->Modify();
		Slot->SetPosition(FVector2D(-50.f, 160.f));
		Slot->SetSize(FVector2D(648.f, 528.f));
		for (int32 Index = 0; Index < Scroll->GetChildrenCount(); ++Index)
		{
			UScrollBoxSlot* RowSlot = CastChecked<UScrollBoxSlot>(Scroll->GetChildAt(Index)->Slot);
			RowSlot->Modify();
			RowSlot->SetPadding(FMargin(16.f, Index == 0 ? 8.f : 0.f, 16.f, 0.f));
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("QuestListOverflow: SAVED expanded viewport; paper position preserved by row insets; backup=%s"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("OrganizeQuestListTextures")))
	{
		const TCHAR* OldNames[] = {TEXT("ChatGPT_Image_2026年10月17日_19_34_44"),
			TEXT("ChatGPT_Image_2026年10月17日_19_44_02"), TEXT("透明背景羊皮纸索引标签")};
		const TCHAR* NewNames[] = {TEXT("T_NotebookQuest_Card"), TEXT("T_NotebookQuest_SelectedRibbon"), TEXT("T_NotebookQuest_StatusTab")};
		const FString Destination(TEXT("/Game/UI/Inventory_UI/QuestPage/QuestList"));
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		if (!Row || !Row->WidgetTree) return 1;
		IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		Registry.SearchAllAssets(true);
		TArray<UTexture2D*> Textures;
		TArray<FAssetRenameData> Renames;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FString Package = FString(TEXT("/Game/BluePrints/Widget/Menu/")) + OldNames[Index];
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *(Package + TEXT(".") + OldNames[Index]));
			if (!Texture || FPackageName::DoesPackageExist(Destination / NewNames[Index])) return 1;
			TArray<FName> Referencers;
			Registry.GetReferencers(FName(*Package), Referencers);
			for (FName Ref : Referencers)
			{
				UE_LOG(LogTemp, Display, TEXT("QuestListOrganize: %s referenced by %s"), OldNames[Index], *Ref.ToString());
				// Stop before changing anything if the move would involve an unexpected asset.
				if (Ref != Row->GetOutermost()->GetFName()) return 1;
			}
			Textures.Add(Texture);
			Renames.Emplace(TWeakObjectPtr<UObject>(Texture), Destination, FString(NewNames[Index]));
		}
		const FString Backup = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookListTextures_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*Backup, true);
		TArray<UObject*> Originals{Row};
		for (UTexture2D* Texture : Textures) Originals.Add(Texture);
		for (UObject* Asset : Originals)
		{
			const FString Filename = FPackageName::LongPackageNameToFilename(Asset->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
			if (IFileManager::Get().Copy(*(Backup / (Asset->GetName() + TEXT(".uasset"))), *Filename, false) != COPY_OK) return 1;
		}
		if (!FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get().RenameAssets(Renames)) return 1;
		for (UTexture2D* Texture : Textures) if (!SaveAsset(Texture)) return 1;
		FBlueprintEditorUtils::MarkBlueprintAsModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error || !SaveAsset(Row)) return 1;
		for (UTexture2D* Texture : Textures)
			UE_LOG(LogTemp, Display, TEXT("QuestListOrganize: SAVED %s"), *Texture->GetPathName());
		UE_LOG(LogTemp, Display, TEXT("QuestListOrganize: backup=%s; original source images retained"), *Backup);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("AddQuestListSoftShadows")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		if (!Row || !Row->WidgetTree) return 1;
		UButton* Paper = Cast<UButton>(Row->WidgetTree->FindWidget(TEXT("Button_Quest")));
		UImage* Tag = Cast<UImage>(Row->WidgetTree->FindWidget(TEXT("Image_2")));
		UCanvasPanel* Canvas = Paper ? Cast<UCanvasPanel>(Paper->GetParent()) : nullptr;
		UCanvasPanelSlot* PaperSlot = Paper ? Cast<UCanvasPanelSlot>(Paper->Slot) : nullptr;
		UCanvasPanelSlot* TagSlot = Tag ? Cast<UCanvasPanelSlot>(Tag->Slot) : nullptr;
		if (!Canvas || !PaperSlot || !TagSlot || Tag->GetParent() != Canvas
			|| !Paper->GetStyle().Normal.GetResourceObject() || !Tag->GetBrush().GetResourceObject()
			|| Row->WidgetTree->FindWidget(TEXT("Shadow_QuestPaper"))
			|| Row->WidgetTree->FindWidget(TEXT("Shadow_StatusTag"))) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookListSoftShadows_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_QuestListItem.uasset")), *Filename, false) != COPY_OK) return 1;
		Row->Modify();
		Row->WidgetTree->Modify();
		Canvas->Modify();
		auto AddShadow = [&](const TCHAR* Name, const TCHAR* Label, const FSlateBrush& Source,
			const FAnchorData& Layout, int32 Z, FVector2D Drop, float Strength, float Radius)
		{
			UCanvasPanel* Group = Row->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), Name);
			Row->OnVariableAdded(Group->GetFName());
			Group->bIsVariable = true;
			Group->bExpandedInDesigner = false;
			Group->SetDisplayLabel(Label);
			Group->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			UCanvasPanelSlot* GroupSlot = Canvas->AddChildToCanvas(Group);
			GroupSlot->SetLayout(Layout);
			GroupSlot->SetZOrder(Z);
			int32 TapIndex = 0;
			auto AddTap = [&](FVector2D Offset, float Alpha)
			{
				const FName TapName(*FString::Printf(TEXT("%s_Tap%02d"), Name, TapIndex++));
				UImage* Tap = Row->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TapName);
				Row->OnVariableAdded(TapName);
				FSlateBrush Brush = Source;
				Brush.TintColor = FSlateColor(FLinearColor::White);
				Tap->SetBrush(Brush);
				Tap->SetColorAndOpacity(FLinearColor(0.006f, 0.003f, 0.001f, Alpha * Strength));
				Tap->SetVisibility(ESlateVisibility::HitTestInvisible);
				Tap->SetLockedInDesigner(true);
				UCanvasPanelSlot* Slot = Group->AddChildToCanvas(Tap);
				Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
				Slot->SetOffsets(FMargin(Offset.X, Offset.Y, -Offset.X, -Offset.Y));
			};
			// Feather the existing alpha silhouette; the user's source texture stays untouched.
			AddTap(Drop, 0.16f);
			for (int32 Ring = 0; Ring < 2; ++Ring)
			{
				const float Distance = Radius * (Ring == 0 ? 0.55f : 1.f);
				const float Alpha = Ring == 0 ? 0.018f : 0.006f;
				for (int32 Tap = 0; Tap < 8; ++Tap)
				{
					const float Angle = Tap * PI / 4.f;
					AddTap(Drop + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Distance, Alpha);
				}
			}
		};
		AddShadow(TEXT("Shadow_StatusTag"), TEXT("状态签柔影（透明度调强弱）"), Tag->GetBrush(),
			TagSlot->GetLayout(), 0, FVector2D(1.2f, 2.4f), 0.8f, 4.f);
		AddShadow(TEXT("Shadow_QuestPaper"), TEXT("纸卡柔影（透明度调强弱）"), Paper->GetStyle().Normal,
			PaperSlot->GetLayout(), 2, FVector2D(1.5f, 2.5f), 1.f, 5.5f);
		TagSlot->Modify();
		TagSlot->SetZOrder(1);
		PaperSlot->Modify();
		PaperSlot->SetZOrder(3);
		for (const TCHAR* Name : {TEXT("Text_Status"), TEXT("Image_Selected")})
		{
			UWidget* Widget = Row->WidgetTree->FindWidget(Name);
			if (UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
			{
				Slot->Modify();
				Slot->SetZOrder(FString(Name) == TEXT("Text_Status") ? 4 : 5);
			}
		}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error || !SaveAsset(Row)) return 1;
		UE_LOG(LogTemp, Display, TEXT("QuestListShadow: SAVED current paper/tag silhouettes; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("RefineQuestListSpacing")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		UScrollBox* Scroll = Cast<UScrollBox>(Blueprint->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
		UCanvasPanelSlot* ScrollSlot = Scroll ? Cast<UCanvasPanelSlot>(Scroll->Slot) : nullptr;
		if (!ScrollSlot || !Row || !Row->WidgetTree) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookQuestListSpacing_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		const FString RowFilename = FPackageName::LongPackageNameToFilename(
			Row->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_QuestListItem.uasset")), *RowFilename, false) != COPY_OK) return 1;
		Row->Modify();
		for (const TCHAR* Name : {TEXT("Text_Title"), TEXT("Text_Location"), TEXT("Text_Summary"), TEXT("Text_Status")})
		{
			UTextBlock* Text = Cast<UTextBlock>(Row->WidgetTree->FindWidget(Name));
			if (!Text) return 1;
			Text->Modify();
			Text->SetColorAndOpacity(FSlateColor(FString(Name) == TEXT("Text_Title")
				? FLinearColor::Black : FLinearColor(0.012f, 0.006f, 0.002f, 1.f)));
			if (FString(Name) == TEXT("Text_Title") || FString(Name) == TEXT("Text_Summary"))
			{
				UCanvasPanelSlot* TextSlot = CastChecked<UCanvasPanelSlot>(Text->Slot);
				TextSlot->Modify();
				TextSlot->SetPosition(FVector2D(218.f, TextSlot->GetPosition().Y));
				TextSlot->SetSize(FVector2D(328.f, TextSlot->GetSize().Y));
			}
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error || !SaveAsset(Row)) return 1;
		Blueprint->Modify();
		ScrollSlot->Modify();
		ScrollSlot->SetPosition(FVector2D(-34.f, 168.f));
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("QuestListLayout: spacing refined; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ApplyQuestListLayout")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		UCanvasPanel* Root = Row && Row->WidgetTree ? Cast<UCanvasPanel>(Row->WidgetTree->RootWidget) : nullptr;
		auto Find = [Row](const TCHAR* Name) -> UWidget* { return Row ? Row->WidgetTree->FindWidget(Name) : nullptr; };
		UButton* Button = Cast<UButton>(Find(TEXT("Button_Quest")));
		UCanvasPanel* Content = Cast<UCanvasPanel>(Find(TEXT("CanvasPanel_Content")));
		UImage* Tag = Cast<UImage>(Find(TEXT("Image_2")));
		UTextBlock* Status = Cast<UTextBlock>(Find(TEXT("Text_Status")));
		UScrollBox* Scroll = Cast<UScrollBox>(Blueprint->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList")));
		if (!Root || !Button || !Content || !Tag || !Status || !Scroll
			|| !Find(TEXT("Image_QuestIcon")) || !Find(TEXT("Text_Title"))
			|| !Find(TEXT("Text_Location")) || !Find(TEXT("Text_Summary"))
			|| !Button->GetStyle().Normal.GetResourceObject()) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookQuestListLayout_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		for (UWidgetBlueprint* BP : {Blueprint, Row})
		{
			const FString Filename = FPackageName::LongPackageNameToFilename(
				BP->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
			if (IFileManager::Get().Copy(*(BackupDirectory / (BP->GetName() + TEXT(".uasset"))), *Filename, false) != COPY_OK) return 1;
			BP->Modify();
			BP->WidgetTree->Modify();
		}
		auto Place = [](UWidget* Widget, FVector2D Position, FVector2D Size, int32 Z)
		{
			Widget->Modify();
			UCanvasPanelSlot* Slot = CastChecked<UCanvasPanelSlot>(Widget->Slot);
			Slot->Modify();
			Slot->SetAnchors(FAnchors(0.f, 0.f));
			Slot->SetAlignment(FVector2D::ZeroVector);
			Slot->SetAutoSize(false);
			Slot->SetPosition(Position);
			Slot->SetSize(Size);
			Slot->SetZOrder(Z);
		};
		USizeBox* Size = Row->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("Size_QuestRow"));
		Row->OnVariableAdded(Size->GetFName());
		Size->SetWidthOverride(616.f);
		Size->SetHeightOverride(170.f);
		Row->WidgetTree->RootWidget = Size;
		Size->AddChild(Root);
		Row->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignTimeSize = FVector2D(616.f, 170.f);
		Row->GeneratedClass->GetDefaultObject<UUserWidget>()->DesignSizeMode = EDesignPreviewSizeMode::Desired;
		Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		FButtonStyle Style = Button->GetStyle();
		FSlateBrush Paper = Style.Normal;
		Paper.DrawAs = ESlateBrushDrawType::Image;
		Paper.ImageSize = FVector2D(568.f, 160.f);
		Paper.SetUVRegion(FBox2f(FVector2f(35.f / 2172.f, 94.f / 724.f), FVector2f(2141.f / 2172.f, 618.f / 724.f)));
		Paper.TintColor = FSlateColor(FLinearColor::White);
		Style.Normal = Paper;
		Style.Hovered = Paper;
		Style.Pressed = Paper;
		Style.Pressed.TintColor = FSlateColor(FLinearColor(0.94f, 0.90f, 0.84f, 1.f));
		Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
		Button->SetStyle(Style);
		Button->SetBackgroundColor(FLinearColor::White);
		Button->SetColorAndOpacity(FLinearColor::White);
		Place(Button, FVector2D::ZeroVector, FVector2D(568.f, 160.f), 1);
		if (UButtonSlot* Slot = Cast<UButtonSlot>(Button->GetContentSlot()))
		{
			Slot->SetPadding(FMargin(0.f));
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetVerticalAlignment(VAlign_Fill);
		}
		if (UOverlaySlot* Slot = Cast<UOverlaySlot>(Content->Slot))
		{
			Slot->SetPadding(FMargin(0.f));
			Slot->SetHorizontalAlignment(HAlign_Fill);
			Slot->SetVerticalAlignment(VAlign_Fill);
		}
		Place(Tag, FVector2D(548.f, 24.f), FVector2D(68.f, 112.f), 0);
		Tag->SetVisibility(ESlateVisibility::HitTestInvisible);
		FSlateBrush TagBrush = Tag->GetBrush();
		TagBrush.DrawAs = ESlateBrushDrawType::Image;
		Tag->SetBrush(TagBrush);
		Status->RemoveFromParent();
		Root->AddChildToCanvas(Status);
		Place(Status, FVector2D(576.f, 44.f), FVector2D(30.f, 96.f), 2);
		Status->SetAutoWrapText(true);
		Status->SetWrapTextAt(22.f);
		Status->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
		Status->SetJustification(ETextJustify::Center);
		const FLinearColor Ink(0.046f, 0.021f, 0.008f, 1.f);
		auto SetText = [&](const TCHAR* Name, FVector2D Position, FVector2D Extent, float FontSize)
		{
			UTextBlock* Text = CastChecked<UTextBlock>(Find(Name));
			if (Text != Status) Place(Text, Position, Extent, 2);
			FSlateFontInfo Font = Text->GetFont();
			Font.Size = FontSize;
			Text->SetFont(Font);
			Text->SetColorAndOpacity(FSlateColor(Ink));
			Text->SetVisibility(ESlateVisibility::HitTestInvisible);
			Text->SetRenderTranslation(FVector2D::ZeroVector);
		};
		SetText(TEXT("Text_Title"), FVector2D(246.f, 11.f), FVector2D(304.f, 34.f), 20.f);
		SetText(TEXT("Text_Location"), FVector2D(248.f, 51.f), FVector2D(300.f, 26.f), 14.f);
		SetText(TEXT("Text_Summary"), FVector2D(248.f, 101.f), FVector2D(298.f, 50.f), 14.f);
		SetText(TEXT("Text_Status"), {}, {}, 16.f);
		UTextBlock* Summary = CastChecked<UTextBlock>(Find(TEXT("Text_Summary")));
		Summary->SetAutoWrapText(true);
		Summary->SetWrapTextAt(294.f);
		Summary->SetLineHeightPercentage(1.05f);
		UImage* Icon = CastChecked<UImage>(Find(TEXT("Image_QuestIcon")));
		Place(Icon, FVector2D(22.f, 20.f), FVector2D(180.f, 120.f), 1);
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		FSlateBrush IconBrush = Icon->GetBrush();
		IconBrush.DrawAs = ESlateBrushDrawType::Image;
		Icon->SetBrush(IconBrush);
		if (UImage* Selected = Cast<UImage>(Find(TEXT("Image_Selected"))))
		{
			Selected->RemoveFromParent();
			Root->AddChildToCanvas(Selected);
			Place(Selected, FVector2D(2.f, 6.f), FVector2D(18.f, 56.f), 3);
			Selected->SetVisibility(ESlateVisibility::Hidden);
		}
		Place(Scroll, FVector2D(-34.f, 185.f), FVector2D(616.f, 520.f), 1);
		Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
		Scroll->SetAllowOverscroll(false);
		Scroll->SetConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible);
		// A manual designer row is a visual preview only; BuildQuestList replaces it at runtime.
		for (UWidget* Child : Scroll->GetAllChildren())
			if (UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Child->Slot)) Slot->SetSize(FVector2D(616.f, 170.f));
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Row);
		FKismetEditorUtilities::CompileBlueprint(Row);
		if (Row->Status == BS_Error || !SaveAsset(Row)) return 1;
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("QuestListLayout: SAVED both widgets; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ProbeQuestListLayout")))
	{
		UWidgetBlueprint* Row = LoadObject<UWidgetBlueprint>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/WBP_QuestListItem.WBP_QuestListItem"));
		if (!Row || !Row->WidgetTree) return 1;
		for (UWidgetBlueprint* BP : {Blueprint, Row})
		{
			UE_LOG(LogTemp, Display, TEXT("QuestListProbe: BLUEPRINT %s"), *BP->GetName());
			BP->WidgetTree->ForEachWidget([](UWidget* Widget)
			{
				UE_LOG(LogTemp, Display, TEXT("QuestListProbe: %s %s parent=%s opacity=%g scale=%s visibility=%d"),
					*Widget->GetName(), *Widget->GetClass()->GetName(), *GetNameSafe(Widget->GetParent()),
					Widget->GetRenderOpacity(), *Widget->GetRenderTransform().Scale.ToString(), int32(Widget->GetVisibility()));
				if (const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
					UE_LOG(LogTemp, Display, TEXT("QuestListProbe: SLOT %s pos=%s size=%s anchor=%s/%s align=%s z=%d auto=%d"),
						*Widget->GetName(), *Slot->GetPosition().ToString(), *Slot->GetSize().ToString(),
						*Slot->GetAnchors().Minimum.ToString(), *Slot->GetAnchors().Maximum.ToString(),
						*Slot->GetAlignment().ToString(), Slot->GetZOrder(), Slot->GetAutoSize());
				if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
					UE_LOG(LogTemp, Display, TEXT("QuestListProbe: TEXT %s text=%s size=%g color=%s wrap=%g autoWrap=%d"),
						*Text->GetName(), *Text->GetText().ToString(), Text->GetFont().Size,
						*Text->GetColorAndOpacity().GetSpecifiedColor().ToString(), Text->GetWrapTextAt(), Text->GetAutoWrapText());
				auto LogBrush = [Widget](const FSlateBrush& Brush, const TCHAR* State)
				{
					UTexture2D* Texture = Cast<UTexture2D>(Brush.GetResourceObject());
					UE_LOG(LogTemp, Display, TEXT("QuestListProbe: BRUSH %s %s resource=%s tint=%s draw=%d size=%s source=%s"),
						*Widget->GetName(), State, *GetPathNameSafe(Brush.GetResourceObject()),
						*Brush.TintColor.GetSpecifiedColor().ToString(), int32(Brush.DrawAs), *Brush.ImageSize.ToString(),
						Texture && Texture->AssetImportData ? *Texture->AssetImportData->GetFirstFilename() : TEXT(""));
				};
				if (const UImage* Image = Cast<UImage>(Widget))
				{
					LogBrush(Image->GetBrush(), TEXT("Image"));
					UE_LOG(LogTemp, Display, TEXT("QuestListProbe: IMAGECOLOR %s %s"), *Image->GetName(), *Image->GetColorAndOpacity().ToString());
				}
				if (const UButton* Button = Cast<UButton>(Widget))
				{
					LogBrush(Button->GetStyle().Normal, TEXT("Normal"));
					LogBrush(Button->GetStyle().Hovered, TEXT("Hovered"));
					LogBrush(Button->GetStyle().Pressed, TEXT("Pressed"));
					UE_LOG(LogTemp, Display, TEXT("QuestListProbe: BUTTON %s background=%s content=%s"),
						*Button->GetName(), *Button->GetBackgroundColor().ToString(), *Button->GetColorAndOpacity().ToString());
				}
				if (const USizeBox* Box = Cast<USizeBox>(Widget))
					UE_LOG(LogTemp, Display, TEXT("QuestListProbe: SIZEBOX %s %g x %g"), *Box->GetName(), Box->GetWidthOverride(), Box->GetHeightOverride());
			});
		}
		return 0;
	}
	if (FParse::Param(*Params, TEXT("MatchFilterLabelSize")))
	{
		UTextBlock* Pending = Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionPending")));
		UTextBlock* Active = Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionActive")));
		UTextBlock* Completed = Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionCompleted")));
		if (!Pending || !Active || !Completed || Active->GetFont().Size != 21.f
			|| Completed->GetFont().Size != Active->GetFont().Size) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookLabelSize_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify();
		Pending->Modify();
		FSlateFontInfo Font = Pending->GetFont();
		Font.Size = Active->GetFont().Size;
		Pending->SetFont(Font);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: pending font 24 -> 21, others unchanged; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TuneDefaultOnly")))
	{
		TArray<UImage*> Frames;
		TArray<UImage*> Highlights;
		for (const TCHAR* Suffix : {TEXT("Pending"), TEXT("Active"), TEXT("Completed")})
		{
			const FString Prefix = FString(TEXT("Image_Commission")) + Suffix;
			const FString FrameName = FString(Suffix) == TEXT("Pending") ? TEXT("Image_27") : Prefix + TEXT("Normal");
			UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(*FrameName));
			if (!Frame) return 1;
			Frames.Add(Frame);
			for (const TCHAR* State : {TEXT("Hover"), TEXT("Pressed")})
			{
				UImage* Image = Cast<UImage>(Blueprint->WidgetTree->FindWidget(*(Prefix + State)));
				if (!Image) return 1;
				Highlights.Add(Image);
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookDefaultTone_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify();
		for (UImage* Frame : Frames)
		{
			Frame->Modify();
			Frame->SetColorAndOpacity(FLinearColor(0.88f, 0.84f, 0.78f, 1.f));
		}
		for (UImage* Image : Highlights)
		{
			Image->Modify();
			Image->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.f));
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: warmer default, no persistent highlight; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("SlimSelectedFilterButtons")))
	{
		const TCHAR* Suffixes[] = {TEXT("Pending"), TEXT("Active"), TEXT("Completed")};
		TArray<UCanvasPanel*> Groups;
		for (const TCHAR* Suffix : Suffixes)
		{
			UCanvasPanel* Group = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(
				*(FString(TEXT("Group_Commission")) + Suffix)));
			UCanvasPanelSlot* Slot = Group ? Cast<UCanvasPanelSlot>(Group->Slot) : nullptr;
			if (!Slot || Group->GetChildrenCount() != 5
				|| !Slot->GetSize().Equals(FVector2D(184.f, 78.f), 0.05f))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: unexpected group size %s: %s"),
					Suffix, Slot ? *Slot->GetSize().ToString() : TEXT("missing"));
				return 1;
			}
			Groups.Add(Group);
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookSlimSelectedFilters_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify();
		for (int32 Index = 0; Index < 3; ++Index)
		{
			UCanvasPanel* Group = Groups[Index];
			UCanvasPanelSlot* GroupSlot = CastChecked<UCanvasPanelSlot>(Group->Slot);
			UE_LOG(LogTemp, Display, TEXT("NotebookFilter: preserve %s center from position %s"),
				Suffixes[Index], *GroupSlot->GetPosition().ToString());
			GroupSlot->Modify();
			GroupSlot->SetPosition(GroupSlot->GetPosition() + FVector2D(0.f, 5.f));
			GroupSlot->SetSize(FVector2D(184.f, 68.f));
			for (UWidget* Child : Group->GetAllChildren())
			{
				UCanvasPanelSlot* Slot = CastChecked<UCanvasPanelSlot>(Child->Slot);
				Slot->Modify();
				const bool bFill = Child->GetName().EndsWith(TEXT("Fill"));
				Slot->SetPosition(bFill ? FVector2D(6.f, 7.f) : FVector2D::ZeroVector);
				Slot->SetSize(bFill ? FVector2D(172.f, 54.f) : FVector2D(184.f, 68.f));
				if (UButton* Button = Cast<UButton>(Child))
				{
					if (UButtonSlot* TextSlot = Cast<UButtonSlot>(Button->GetContentSlot()))
					{
						TextSlot->Modify();
						TextSlot->SetPadding(FMargin(0.f));
						TextSlot->SetHorizontalAlignment(HAlign_Center);
						TextSlot->SetVerticalAlignment(VAlign_Center);
					}
				}
				if (UImage* Image = Cast<UImage>(Child))
				{
					Image->Modify();
					const bool bNormal = Index == 0 ? Child->GetName() == TEXT("Image_27")
						: Child->GetName().EndsWith(TEXT("Normal"));
					const bool bHover = Child->GetName().EndsWith(TEXT("Hover"));
					if (bNormal || bHover)
						Image->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f,
							bNormal ? (Index == 0 ? 0.f : 1.f) : (Index == 0 ? 1.f : 0.f)));
				}
			}
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: 184x68 with pending selected saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("GroupFilterButtons")))
	{
		UCanvasPanel* LeftPage = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(TEXT("LeftPage")));
		if (!LeftPage) return 1;
		const TCHAR* Suffixes[] = {TEXT("Pending"), TEXT("Active"), TEXT("Completed")};
		const TCHAR* Labels[] = {TEXT("待处理按钮（整体拖动）"), TEXT("进行中按钮（整体拖动）"), TEXT("已完成按钮（整体拖动）")};
		struct FLayer
		{
			UWidget* Widget;
			FVector2D Position;
			FVector2D Size;
			int32 ZOrder;
		};
		TArray<TArray<FLayer>> Layers;
		TArray<FAnchorData> GroupLayouts;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FString Prefix = FString(TEXT("Image_Commission")) + Suffixes[Index];
			const FString GroupName = FString(TEXT("Group_Commission")) + Suffixes[Index];
			if (Blueprint->WidgetTree->FindWidget(*GroupName)) return 1;
			const TArray<FString> Names = {
				Index == 0 ? FString(TEXT("Image_27")) : Prefix + TEXT("Normal"),
				Prefix + TEXT("Hover"), Prefix + TEXT("Pressed"),
				FString(TEXT("Button_Commission")) + Suffixes[Index], Prefix + TEXT("Fill")};
			TArray<FLayer>& GroupLayers = Layers.AddDefaulted_GetRef();
			for (const FString& Name : Names)
			{
				UWidget* Widget = Blueprint->WidgetTree->FindWidget(*Name);
				UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
				if (!Slot || Widget->GetParent() != LeftPage
					|| Slot->GetAnchors().Minimum != FVector2D::ZeroVector
					|| Slot->GetAnchors().Maximum != FVector2D::ZeroVector
					|| Slot->GetAlignment() != FVector2D::ZeroVector || Slot->GetAutoSize())
				{
					UE_LOG(LogTemp, Error, TEXT("NotebookFilter: unsupported grouping layout: %s"), *Name);
					return 1;
				}
				if (GroupLayers.IsEmpty()) GroupLayouts.Add(Slot->GetLayout());
				GroupLayers.Add({Widget, Slot->GetPosition(), Slot->GetSize(), Slot->GetZOrder()});
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookGroupedFilterButtons_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify();
		Blueprint->WidgetTree->Modify();
		LeftPage->Modify();
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FString GroupName = FString(TEXT("Group_Commission")) + Suffixes[Index];
			UCanvasPanel* Group = Blueprint->WidgetTree->ConstructWidget<UCanvasPanel>(
				UCanvasPanel::StaticClass(), FName(*GroupName));
			Group->SetDisplayLabel(Labels[Index]);
			Blueprint->OnVariableAdded(Group->GetFName());
			Group->bIsVariable = true;
			Group->bExpandedInDesigner = false;
			Group->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			UCanvasPanelSlot* GroupSlot = LeftPage->AddChildToCanvas(Group);
			GroupSlot->SetLayout(GroupLayouts[Index]);
			int32 MaxZOrder = 0;
			const FVector2D Origin = Layers[Index][0].Position;
			for (const FLayer& Layer : Layers[Index])
			{
				Layer.Widget->Modify();
				Layer.Widget->RemoveFromParent();
				UCanvasPanelSlot* Slot = Group->AddChildToCanvas(Layer.Widget);
				Slot->SetPosition(Layer.Position - Origin);
				Slot->SetSize(Layer.Size);
				Slot->SetZOrder(Layer.ZOrder);
				Layer.Widget->SetLockedInDesigner(true);
				MaxZOrder = FMath::Max(MaxZOrder, Layer.ZOrder);
				if (UButton* Button = Cast<UButton>(Layer.Widget))
				{
					if (UWidget* Label = Button->GetContent())
					{
						Label->Modify();
						Label->SetLockedInDesigner(true);
					}
				}
			}
			GroupSlot->SetZOrder(MaxZOrder);
		}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: three movable groups saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("AuditFilterArt")))
	{
		IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
		Registry.SearchAllAssets(true);
		TArray<FAssetData> Assets;
		Registry.GetAssetsByPath(FName(TextureDirectory), Assets, true);
		Registry.GetAssetsByPath(FName(TEXT("/Game/BluePrints/Widget/Menu")), Assets, false);
		for (const FAssetData& Asset : Assets)
		{
			const FString Name = Asset.AssetName.ToString();
			if (!Name.StartsWith(TEXT("T_NotebookFilter_"))
				&& !Name.StartsWith(TEXT("ChatGPT_图像_2026年10月15日"))
				&& !Name.StartsWith(TEXT("ChatGPT_图像_2026年10月16日")))
			{
				continue;
			}
			TArray<FName> Referencers;
			Registry.GetReferencers(Asset.PackageName, Referencers,
				UE::AssetRegistry::EDependencyCategory::Package);
			Referencers.Sort(FNameLexicalLess());
			FString References;
			for (const FName& Referencer : Referencers)
			{
				if (!References.IsEmpty()) References += TEXT(",");
				References += Referencer.ToString();
			}
			UE_LOG(LogTemp, Display, TEXT("NotebookFilterAudit asset=%s references=%s"),
				*Asset.PackageName.ToString(), References.IsEmpty() ? TEXT("<none>") : *References);
		}
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ExportUserArt")))
	{
		for (const TCHAR* WidgetName : {TEXT("Image_27"), TEXT("Image_15"), TEXT("Image_149")})
		{
			const UImage* Image = Cast<UImage>(Blueprint->WidgetTree->FindWidget(WidgetName));
			UTexture2D* Texture = Image ? Cast<UTexture2D>(Image->GetBrush().GetResourceObject()) : nullptr;
			if (!Texture) return 1;
			const int32 Width = Texture->Source.GetSizeX();
			const int32 Height = Texture->Source.GetSizeY();
			const ETextureSourceFormat Format = Texture->Source.GetFormat();
			TArray64<uint8> Raw;
			UE_LOG(LogTemp, Display, TEXT("NotebookUserArt: %s texture=%s size=%dx%d format=%d"),
				WidgetName, *Texture->GetName(), Width, Height, static_cast<int32>(Format));
			if (Format != TSF_BGRA8 || !Texture->Source.GetMipData(Raw, 0)
				|| Raw.Num() != static_cast<int64>(Width) * Height * 4) return 1;
			const FString Path = FPaths::ProjectSavedDir() / TEXT("Automation/NotebookFilter") /
				(FString(WidgetName) + TEXT("_UserArt.bmp"));
			if (!FFileHelper::CreateBitmap(*Path, Width, Height, reinterpret_cast<const FColor*>(Raw.GetData()))) return 1;
		}
		for (const TCHAR* TextureName : {TEXT("T_CommissionCard_PaperA_v3"), TEXT("T_CommissionCard_PaperB_v3"), TEXT("T_CommissionCard_PaperC_v3")})
		{
			const FString AssetPath = FString(TEXT("/Game/UI/Commission/Selection/")) + TextureName
				+ TEXT(".") + TextureName;
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *AssetPath);
			if (!Texture) return 1;
			const int32 Width = Texture->Source.GetSizeX();
			const int32 Height = Texture->Source.GetSizeY();
			TArray64<uint8> Raw;
			UE_LOG(LogTemp, Display, TEXT("NotebookUserArt: %s size=%dx%d format=%d"), TextureName,
				Width, Height, static_cast<int32>(Texture->Source.GetFormat()));
			if (Texture->Source.GetFormat() != TSF_BGRA8 || !Texture->Source.GetMipData(Raw, 0)
				|| Raw.Num() != static_cast<int64>(Width) * Height * 4) return 1;
			const FString Path = FPaths::ProjectSavedDir() / TEXT("Automation/NotebookFilter") /
				(FString(TextureName) + TEXT("_Inspect.bmp"));
			if (!FFileHelper::CreateBitmap(*Path, Width, Height, reinterpret_cast<const FColor*>(Raw.GetData()))) return 1;
		}
		for (const TCHAR* AssetPath : {TEXT("/Game/UI/UI_Narration_Parchment_HQ.UI_Narration_Parchment_HQ"),
			TEXT("/Game/UI/Letter_UI/UI_Letter_Paper_Transparent.UI_Letter_Paper_Transparent")})
		{
			UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, AssetPath);
			if (!Texture) return 1;
			const int32 Width = Texture->Source.GetSizeX(), Height = Texture->Source.GetSizeY();
			TArray64<uint8> Raw;
			UE_LOG(LogTemp, Display, TEXT("NotebookUserArt: %s size=%dx%d format=%d"), AssetPath,
				Width, Height, static_cast<int32>(Texture->Source.GetFormat()));
			if (Texture->Source.GetFormat() != TSF_BGRA8 || !Texture->Source.GetMipData(Raw, 0)
				|| Raw.Num() != static_cast<int64>(Width) * Height * 4) return 1;
			const FString Path = FPaths::ProjectSavedDir() / TEXT("Automation/NotebookFilter") /
				(Texture->GetName() + TEXT("_Inspect.bmp"));
			if (!FFileHelper::CreateBitmap(*Path, Width, Height, reinterpret_cast<const FColor*>(Raw.GetData()))) return 1;
		}
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ProbeFrame")))
	{
		Blueprint->WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			const UImage* Image = Cast<UImage>(Widget);
			const UButton* Button = Cast<UButton>(Widget);
			if (!Image && !Button) return;
			const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot);
			const FSlateBrush& Brush = Image ? Image->GetBrush() : Button->GetStyle().Normal;
			UE_LOG(LogTemp, Display, TEXT("NotebookFrame probe: name=%s class=%s parent=%s resource=%s content=%s draw=%d visibility=%d pos=%s size=%s anchors=%s/%s align=%s z=%d"),
				*Widget->GetName(), *Widget->GetClass()->GetName(), *GetNameSafe(Widget->GetParent()),
				*GetNameSafe(Brush.GetResourceObject()), Button ? *GetNameSafe(Button->GetContent()) : TEXT("n/a"),
				static_cast<int32>(Brush.DrawAs),
				static_cast<int32>(Widget->GetVisibility()),
				Slot ? *Slot->GetPosition().ToString() : TEXT("no canvas slot"),
				Slot ? *Slot->GetSize().ToString() : TEXT("no canvas slot"),
				Slot ? *Slot->GetAnchors().Minimum.ToString() : TEXT("n/a"),
				Slot ? *Slot->GetAnchors().Maximum.ToString() : TEXT("n/a"),
				Slot ? *Slot->GetAlignment().ToString() : TEXT("n/a"),
				Slot ? Slot->GetZOrder() : -1);
		});
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TryUserParchmentV2")))
	{
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		if (!Frame || GetNameSafe(Frame->GetBrush().GetResourceObject())
			!= TEXT("ChatGPT_图像_2026年10月16日_08_17_06"))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: pending frame has changed; refusing V2 swap"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookUserParchmentV2_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		UTexture2D* NewArt = ImportAtlas(TEXT("T_NotebookFilter_UserParchment_20261016_v2"),
			FIntPoint(2023, 777));
		if (!NewArt) return 1;
		Blueprint->Modify();
		Frame->Modify();
		Frame->SetBrushFromTexture(NewArt, false);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: V2 save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: V2 saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ApplyUserParchmentThreeStates")))
	{
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		if (!FrameSlot || !ButtonSlot || !Cast<UTextBlock>(Pending->GetContent())
			|| GetNameSafe(Frame->GetBrush().GetResourceObject())
				!= TEXT("T_NotebookFilter_UserParchment_20261016_v2")
			|| Pending->GetStyle().Normal.DrawAs != ESlateBrushDrawType::NoDrawType
			|| FrameSlot->GetPosition() != ButtonSlot->GetPosition()
			|| FrameSlot->GetSize() != ButtonSlot->GetSize())
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: three-state target has changed"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookUserParchmentThreeStates_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		UTexture2D* Hover = ImportAtlas(TEXT("T_NotebookFilter_UserParchment_Hover_20261016"),
			FIntPoint(2172, 724));
		UTexture2D* Pressed = ImportAtlas(TEXT("T_NotebookFilter_UserParchment_Pressed_20261016"),
			FIntPoint(2172, 724));
		if (!Hover || !Pressed) return 1;
		Blueprint->Modify();
		Pending->Modify();
		auto MakeStateBrush = [ButtonSlot](UTexture2D* Texture)
		{
			FSlateBrush Brush;
			Brush.SetResourceObject(Texture);
			Brush.DrawAs = ESlateBrushDrawType::Image;
			Brush.ImageSize = ButtonSlot->GetSize();
			return Brush;
		};
		FButtonStyle Style = Pending->GetStyle();
		Style.SetHovered(MakeStateBrush(Hover));
		Style.SetPressed(MakeStateBrush(Pressed));
		Pending->SetStyle(Style);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: three-state save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: three states saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("AddSubtlePendingGradient")))
	{
		UImage* Mask = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UCanvasPanelSlot* MaskSlot = Mask ? Cast<UCanvasPanelSlot>(Mask->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		if (!MaskSlot || !ButtonSlot || MaskSlot->GetZOrder() != 3 || ButtonSlot->GetZOrder() != 10
			|| GetNameSafe(Mask->GetBrush().GetResourceObject()) != TEXT("T_NotebookFilter_PendingFill")
			|| GetNameSafe(Pending->GetStyle().Hovered.GetResourceObject())
				!= TEXT("T_NotebookFilter_UserParchment_Hover_20261016"))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: pending gradient target has changed"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPendingSubtleGradient_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify();
		Mask->Modify();
		MaskSlot->Modify();
		MaskSlot->SetZOrder(11);
		Mask->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.22f));
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: pending gradient save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: subtle pending gradient saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("UseVerticalPendingGradient")))
	{
		UImage* Mask = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		UCanvasPanelSlot* MaskSlot = Mask ? Cast<UCanvasPanelSlot>(Mask->Slot) : nullptr;
		if (!MaskSlot || MaskSlot->GetZOrder() != 11
			|| GetNameSafe(Mask->GetBrush().GetResourceObject()) != TEXT("T_NotebookFilter_PendingFill"))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: vertical gradient target has changed"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPendingVerticalGradient_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		UTexture2D* Gradient = ImportAtlas(TEXT("T_NotebookFilter_SubtleVerticalGradient"),
			FIntPoint(256, 112));
		if (!Gradient) return 1;
		Blueprint->Modify();
		Mask->Modify();
		Mask->SetBrushFromTexture(Gradient, false);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: vertical gradient save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: vertical gradient saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("FixVerticalPendingBrush")))
	{
		UImage* Mask = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		UCanvasPanelSlot* MaskSlot = Mask ? Cast<UCanvasPanelSlot>(Mask->Slot) : nullptr;
		UTexture2D* Gradient = Mask ? Cast<UTexture2D>(Mask->GetBrush().GetResourceObject()) : nullptr;
		if (!MaskSlot || !Gradient || Gradient->GetName() != TEXT("T_NotebookFilter_SubtleVerticalGradient"))
		{
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPendingGradientBrush_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify();
		Mask->Modify();
		FSlateBrush Brush;
		Brush.SetResourceObject(Gradient);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		Brush.ImageSize = MaskSlot->GetSize();
		Mask->SetBrush(Brush);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: vertical gradient brush saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("AddPendingStateCrossfade")))
	{
		UCanvasPanel* LeftPage = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(TEXT("LeftPage")));
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		const FButtonStyle Style = Pending ? Pending->GetStyle() : FButtonStyle();
		if (!LeftPage || !FrameSlot || !ButtonSlot || !Cast<UTextBlock>(Pending->GetContent())
			|| Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingHover"))
			|| Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingPressed"))
			|| GetNameSafe(Style.Hovered.GetResourceObject())
				!= TEXT("T_NotebookFilter_UserParchment_Hover_20261016")
			|| GetNameSafe(Style.Pressed.GetResourceObject())
				!= TEXT("T_NotebookFilter_UserParchment_Pressed_20261016")
			|| Style.Normal.DrawAs != ESlateBrushDrawType::NoDrawType)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: crossfade target has changed"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPendingCrossfade_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify();
		Blueprint->WidgetTree->Modify();
		Pending->Modify();
		auto AddStateImage = [&](const TCHAR* Name, const FSlateBrush& Brush, const int32 ZOrder)
		{
			UImage* Image = Blueprint->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), Name);
			Image->bIsVariable = true;
			Blueprint->OnVariableAdded(Image->GetFName());
			Image->SetBrush(Brush);
			Image->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.f));
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* Slot = LeftPage->AddChildToCanvas(Image);
			Slot->SetAnchors(FrameSlot->GetAnchors());
			Slot->SetAlignment(FrameSlot->GetAlignment());
			Slot->SetPosition(FrameSlot->GetPosition());
			Slot->SetSize(FrameSlot->GetSize());
			Slot->SetZOrder(ZOrder);
		};
		AddStateImage(TEXT("Image_CommissionPendingHover"), Style.Hovered, 4);
		AddStateImage(TEXT("Image_CommissionPendingPressed"), Style.Pressed, 5);
		FButtonStyle TransparentStyle = Style;
		TransparentStyle.SetHovered(Style.Normal);
		TransparentStyle.SetPressed(Style.Normal);
		Pending->SetStyle(TransparentStyle);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: crossfade save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: pending crossfade layers saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ExpandAllFilterCrossfades")))
	{
		UCanvasPanel* LeftPage = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(TEXT("LeftPage")));
		UImage* Header = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_15")));
		UImage* PendingNormal = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UImage* PendingHover = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingHover")));
		UImage* PendingPressed = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingPressed")));
		UImage* PendingFill = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		UButton* PendingButton = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UCanvasPanelSlot* FrameSlot = PendingNormal ? Cast<UCanvasPanelSlot>(PendingNormal->Slot) : nullptr;
		UCanvasPanelSlot* FillSlot = PendingFill ? Cast<UCanvasPanelSlot>(PendingFill->Slot) : nullptr;
		UCanvasPanelSlot* PendingSlot = PendingButton ? Cast<UCanvasPanelSlot>(PendingButton->Slot) : nullptr;
		UTexture2D* OldHeaderArt = Header ? Cast<UTexture2D>(Header->GetBrush().GetResourceObject()) : nullptr;
		const FString NewHeaderPath = FString(TextureDirectory) / TEXT("T_NotebookFilter_HeaderOrnament");
		if (!LeftPage || !FrameSlot || !FillSlot || !PendingSlot || !PendingHover || !PendingPressed
			|| !OldHeaderArt || OldHeaderArt->GetName() != TEXT("ChatGPT_图像_2026年10月15日_20_00_40")
			|| FindObject<UTexture2D>(nullptr, *(NewHeaderPath + TEXT(".T_NotebookFilter_HeaderOrnament")))
			|| GetNameSafe(PendingNormal->GetBrush().GetResourceObject())
				!= TEXT("T_NotebookFilter_UserParchment_20261016_v2")
			|| PendingButton->GetStyle().Normal.DrawAs != ESlateBrushDrawType::NoDrawType)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: three-button expansion precondition failed"));
			return 1;
		}
		const TCHAR* Suffixes[] = {TEXT("Active"), TEXT("Completed")};
		for (const TCHAR* Suffix : Suffixes)
		{
			const FString ButtonName = FString(TEXT("Button_Commission")) + Suffix;
			UButton* Button = Cast<UButton>(Blueprint->WidgetTree->FindWidget(*ButtonName));
			if (!Button || !Cast<UCanvasPanelSlot>(Button->Slot) || !Cast<UTextBlock>(Button->GetContent())
				|| GetNameSafe(Button->GetStyle().Normal.GetResourceObject())
					!= TEXT("T_NotebookFilter_SharedBlank_States_v2"))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: button changed: %s"), *ButtonName);
				return 1;
			}
			for (const TCHAR* State : {TEXT("Normal"), TEXT("Hover"), TEXT("Pressed"), TEXT("Fill")})
			{
				if (Blueprint->WidgetTree->FindWidget(*(FString(TEXT("Image_Commission")) + Suffix + State)))
				{
					UE_LOG(LogTemp, Error, TEXT("NotebookFilter: existing layer on %s"), *ButtonName);
					return 1;
				}
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookAllFilterCrossfades_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString WidgetFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		const FString HeaderFilename = FPackageName::LongPackageNameToFilename(
			OldHeaderArt->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *WidgetFilename, false) != COPY_OK
			|| IFileManager::Get().Copy(*(BackupDirectory / TEXT("HeaderOrnament_Original.uasset")), *HeaderFilename, false) != COPY_OK)
		{
			return 1;
		}
		UTexture2D* HeaderArt = DuplicateObject<UTexture2D>(OldHeaderArt,
			CreatePackage(*NewHeaderPath), TEXT("T_NotebookFilter_HeaderOrnament"));
		if (!HeaderArt) return 1;
		HeaderArt->SetFlags(RF_Public | RF_Standalone);
		HeaderArt->PostEditChange();
		if (!SaveAsset(HeaderArt)) return 1;
		Blueprint->Modify();
		Blueprint->WidgetTree->Modify();
		Header->Modify();
		FSlateBrush HeaderBrush = Header->GetBrush();
		HeaderBrush.SetResourceObject(HeaderArt);
		Header->SetBrush(HeaderBrush);
		const FVector2D FramePosition = FrameSlot->GetPosition();
		const FVector2D FrameSize = FrameSlot->GetSize();
		const FVector2D FillOffset = FillSlot->GetPosition() - FramePosition;
		auto AddLayer = [&](const FString& Name, const UImage* Template, const int32 Column,
			const bool bFill, const float Alpha)
		{
			UImage* Image = Blueprint->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), *Name);
			Image->bIsVariable = true;
			Blueprint->OnVariableAdded(Image->GetFName());
			Image->SetBrush(Template->GetBrush());
			Image->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, Alpha));
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* Slot = LeftPage->AddChildToCanvas(Image);
			Slot->SetAnchors(FrameSlot->GetAnchors());
			Slot->SetAlignment(FrameSlot->GetAlignment());
			Slot->SetPosition(FramePosition + FVector2D(FrameSize.X * Column, 0.f)
				+ (bFill ? FillOffset : FVector2D::ZeroVector));
			Slot->SetSize(bFill ? FillSlot->GetSize() : FrameSize);
			Slot->SetZOrder(CastChecked<UCanvasPanelSlot>(Template->Slot)->GetZOrder());
		};
	for (int32 Column = 1; Column < 3; ++Column)
	{
		const FString Suffix(Suffixes[Column - 1]);
		UButton* Button = CastChecked<UButton>(Blueprint->WidgetTree->FindWidget(*(FString(TEXT("Button_Commission")) + Suffix)));
		UCanvasPanelSlot* ButtonSlot = CastChecked<UCanvasPanelSlot>(Button->Slot);
		Button->Modify();
		ButtonSlot->Modify();
		ButtonSlot->SetAnchors(PendingSlot->GetAnchors());
		ButtonSlot->SetAlignment(PendingSlot->GetAlignment());
		ButtonSlot->SetPosition(FramePosition + FVector2D(FrameSize.X * Column, 0.f));
		ButtonSlot->SetSize(FrameSize);
		ButtonSlot->SetZOrder(PendingSlot->GetZOrder());
		FButtonStyle Style = Button->GetStyle();
		const FSlateBrush TransparentBrush = PendingButton->GetStyle().Normal;
		Style.SetNormal(TransparentBrush);
		Style.SetHovered(TransparentBrush);
		Style.SetPressed(TransparentBrush);
		Style.SetDisabled(TransparentBrush);
		Button->SetStyle(Style);
		AddLayer(TEXT("Image_Commission") + Suffix + TEXT("Normal"), PendingNormal, Column, false, 1.f);
		AddLayer(TEXT("Image_Commission") + Suffix + TEXT("Hover"), PendingHover, Column, false, 0.f);
		AddLayer(TEXT("Image_Commission") + Suffix + TEXT("Pressed"), PendingPressed, Column, false, 0.f);
		AddLayer(TEXT("Image_Commission") + Suffix + TEXT("Fill"), PendingFill, Column, true, 0.22f);
	}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: expansion failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: three-button expansion saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TightenFilterRow")))
	{
		const UImage* PendingFrame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		const UCanvasPanelSlot* PendingSlot = PendingFrame ? Cast<UCanvasPanelSlot>(PendingFrame->Slot) : nullptr;
		if (!PendingSlot) return 1;
		TArray<UCanvasPanelSlot*> Slots;
		for (int32 Column = 1; Column < 3; ++Column)
		{
			const FString Suffix = Column == 1 ? TEXT("Active") : TEXT("Completed");
			for (const FString& Name : {
				FString(TEXT("Button_Commission")) + Suffix,
				FString(TEXT("Image_Commission")) + Suffix + TEXT("Normal"),
				FString(TEXT("Image_Commission")) + Suffix + TEXT("Hover"),
				FString(TEXT("Image_Commission")) + Suffix + TEXT("Pressed"),
				FString(TEXT("Image_Commission")) + Suffix + TEXT("Fill")})
			{
				UWidget* Widget = Blueprint->WidgetTree->FindWidget(*Name);
				UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
				const float ExpectedX = PendingSlot->GetPosition().X
					+ PendingSlot->GetSize().X * Column
					+ (Name.EndsWith(TEXT("Fill")) ? 7.f : 0.f);
				if (!Slot || !FMath::IsNearlyEqual(Slot->GetPosition().X, ExpectedX, 0.01f))
				{
					UE_LOG(LogTemp, Error, TEXT("NotebookFilter: row placement changed: %s"), *Name);
					return 1;
				}
				Slots.Add(Slot);
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookTightFilterRow_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify();
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			UCanvasPanelSlot* Slot = Slots[Index];
			Slot->Modify();
			const int32 Column = Index / 5 + 1;
			Slot->SetPosition(Slot->GetPosition() - FVector2D(14.f * Column, 0.f));
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: row save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: row tightened by 14/28 px; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("CenterSizedFilterRow")))
	{
		const TCHAR* Suffixes[] = {TEXT("Pending"), TEXT("Active"), TEXT("Completed")};
		const FVector2D NewFrameSize(184.f, 78.f);
		const FVector2D NewFillInset(6.f, 7.f);
		TArray<UCanvasPanelSlot*> FrameSlots;
		TArray<UCanvasPanelSlot*> FillSlots;
		TArray<UCanvasPanelSlot*> OtherSlots;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			const FString Suffix(Suffixes[Index]);
			const FString NormalName = Index == 0 ? TEXT("Image_27")
				: FString(TEXT("Image_Commission")) + Suffix + TEXT("Normal");
			UWidget* Normal = Blueprint->WidgetTree->FindWidget(*NormalName);
			UCanvasPanelSlot* FrameSlot = Normal ? Cast<UCanvasPanelSlot>(Normal->Slot) : nullptr;
			UWidget* Fill = Blueprint->WidgetTree->FindWidget(
				*(FString(TEXT("Image_Commission")) + Suffix + TEXT("Fill")));
			UCanvasPanelSlot* FillSlot = Fill ? Cast<UCanvasPanelSlot>(Fill->Slot) : nullptr;
			if (!FrameSlot || !FillSlot
				|| !FrameSlot->GetSize().Equals(FVector2D(201.21f, 86.454f), 0.05f)
				|| !FillSlot->GetPosition().Equals(FrameSlot->GetPosition() + FVector2D(7.f, 8.f), 0.05f))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: unexpected frame geometry: %s"), *Suffix);
				return 1;
			}
			FrameSlots.Add(FrameSlot);
			FillSlots.Add(FillSlot);
			for (const FString& Name : {
				FString(TEXT("Button_Commission")) + Suffix,
				FString(TEXT("Image_Commission")) + Suffix + TEXT("Hover"),
				FString(TEXT("Image_Commission")) + Suffix + TEXT("Pressed")})
			{
				UWidget* Widget = Blueprint->WidgetTree->FindWidget(*Name);
				UCanvasPanelSlot* Slot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr;
				if (!Slot || !Slot->GetPosition().Equals(FrameSlot->GetPosition(), 0.05f)
					|| !Slot->GetSize().Equals(FrameSlot->GetSize(), 0.05f))
				{
					UE_LOG(LogTemp, Error, TEXT("NotebookFilter: unexpected layer geometry: %s"), *Name);
					return 1;
				}
				OtherSlots.Add(Slot);
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookCenteredFilterRow_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify();
		for (int32 Index = 0; Index < 3; ++Index)
		{
			UCanvasPanelSlot* FrameSlot = FrameSlots[Index];
			const FVector2D OldCenter = FrameSlot->GetPosition() + FrameSlot->GetSize() * 0.5f;
			const FVector2D NewPosition = OldCenter - NewFrameSize * 0.5f;
			FrameSlot->Modify();
			FrameSlot->SetPosition(NewPosition);
			FrameSlot->SetSize(NewFrameSize);
			for (int32 Layer = 0; Layer < 3; ++Layer)
			{
				UCanvasPanelSlot* Slot = OtherSlots[Index * 3 + Layer];
				Slot->Modify();
				Slot->SetPosition(NewPosition);
				Slot->SetSize(NewFrameSize);
			}
			UCanvasPanelSlot* FillSlot = FillSlots[Index];
			FillSlot->Modify();
			FillSlot->SetPosition(NewPosition + NewFillInset);
			FillSlot->SetSize(NewFrameSize - NewFillInset * 2.f);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: resize failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: three frames centered at 184x78; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TuneUserParchmentTexture")))
	{
		UTexture2D* UserArt = LoadObject<UTexture2D>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/ChatGPT_图像_2026年10月16日_08_17_06.ChatGPT_图像_2026年10月16日_08_17_06"));
		if (!UserArt || UserArt->GetImportedSize() != FIntPoint(2022, 778)) return 1;
		const FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() /
			TEXT("UI/Inventory_UI/QuestPage/FilterButtons/SourcePNG/T_NotebookFilter_UserParchment_20261016.png"));
		if (!IFileManager::Get().FileExists(*Source)) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookUserParchmentTexture_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			UserArt->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("UserParchment.uasset")), *Filename, false) != COPY_OK) return 1;
		UserArt->Modify();
		UserArt->LODGroup = TEXTUREGROUP_UI;
		UserArt->CompressionSettings = TC_EditorIcon;
		UserArt->MipGenSettings = TMGS_NoMipmaps;
		UserArt->SRGB = true;
		FReimportManager::Instance()->UpdateReimportPaths(UserArt, {Source});
		UserArt->PostEditChange();
		if (!SaveAsset(UserArt)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: user parchment texture configured for UI; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("UseUserParchmentMaskForPending")))
	{
		UCanvasPanel* LeftPage = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(TEXT("LeftPage")));
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UImage* Mask = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanelSlot* MaskSlot = Mask ? Cast<UCanvasPanelSlot>(Mask->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		UTextBlock* Label = Pending ? Cast<UTextBlock>(Pending->GetContent()) : nullptr;
		if (!Label)
		{
			Label = Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionPending")));
		}
		UTexture2D* UserArt = LoadObject<UTexture2D>(nullptr,
			TEXT("/Game/BluePrints/Widget/Menu/ChatGPT_图像_2026年10月16日_08_17_06.ChatGPT_图像_2026年10月16日_08_17_06"));
		UTexture2D* MaskTexture = ImportAtlas(TEXT("T_NotebookFilter_PendingFill"), FIntPoint(256, 112));
		if (!LeftPage || !FrameSlot || !MaskSlot || !ButtonSlot || !Label || !UserArt || !MaskTexture
			|| UserArt->GetImportedSize() != FIntPoint(2022, 778)
			|| GetNameSafe(Frame->GetBrush().GetResourceObject())
				!= TEXT("ChatGPT_图像_2026年10月15日_19_56_54"))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: new pending art or existing layout unavailable"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookUserParchmentMask_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify(); Blueprint->WidgetTree->Modify();
		Frame->Modify(); Mask->Modify(); Pending->Modify(); Label->Modify();
		FrameSlot->Modify(); MaskSlot->Modify(); ButtonSlot->Modify();
		if (Label->GetParent() != Pending)
		{
			Label->RemoveFromParent();
			Pending->AddChild(Label);
		}
		Frame->SetBrushFromTexture(UserArt, false);
		Frame->SetColorAndOpacity(FLinearColor::White);
		Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
		FrameSlot->SetZOrder(2);
		Mask->SetBrushFromTexture(MaskTexture, false);
		Mask->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.18f));
		Mask->SetVisibility(ESlateVisibility::HitTestInvisible);
		MaskSlot->SetAnchors(FrameSlot->GetAnchors());
		MaskSlot->SetAlignment(FrameSlot->GetAlignment());
		MaskSlot->SetPosition(FrameSlot->GetPosition() + FVector2D(7.f, 8.f));
		MaskSlot->SetSize(FrameSlot->GetSize() - FVector2D(14.f, 16.f));
		MaskSlot->SetZOrder(3);
		ButtonSlot->SetAnchors(FrameSlot->GetAnchors());
		ButtonSlot->SetAlignment(FrameSlot->GetAlignment());
		ButtonSlot->SetPosition(FrameSlot->GetPosition());
		ButtonSlot->SetSize(FrameSlot->GetSize());
		ButtonSlot->SetZOrder(10);
		FSlateBrush TransparentBrush;
		TransparentBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
		TransparentBrush.ImageSize = FrameSlot->GetSize();
		FButtonStyle Style = Pending->GetStyle();
		Style.SetNormal(TransparentBrush).SetHovered(TransparentBrush).SetPressed(TransparentBrush);
		Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
		Pending->SetStyle(Style);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: new pending art save failed; backup=%s"), *BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: new pending art and mask saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TrySingleFrame")))
	{
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UTextBlock* PendingLabel = Pending ? Cast<UTextBlock>(Pending->GetContent()) : nullptr;
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		if (!FrameSlot || !ButtonSlot || !PendingLabel
			|| !Frame->GetBrush().GetResourceObject()
			|| Frame->GetBrush().GetResourceObject()->GetName()
				!= TEXT("ChatGPT_图像_2026年10月14日_16_46_13"))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: expected user frame and pending button missing"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookSingleFrameTrial_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: backup failed"));
			return 1;
		}
		Blueprint->Modify();
		Pending->Modify();
		PendingLabel->Modify();
		ButtonSlot->Modify();
		ButtonSlot->SetAnchors(FrameSlot->GetAnchors());
		ButtonSlot->SetAlignment(FrameSlot->GetAlignment());
		ButtonSlot->SetPosition(FrameSlot->GetPosition());
		ButtonSlot->SetSize(FrameSlot->GetSize());
		ButtonSlot->SetZOrder(FMath::Max(10, FrameSlot->GetZOrder() + 1));
		FSlateBrush TransparentBrush;
		TransparentBrush.DrawAs = ESlateBrushDrawType::NoDrawType;
		TransparentBrush.ImageSize = FrameSlot->GetSize();
		FButtonStyle Style = Pending->GetStyle();
		Style.SetNormal(TransparentBrush);
		Style.SetHovered(TransparentBrush);
		Style.SetPressed(TransparentBrush);
		Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
		Pending->SetStyle(Style);
		PendingLabel->SetColorAndOpacity(FSlateColor(FLinearColor(0.046f, 0.012f, 0.003f, 1.f)));
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: Widget save failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: single-frame trial saved; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ReimportPaperBevel")))
	{
		UTexture2D* Atlas = LoadObject<UTexture2D>(nullptr,
			TEXT("/Game/UI/Inventory_UI/QuestPage/FilterButtons/T_NotebookFilter_PaperBevel.T_NotebookFilter_PaperBevel"));
		if (!Atlas) return 1;
		const FString Source = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() /
			TEXT("UI/Inventory_UI/QuestPage/FilterButtons/SourcePNG/T_NotebookFilter_PaperBevel.png"));
		FReimportManager::Instance()->UpdateReimportPaths(Atlas, {Source});
		if (!FReimportManager::Instance()->Reimport(Atlas, false, false) || !SaveAsset(Atlas)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: paper bevel texture reimported"));
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TryPaperBevel")))
	{
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UImage* Fill = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		if (!Pending || !Fill) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPaperBevel_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		UTexture2D* Atlas = ImportAtlas(TEXT("T_NotebookFilter_PaperBevel"), FIntPoint(1536, 224));
		if (!Atlas) return 1;
		Blueprint->Modify(); Pending->Modify(); Fill->Modify();
		FButtonStyle Style = Pending->GetStyle();
		FSlateBrush Brushes[3];
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Brushes[Index].SetResourceObject(Atlas);
			Brushes[Index].DrawAs = ESlateBrushDrawType::Image;
			Brushes[Index].ImageSize = FVector2D(188.889f, 81.321f);
			Brushes[Index].TintColor = FSlateColor(FLinearColor::White);
			Brushes[Index].SetUVRegion(FBox2f(FVector2f(Index / 3.f, 0.f), FVector2f((Index + 1) / 3.f, 1.f)));
		}
		Style.Normal = Brushes[0]; Style.Hovered = Brushes[1]; Style.Pressed = Brushes[2];
		Pending->SetStyle(Style);
		Fill->SetVisibility(ESlateVisibility::Collapsed);
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: paper bevel saved; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("UseExistingPaperForPending")))
	{
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UImage* Fill = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanelSlot* FillSlot = Fill ? Cast<UCanvasPanelSlot>(Fill->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		UTextBlock* Label = Pending ? Cast<UTextBlock>(Pending->GetContent()) : nullptr;
		if (!FrameSlot || !FillSlot || !ButtonSlot || !Label
			|| GetNameSafe(Frame->GetBrush().GetResourceObject())
				!= TEXT("ChatGPT_图像_2026年10月15日_19_56_54")) return 1;
		UTexture2D* Paper = ImportAtlas(TEXT("T_NotebookFilter_PaperTexture"), FIntPoint(1122, 1402));
		if (!Paper) return 1;
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPendingTexturedPaper_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString Filename = FPackageName::LongPackageNameToFilename(NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *Filename, false) != COPY_OK) return 1;
		Blueprint->Modify(); Frame->Modify(); Fill->Modify(); Pending->Modify(); Label->Modify();
		FrameSlot->Modify(); FillSlot->Modify(); ButtonSlot->Modify();
		FSlateBrush PaperBrush;
		PaperBrush.SetResourceObject(Paper);
		PaperBrush.DrawAs = ESlateBrushDrawType::Image;
		PaperBrush.ImageSize = FrameSlot->GetSize() - FVector2D(12.f, 18.f);
		PaperBrush.SetUVRegion(FBox2f(FVector2f(410.f / 1122.f, 600.f / 1402.f),
			FVector2f(710.f / 1122.f, 710.f / 1402.f)));
		Fill->SetBrush(PaperBrush);
		Fill->SetColorAndOpacity(FLinearColor(1.12f, 1.23f, 1.45f, 1.f));
		Fill->SetVisibility(ESlateVisibility::HitTestInvisible);
		FillSlot->SetAnchors(FrameSlot->GetAnchors());
		FillSlot->SetAlignment(FrameSlot->GetAlignment());
		FillSlot->SetPosition(FrameSlot->GetPosition() + FVector2D(6.f, 9.f));
		FillSlot->SetSize(FrameSlot->GetSize() - FVector2D(12.f, 18.f));
		FillSlot->SetZOrder(1);
		FrameSlot->SetZOrder(2);
		ButtonSlot->SetAnchors(FrameSlot->GetAnchors());
		ButtonSlot->SetAlignment(FrameSlot->GetAlignment());
		ButtonSlot->SetPosition(FrameSlot->GetPosition());
		ButtonSlot->SetSize(FrameSlot->GetSize());
		ButtonSlot->SetZOrder(10);
		FButtonStyle Style = Pending->GetStyle();
		Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
		Pending->SetStyle(Style);
		FSlateFontInfo Font = Label->GetFont(); Font.Size = 24; Label->SetFont(Font);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint)) return 1;
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: existing textured paper applied; backup=%s"), *BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TryPendingFill")))
	{
		UCanvasPanel* LeftPage = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(TEXT("LeftPage")));
		UImage* Frame = Cast<UImage>(Blueprint->WidgetTree->FindWidget(TEXT("Image_27")));
		UButton* Pending = Cast<UButton>(Blueprint->WidgetTree->FindWidget(TEXT("Button_CommissionPending")));
		UTextBlock* PendingLabel = Pending ? Cast<UTextBlock>(Pending->GetContent()) : nullptr;
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanelSlot* ButtonSlot = Pending ? Cast<UCanvasPanelSlot>(Pending->Slot) : nullptr;
		if (!LeftPage || !FrameSlot || !ButtonSlot || !PendingLabel
			|| Blueprint->WidgetTree->FindWidget(TEXT("Image_CommissionPendingFill"))
			|| Frame->GetBrush().GetResourceObject() == nullptr
			|| Frame->GetBrush().GetResourceObject()->GetName()
				!= TEXT("ChatGPT_图像_2026年10月14日_16_46_13")
			|| Pending->GetStyle().Normal.DrawAs != ESlateBrushDrawType::NoDrawType)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: single-frame trial or fill target not ready"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookPendingFillTrial_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: fill trial backup failed"));
			return 1;
		}
		UTexture2D* FillTexture = ImportAtlas(TEXT("T_NotebookFilter_PendingFill"), FIntPoint(256, 112));
		if (!FillTexture)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: fill texture import failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		Blueprint->Modify();
		Blueprint->WidgetTree->Modify();
		Frame->Modify();
		FrameSlot->Modify();
		PendingLabel->Modify();
		UImage* Fill = Blueprint->WidgetTree->ConstructWidget<UImage>(
			UImage::StaticClass(), TEXT("Image_CommissionPendingFill"));
		Fill->bIsVariable = true;
		Blueprint->OnVariableAdded(Fill->GetFName());
		Fill->SetBrushFromTexture(FillTexture, false);
		Fill->SetColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.28f));
		Fill->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* FillSlot = LeftPage->AddChildToCanvas(Fill);
		FillSlot->SetAnchors(FrameSlot->GetAnchors());
		FillSlot->SetAlignment(FrameSlot->GetAlignment());
		FillSlot->SetPosition(FrameSlot->GetPosition() + FVector2D(7.f, 8.f));
		FillSlot->SetSize(FrameSlot->GetSize() - FVector2D(14.f, 16.f));
		FillSlot->SetZOrder(1);
		FrameSlot->SetZOrder(2);
		Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
		FSlateFontInfo Font = PendingLabel->GetFont();
		Font.Size = 19;
		PendingLabel->SetFont(Font);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFrame: fill trial Widget save failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFrame: pending fill trial saved; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	for (const TCHAR* Name : {TEXT("QuestPage"), TEXT("LeftPage"), TEXT("Text_Title_CurrentQuest"), TEXT("ScrollBox_QuestList")})
	{
		UWidget* Widget = Blueprint->WidgetTree->FindWidget(Name);
		if (!Widget)
		{
			UE_LOG(LogTemp, Warning, TEXT("NotebookFilter probe: %s missing"), Name);
			continue;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter probe: %s class=%s parent=%s slot=%s"),
			Name, *Widget->GetClass()->GetName(), *GetNameSafe(Widget->GetParent()), *GetNameSafe(Widget->Slot));
		if (const UCanvasPanelSlot* Slot = Cast<UCanvasPanelSlot>(Widget->Slot))
		{
			UE_LOG(LogTemp, Display, TEXT("NotebookFilter probe: %s pos=%s size=%s anchors=%s/%s align=%s"),
				Name, *Slot->GetPosition().ToString(), *Slot->GetSize().ToString(),
				*Slot->GetAnchors().Minimum.ToString(), *Slot->GetAnchors().Maximum.ToString(),
				*Slot->GetAlignment().ToString());
		}
	}
	if (FParse::Param(*Params, TEXT("ProbeTypography")))
	{
		Blueprint->WidgetTree->ForEachWidget([](UWidget* Widget)
		{
			if (const UTextBlock* Label = Cast<UTextBlock>(Widget))
			{
				const FSlateFontInfo Font = Label->GetFont();
				UE_LOG(LogTemp, Display, TEXT("NotebookFilter font: %s text=%s font=%s size=%g typeface=%s color=%s"),
					*Widget->GetName(), *Label->GetText().ToString(), *GetNameSafe(Font.FontObject),
					Font.Size, *Font.TypefaceFontName.ToString(),
					*Label->GetColorAndOpacity().GetSpecifiedColor().ToString());
			}
		});
		return 0;
	}
	if (FParse::Param(*Params, TEXT("UseSharedBlankV2")))
	{
		const TCHAR* ButtonNames[] = {
			TEXT("Button_CommissionPending"), TEXT("Button_CommissionActive"),
			TEXT("Button_CommissionCompleted")
		};
		UButton* Buttons[3] = {};
		UObject* PreviousAtlas = nullptr;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Buttons[Index] = Cast<UButton>(Blueprint->WidgetTree->FindWidget(ButtonNames[Index]));
			if (!Buttons[Index] || !Cast<UTextBlock>(Buttons[Index]->GetContent()))
			{
				return 1;
			}
			if (Index == 0)
			{
				PreviousAtlas = Buttons[Index]->GetStyle().Normal.GetResourceObject();
			}
			else if (Buttons[Index]->GetStyle().Normal.GetResourceObject() != PreviousAtlas)
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: buttons do not share the prior atlas"));
				return 1;
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookFilterSharedV2_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK)
		{
			return 1;
		}
		UTexture2D* NewAtlas = ImportAtlas(TEXT("T_NotebookFilter_SharedBlank_States_v2"),
			FIntPoint(2171, 724));
		if (!NewAtlas)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: v2 import failed"));
			return 1;
		}
		const FIntRect Crops[3] = {
			FIntRect(49, 231, 720, 493),
			FIntRect(758, 231, 1417, 493),
			FIntRect(1458, 231, 2123, 493)
		};
		Blueprint->Modify();
		for (UButton* Button : Buttons)
		{
			Button->Modify();
			FButtonStyle Style = Button->GetStyle();
			Style.SetNormal(MakeSharedBrush(NewAtlas, Crops[0]));
			Style.SetHovered(MakeSharedBrush(NewAtlas, Crops[1]));
			Style.SetPressed(MakeSharedBrush(NewAtlas, Crops[2]));
			Button->SetStyle(Style);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: v2 Widget save failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: SHARED V2 SAVED; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ReplaceSharedBlank")))
	{
		const FString TextureName(TEXT("T_NotebookFilter_SharedBlank_States"));
		const FString TexturePackage = FString(TextureDirectory) / TextureName;
		UTexture2D* SharedAtlas = LoadObject<UTexture2D>(nullptr,
			*(TexturePackage + TEXT(".") + TextureName));
		const TCHAR* ButtonNames[] = {
			TEXT("Button_CommissionPending"), TEXT("Button_CommissionActive"),
			TEXT("Button_CommissionCompleted")
		};
		UButton* Buttons[3] = {};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Buttons[Index] = Cast<UButton>(Blueprint->WidgetTree->FindWidget(ButtonNames[Index]));
			if (!SharedAtlas || !Buttons[Index]
				|| Buttons[Index]->GetStyle().Normal.GetResourceObject() != SharedAtlas
				|| !Cast<UTextBlock>(Buttons[Index]->GetContent()))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: shared replacement target not ready: %s"),
					ButtonNames[Index]);
				return 1;
			}
		}
		const FString Source = FPaths::ProjectContentDir() /
			TEXT("UI/Inventory_UI/QuestPage/FilterButtons/SourcePNG/T_NotebookFilter_SharedBlank_States.png");
		if (!IFileManager::Get().FileExists(*Source))
		{
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookFilterSharedSwap_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		const FString TextureFilename = FPackageName::LongPackageNameToFilename(
			TexturePackage, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK
			|| IFileManager::Get().Copy(*(BackupDirectory / TEXT("T_NotebookFilter_SharedBlank_States.uasset")),
				*TextureFilename, false) != COPY_OK)
		{
			return 1;
		}
		FReimportManager::Instance()->UpdateReimportPaths(SharedAtlas, {Source});
		if (!FReimportManager::Instance()->Reimport(SharedAtlas, false, false,
			Source, nullptr, INDEX_NONE, false, true)
			|| SharedAtlas->GetImportedSize() != FIntPoint(2171, 724)
			|| !SaveAsset(SharedAtlas))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: shared replacement reimport failed"));
			return 1;
		}
		const FIntRect Crops[3] = {
			FIntRect(49, 231, 720, 493),
			FIntRect(758, 231, 1417, 493),
			FIntRect(1458, 231, 2123, 493)
		};
		Blueprint->Modify();
		for (UButton* Button : Buttons)
		{
			Button->Modify();
			FButtonStyle Style = Button->GetStyle();
			Style.SetNormal(MakeSharedBrush(SharedAtlas, Crops[0]));
			Style.SetHovered(MakeSharedBrush(SharedAtlas, Crops[1]));
			Style.SetPressed(MakeSharedBrush(SharedAtlas, Crops[2]));
			Button->SetStyle(Style);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: shared replacement Widget save failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: SHARED BLANK REPLACED; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("TuneSharedTypography")))
	{
		UTextBlock* Labels[3] = {
			Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionPending"))),
			Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionActive"))),
			Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(TEXT("Text_CommissionCompleted")))
		};
		if (!Labels[0] || !Labels[1] || !Labels[2])
		{
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookFilterTypography_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK)
		{
			return 1;
		}
		Blueprint->Modify();
		for (UTextBlock* Label : Labels)
		{
			Label->Modify();
			Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.046f, 0.012f, 0.003f, 1.f)));
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: TYPOGRAPHY SAVED; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("UseSharedBlank")))
	{
		const TCHAR* ButtonNames[] = {
			TEXT("Button_CommissionPending"), TEXT("Button_CommissionActive"),
			TEXT("Button_CommissionCompleted")
		};
		const TCHAR* LabelNames[] = {
			TEXT("Text_CommissionPending"), TEXT("Text_CommissionActive"),
			TEXT("Text_CommissionCompleted")
		};
		const TCHAR* Captions[] = {TEXT("待处理"), TEXT("进行中"), TEXT("已完成")};
		UButton* Buttons[3] = {};
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Buttons[Index] = Cast<UButton>(Blueprint->WidgetTree->FindWidget(ButtonNames[Index]));
			if (!Buttons[Index] || Buttons[Index]->GetContent()
				|| Blueprint->WidgetTree->FindWidget(LabelNames[Index]))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: shared blank target not ready: %s"),
					ButtonNames[Index]);
				return 1;
			}
		}
		const UTextBlock* Title = Cast<UTextBlock>(Blueprint->WidgetTree->FindWidget(
			TEXT("Text_Title_CurrentQuest")));
		if (!Title || !Title->GetFont().FontObject)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: notebook title font unavailable"));
			return 1;
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookFilterSharedBlank_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK)
		{
			return 1;
		}
		UTexture2D* SharedAtlas = ImportAtlas(TEXT("T_NotebookFilter_SharedBlank_States"));
		if (!SharedAtlas)
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: shared blank atlas import failed"));
			return 1;
		}
		const int32 CropLeft[3] = {49, 30, 7};
		const int32 CropRight[3] = {720, 696, 678};
		Blueprint->Modify();
		Blueprint->WidgetTree->Modify();
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Buttons[Index]->Modify();
			FButtonStyle Style = Buttons[Index]->GetStyle();
			Style.SetNormal(MakeBrush(SharedAtlas, 0, CropLeft[0], CropRight[0], 226, 494));
			Style.SetHovered(MakeBrush(SharedAtlas, 1, CropLeft[1], CropRight[1], 226, 494));
			Style.SetPressed(MakeBrush(SharedAtlas, 2, CropLeft[2], CropRight[2], 226, 494));
			Buttons[Index]->SetStyle(Style);
			UTextBlock* Label = Blueprint->WidgetTree->ConstructWidget<UTextBlock>(
				UTextBlock::StaticClass(), LabelNames[Index]);
			Label->bIsVariable = true;
			Blueprint->OnVariableAdded(Label->GetFName());
			Label->SetText(FText::FromString(Captions[Index]));
			Label->SetFont(Title->GetFont());
			Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.046f, 0.012f, 0.003f, 1.f)));
			Label->SetJustification(ETextJustify::Center);
			Label->SetVisibility(ESlateVisibility::HitTestInvisible);
			UButtonSlot* Slot = Cast<UButtonSlot>(Buttons[Index]->AddChild(Label));
			if (!Slot)
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: cannot place shared blank label"));
				return 1;
			}
			Slot->SetHorizontalAlignment(HAlign_Center);
			Slot->SetVerticalAlignment(VAlign_Center);
			Slot->SetPadding(FMargin(0.f));
		}
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: shared blank Widget save failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: SHARED BLANK SAVED; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	if (FParse::Param(*Params, TEXT("ReplaceActiveCompleted")))
	{
		const TCHAR* TextureNames[] = {
			TEXT("T_NotebookFilter_Active_States"),
			TEXT("T_NotebookFilter_Completed_States")
		};
		const TCHAR* ButtonNames[] = {
			TEXT("Button_CommissionActive"),
			TEXT("Button_CommissionCompleted")
		};
		UTexture2D* Textures[2] = {};
		UButton* Buttons[2] = {};
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FString ObjectPath = FString(TextureDirectory) / TextureNames[Index]
				+ TEXT(".") + TextureNames[Index];
			Textures[Index] = LoadObject<UTexture2D>(nullptr, *ObjectPath);
			Buttons[Index] = Cast<UButton>(Blueprint->WidgetTree->FindWidget(ButtonNames[Index]));
			if (!Textures[Index] || !Buttons[Index]
				|| Buttons[Index]->GetStyle().Normal.GetResourceObject() != Textures[Index])
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: replacement target/reference missing: %s"),
					TextureNames[Index]);
				return 1;
			}
		}
		const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
			(TEXT("NotebookFilterArtSwap_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
		IFileManager::Get().MakeDirectory(*BackupDirectory, true);
		const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
			NotebookPath, FPackageName::GetAssetPackageExtension());
		if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")),
			*NotebookFilename, false) != COPY_OK)
		{
			return 1;
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			const FString TexturePackage = FString(TextureDirectory) / TextureNames[Index];
			const FString TextureFilename = FPackageName::LongPackageNameToFilename(
				TexturePackage, FPackageName::GetAssetPackageExtension());
			if (IFileManager::Get().Copy(*(BackupDirectory / (FString(TextureNames[Index]) + TEXT(".uasset"))),
				*TextureFilename, false) != COPY_OK)
			{
				return 1;
			}
			const FString Source = FPaths::ProjectContentDir() /
				TEXT("UI/Inventory_UI/QuestPage/FilterButtons/SourcePNG") /
				(FString(TextureNames[Index]) + TEXT(".png"));
			if (!IFileManager::Get().FileExists(*Source))
			{
				return 1;
			}
			FReimportManager::Instance()->UpdateReimportPaths(Textures[Index], {Source});
			if (!FReimportManager::Instance()->Reimport(Textures[Index], false, false,
				Source, nullptr, INDEX_NONE, false, true)
				|| Textures[Index]->GetImportedSize() != FIntPoint(1672, 941)
				|| !SaveAsset(Textures[Index]))
			{
				UE_LOG(LogTemp, Error, TEXT("NotebookFilter: reimport failed: %s"), TextureNames[Index]);
				return 1;
			}
		}
		const FIntRect Crops[2][3] = {
			{FIntRect(40, 360, 553, 562), FIntRect(583, 360, 1091, 562), FIntRect(1122, 360, 1634, 562)},
			{FIntRect(39, 360, 552, 562), FIntRect(584, 360, 1091, 562), FIntRect(1122, 360, 1632, 562)}
		};
		Blueprint->Modify();
		for (int32 Index = 0; Index < 2; ++Index)
		{
			Buttons[Index]->Modify();
			FButtonStyle Style = Buttons[Index]->GetStyle();
			Style.SetNormal(MakeReplacementBrush(Textures[Index], Crops[Index][0]));
			Style.SetHovered(MakeReplacementBrush(Textures[Index], Crops[Index][1]));
			Style.SetPressed(MakeReplacementBrush(Textures[Index], Crops[Index][2]));
			Buttons[Index]->SetStyle(Style);
		}
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		FKismetEditorUtilities::CompileBlueprint(Blueprint);
		if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: replacement Widget save failed; backup=%s"),
				*BackupDirectory);
			return 1;
		}
		UE_LOG(LogTemp, Display, TEXT("NotebookFilter: REPLACED Active and Completed atlases; backup=%s"),
			*BackupDirectory);
		return 0;
	}
	if (!FParse::Param(*Params, TEXT("Apply")))
	{
		return 0;
	}
	UCanvasPanel* LeftPage = Cast<UCanvasPanel>(Blueprint->WidgetTree->FindWidget(TEXT("LeftPage")));
	if (!LeftPage || !Blueprint->WidgetTree->FindWidget(TEXT("ScrollBox_QuestList"))
		|| !Blueprint->WidgetTree->FindWidget(TEXT("Text_Title_CurrentQuest")))
	{
		UE_LOG(LogTemp, Error, TEXT("NotebookFilter: expected left page hierarchy missing"));
		return 1;
	}
	for (const TCHAR* Name : {TEXT("Button_CommissionPending"), TEXT("Button_CommissionActive"), TEXT("Button_CommissionCompleted")})
	{
		if (Blueprint->WidgetTree->FindWidget(Name))
		{
			UE_LOG(LogTemp, Error, TEXT("NotebookFilter: %s already exists; refusing overwrite"), Name);
			return 1;
		}
	}
	const FString NotebookFilename = FPackageName::LongPackageNameToFilename(
		NotebookPath, FPackageName::GetAssetPackageExtension());
	const FString BackupDirectory = FPaths::ProjectSavedDir() / TEXT("CodexBackups") /
		(TEXT("NotebookFilterButtons_") + FDateTime::Now().ToString(TEXT("%Y%m%d_%H%M%S")));
	IFileManager::Get().MakeDirectory(*BackupDirectory, true);
	if (IFileManager::Get().Copy(*(BackupDirectory / TEXT("WBP_PlayerNotebook.uasset")), *NotebookFilename, false) != COPY_OK)
	{
		UE_LOG(LogTemp, Error, TEXT("NotebookFilter: could not back up current notebook asset"));
		return 1;
	}
	UTexture2D* Atlases[] = {
		ImportAtlas(TEXT("T_NotebookFilter_Pending_States")),
		ImportAtlas(TEXT("T_NotebookFilter_Active_States")),
		ImportAtlas(TEXT("T_NotebookFilter_Completed_States"))
	};
	if (!Atlases[0] || !Atlases[1] || !Atlases[2])
	{
		UE_LOG(LogTemp, Error, TEXT("NotebookFilter: one or more atlases failed to import"));
		return 1;
	}
	Blueprint->Modify();
	Blueprint->WidgetTree->Modify();
	const TCHAR* Names[] = {TEXT("Button_CommissionPending"), TEXT("Button_CommissionActive"),
		TEXT("Button_CommissionCompleted")};
	const int32 CropLeft[3][3] = {{48, 29, 5}, {43, 24, 0}, {40, 21, 0}};
	const int32 CropRight[3][3] = {{722, 699, 678}, {723, 701, 684}, {724, 705, 685}};
	const int32 CropTop[3] = {222, 217, 211};
	const int32 CropBottom[3] = {501, 504, 509};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		UButton* Button = Blueprint->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), Names[Index]);
		Button->bIsVariable = true;
		Blueprint->OnVariableAdded(Button->GetFName());
		UCanvasPanelSlot* Slot = LeftPage->AddChildToCanvas(Button);
		Slot->SetAnchors(FAnchors(0.5f, 0.5f));
		Slot->SetAlignment(FVector2D::ZeroVector);
		Slot->SetPosition(FVector2D(-292.f + Index * 202.f, -363.f));
		Slot->SetSize(FVector2D(180.f, 70.f));
		Slot->SetZOrder(10);
		FButtonStyle Style = Button->GetStyle();
		Style.SetNormal(MakeBrush(Atlases[Index], 0, CropLeft[Index][0], CropRight[Index][0],
			CropTop[Index], CropBottom[Index]));
		Style.SetHovered(MakeBrush(Atlases[Index], 1, CropLeft[Index][1], CropRight[Index][1],
			CropTop[Index], CropBottom[Index]));
		Style.SetPressed(MakeBrush(Atlases[Index], 2, CropLeft[Index][2], CropRight[Index][2],
			CropTop[Index], CropBottom[Index]));
		Style.SetNormalPadding(FMargin(0.f)).SetPressedPadding(FMargin(0.f));
		Button->SetStyle(Style);
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	if (Blueprint->Status == BS_Error || !SaveAsset(Blueprint))
	{
		UE_LOG(LogTemp, Error, TEXT("NotebookFilter: compile/save failed; backup=%s"), *BackupDirectory);
		return 1;
	}
	UE_LOG(LogTemp, Display, TEXT("NotebookFilter: SAVED buttons and three atlases; backup=%s"), *BackupDirectory);
	return 0;
}

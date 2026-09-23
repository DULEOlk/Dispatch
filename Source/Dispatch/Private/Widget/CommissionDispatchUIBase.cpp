#include "Widget/CommissionDispatchUIBase.h"
#include "Components/Image.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetTree.h"
#include "Commission/CommissionDefinition.h"
#include "NPC/NPCDefinition.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"

UCommissionDispatchUIBase::UCommissionDispatchUIBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PreparationPageClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(
		TEXT("/Game/BluePrints/Widget/Menu/Quest/NewWidgetBlueprint.NewWidgetBlueprint_C")));
}

bool UCommissionDispatchUIBase::InitializeFromDefinitions(const UCommissionDefinition* Commission, const UNPCDefinition* NPC)
{
	if (!IsValid(Commission) || !IsValid(NPC)) return false;
	const FCommissionPresentation CommissionPresentation = Commission->GetResolvedPresentation();
	FCommissionDispatchPresentation Data;
	Data.CommissionTitle = CommissionPresentation.Title;
	Data.CommissionDescription = CommissionPresentation.Description.IsEmpty()
		? CommissionPresentation.Summary : CommissionPresentation.Description;
	Data.CommissionImage = CommissionPresentation.DetailImage.LoadSynchronous();
	Data.SpecialRequirements = Commission->SpecialRequirements;
	Data.NPCName = NPC->Profession.IsEmpty() ? NPC->DisplayName
		: FText::Format(NSLOCTEXT("Commission", "NPCNameProfession", "{0} · {1}"), NPC->DisplayName, NPC->Profession);
	Data.NPCPortrait = NPC->Portrait.LoadSynchronous();
	Data.NPCDescription = NPC->Description;
	Data.NPCStatus = NPC->DispatchStatusText;
	if (Data.NPCStatus.IsEmpty())
	{
		Data.NPCStatus = FText::Format(NSLOCTEXT("Commission", "NPCInitialState", "身体：{0}\n状态：{1}\n信任：{2}"),
			StaticEnum<ENPCBodyState>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialBodyState)),
			StaticEnum<ENPCCurrentState>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialCurrentState)),
			StaticEnum<ENPCTrustLevel>()->GetDisplayNameTextByValue(static_cast<int64>(NPC->InitialTrustLevel)));
	}
	Data.NPCReaction = Commission->DefaultPreviewReactionText;
	ApplyPresentation(Data);
	return true;
}

void UCommissionDispatchUIBase::ApplyPresentation(const FCommissionDispatchPresentation& InPresentation)
{
	Presentation = InPresentation;
	bHasPresentation = true;
	RefreshPresentation();
}

bool UCommissionDispatchUIBase::InitializePreviewDraft(
	const UCommissionDefinition* Commission,
	const UNPCDefinition* NPC,
	const TArray<FCommissionPreparationViewData>& InAvailablePreparations)
{
	if (!IsValid(Commission) || !IsValid(NPC))
	{
		return false;
	}
	if (Commission->MaxPreparationSlots != 3)
	{
		return false;
	}

	DraftCommissionID = Commission->CommissionID;
	DraftNPCID = NPC->NPCID;
	AvailablePreviewPreparations = InAvailablePreparations;
	PreviewDraftSlots.Reset();
	PreviewDraftSlots.SetNum(3);
	SelectedPreparationSlotIndex = INDEX_NONE;
	bPreviewDispatchConfirmed = false;
	bReturnRequested = false;

	InitializeFromDefinitions(Commission, NPC);
	return true;
}

bool UCommissionDispatchUIBase::SelectPreparationSlot(const int32 SlotIndex)
{
	if (bPreviewDispatchConfirmed || !PreviewDraftSlots.IsValidIndex(SlotIndex))
	{
		return false;
	}
	SelectedPreparationSlotIndex = SlotIndex;
	return true;
}

bool UCommissionDispatchUIBase::OpenPreparationPageForSlot(const int32 SlotIndex)
{
	if (IsPreparationPageOpen() || !SelectPreparationSlot(SlotIndex))
	{
		return false;
	}

	UClass* PageClass = PreparationPageClass.LoadSynchronous();
	if (PageClass == nullptr)
	{
		return false;
	}

	UUserWidget* Page = nullptr;
	if (APlayerController* Player = GetOwningPlayer())
	{
		Page = CreateWidget<UUserWidget>(Player, PageClass);
	}
	else if (UWorld* World = GetWorld())
	{
		Page = CreateWidget<UUserWidget>(World, PageClass);
	}
	if (Page == nullptr)
	{
		return false;
	}

	if (!AddPreparationPageControls(Page, SlotIndex))
	{
		return false;
	}
	ActivePreparationPage = Page;
	SetVisibility(ESlateVisibility::Collapsed);
	Page->SetIsFocusable(true);
	Page->AddToViewport(100);
	if (APlayerController* Player = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Page->TakeWidget());
		Player->SetInputMode(InputMode);
	}
	return true;
}

void UCommissionDispatchUIBase::ClosePreparationPage()
{
	if (!IsPreparationPageOpen())
	{
		return;
	}
	ActivePreparationPage->RemoveFromParent();
	ActivePreparationPage = nullptr;
	SetVisibility(ESlateVisibility::Visible);
	if (APlayerController* Player = GetOwningPlayer())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(TakeWidget());
		Player->SetInputMode(InputMode);
	}
}

bool UCommissionDispatchUIBase::ChoosePreviewPreparation(const int32 PreparationIndex)
{
	if (bPreviewDispatchConfirmed
		|| SelectedPreparationSlotIndex == INDEX_NONE
		|| !PreviewDraftSlots.IsValidIndex(SelectedPreparationSlotIndex)
		|| !AvailablePreviewPreparations.IsValidIndex(PreparationIndex))
	{
		return false;
	}

	const FCommissionPreparationRef& Chosen = AvailablePreviewPreparations[PreparationIndex].Preparation;
	if (!Chosen.IsValid())
	{
		return false;
	}
	for (int32 I = 0; I < PreviewDraftSlots.Num(); ++I)
	{
		if (I != SelectedPreparationSlotIndex && PreviewDraftSlots[I] == Chosen)
		{
			return false;
		}
	}

	PreviewDraftSlots[SelectedPreparationSlotIndex] = Chosen;
	return true;
}

bool UCommissionDispatchUIBase::RequestPreviewDispatch()
{
	if (bPreviewDispatchConfirmed || DraftCommissionID.IsNone() || DraftNPCID.IsNone())
	{
		return false;
	}

	FCommissionDispatchPreviewResult Result;
	Result.CommissionID = DraftCommissionID;
	Result.NPCID = DraftNPCID;
	Result.Preparations = PreviewDraftSlots;

	bPreviewDispatchConfirmed = true;
	OnCommissionDispatchPreviewConfirmedNative.Broadcast(Result);
	return true;
}

void UCommissionDispatchUIBase::RequestReturn()
{
	if (bPreviewDispatchConfirmed || bReturnRequested)
	{
		return;
	}
	bReturnRequested = true;
	OnCommissionDispatchReturnRequestedNative.Broadcast();
}

void UCommissionDispatchUIBase::NativePreConstruct()
{
	Super::NativePreConstruct();
	RefreshPresentation();
}

void UCommissionDispatchUIBase::NativeConstruct()
{
	Super::NativeConstruct();
	EnsurePreparationSlotButtons();
}

void UCommissionDispatchUIBase::NativeDestruct()
{
	ClosePreparationPage();
	Super::NativeDestruct();
}

FReply UCommissionDispatchUIBase::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && !IsPreparationPageOpen() && WidgetTree)
	{
		for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
		{
			const FName FrameName(*FString::Printf(TEXT("Image_PreparationSlot%dFrame"), SlotIndex + 1));
			if (UWidget* Frame = WidgetTree->FindWidget(FrameName))
			{
				if (Frame->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition())
					&& OpenPreparationPageForSlot(SlotIndex))
				{
					return FReply::Handled();
				}
			}
		}
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UCommissionDispatchUIBase::EnsurePreparationSlotButtons()
{
	if (!WidgetTree)
	{
		return;
	}
	for (int32 SlotIndex = 0; SlotIndex < 3; ++SlotIndex)
	{
		const FName FrameName(*FString::Printf(TEXT("Image_PreparationSlot%dFrame"), SlotIndex + 1));
		const FName ButtonName(*FString::Printf(TEXT("Button_PreparationSlot%d"), SlotIndex));
		UWidget* Frame = WidgetTree->FindWidget(FrameName);
		UCanvasPanelSlot* FrameSlot = Frame ? Cast<UCanvasPanelSlot>(Frame->Slot) : nullptr;
		UCanvasPanel* ParentCanvas = FrameSlot ? Cast<UCanvasPanel>(FrameSlot->Parent) : nullptr;
		if (!ParentCanvas)
		{
			continue;
		}
		UButton* Button = Cast<UButton>(WidgetTree->FindWidget(ButtonName));
		if (!Button)
		{
			Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), ButtonName);
			UCanvasPanelSlot* ButtonSlot = ParentCanvas->AddChildToCanvas(Button);
			ButtonSlot->SetLayout(FrameSlot->GetLayout());
			ButtonSlot->SetAlignment(FrameSlot->GetAlignment());
			ButtonSlot->SetAutoSize(FrameSlot->GetAutoSize());
			ButtonSlot->SetZOrder(FrameSlot->GetZOrder() + 1000);
			FButtonStyle Style = Button->GetStyle();
			Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
			Style.Hovered.DrawAs = ESlateBrushDrawType::NoDrawType;
			Style.Pressed.DrawAs = ESlateBrushDrawType::NoDrawType;
			Button->SetStyle(Style);
		}
		switch (SlotIndex)
		{
		case 0: Button->OnClicked.AddUniqueDynamic(this, &UCommissionDispatchUIBase::HandlePreparationSlot0Clicked); break;
		case 1: Button->OnClicked.AddUniqueDynamic(this, &UCommissionDispatchUIBase::HandlePreparationSlot1Clicked); break;
		case 2: Button->OnClicked.AddUniqueDynamic(this, &UCommissionDispatchUIBase::HandlePreparationSlot2Clicked); break;
		default: break;
		}
	}
}

bool UCommissionDispatchUIBase::AddPreparationPageControls(UUserWidget* Page, const int32 SlotIndex)
{
	UCanvasPanel* Canvas = Page && Page->WidgetTree ? Cast<UCanvasPanel>(Page->WidgetTree->RootWidget) : nullptr;
	if (!Canvas)
	{
		return false;
	}
	FVector2D PaperPosition(548.0, 0.0);
	FVector2D PaperSize(673.0, 1000.0);
	if (UImage* Paper = Cast<UImage>(Page->WidgetTree->FindWidget(TEXT("Image_0"))))
	{
		if (UCanvasPanelSlot* PaperSlot = Cast<UCanvasPanelSlot>(Paper->Slot))
		{
			PaperPosition = PaperSlot->GetPosition();
			PaperSize = PaperSlot->GetSize();
		}
	}

	UTextBlock* SelectionText = Page->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Text_SelectedPreparationSlot"));
	SelectionText->SetText(FText::Format(NSLOCTEXT("Commission", "SelectedDeliverySlot", "选择交付物 · 第 {0} 格"), FText::AsNumber(SlotIndex + 1)));
	SelectionText->SetColorAndOpacity(FSlateColor(FLinearColor(0.15f, 0.09f, 0.05f)));
	FSlateFontInfo Font = SelectionText->GetFont();
	Font.Size = 24;
	SelectionText->SetFont(Font);
	UCanvasPanelSlot* TextSlot = Canvas->AddChildToCanvas(SelectionText);
	TextSlot->SetPosition(PaperPosition + FVector2D(35.0, 75.0));
	TextSlot->SetSize(FVector2D(FMath::Max(280.0, PaperSize.X - 190.0), 48.0));
	TextSlot->SetZOrder(10);

	UButton* CloseButton = Page->WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("Button_ReturnToDossier"));
	UTextBlock* CloseText = Page->WidgetTree->ConstructWidget<UTextBlock>();
	CloseText->SetText(NSLOCTEXT("Commission", "ReturnToDossier", "返回卷宗"));
	CloseText->SetColorAndOpacity(FSlateColor(FLinearColor::Black));
	CloseButton->AddChild(CloseText);
	CloseButton->OnClicked.AddDynamic(this, &UCommissionDispatchUIBase::HandlePreparationPageCloseClicked);
	UCanvasPanelSlot* CloseSlot = Canvas->AddChildToCanvas(CloseButton);
	CloseSlot->SetPosition(PaperPosition + FVector2D(FMath::Max(300.0, PaperSize.X - 160.0), 72.0));
	CloseSlot->SetSize(FVector2D(130.0, 42.0));
	CloseSlot->SetZOrder(10);
	return true;
}

void UCommissionDispatchUIBase::HandlePreparationSlot0Clicked() { OpenPreparationPageForSlot(0); }
void UCommissionDispatchUIBase::HandlePreparationSlot1Clicked() { OpenPreparationPageForSlot(1); }
void UCommissionDispatchUIBase::HandlePreparationSlot2Clicked() { OpenPreparationPageForSlot(2); }
void UCommissionDispatchUIBase::HandlePreparationPageCloseClicked() { ClosePreparationPage(); }

void UCommissionDispatchUIBase::RefreshPresentation()
{
	// Keep the artist's preview content until a caller explicitly supplies data.
	if (!bHasPresentation) return;
	if (Text_CommissionTitle) Text_CommissionTitle->SetText(Presentation.CommissionTitle);
	if (Text_CommissionDescription) Text_CommissionDescription->SetText(Presentation.CommissionDescription);
	if (Text_SpecialRequirements) Text_SpecialRequirements->SetText(Presentation.SpecialRequirements);
	if (Text_NPCName) Text_NPCName->SetText(Presentation.NPCName);
	if (Text_NPCDescription) Text_NPCDescription->SetText(Presentation.NPCDescription);
	if (Text_NPCStatus) Text_NPCStatus->SetText(Presentation.NPCStatus);
	if (Text_NPCReaction) Text_NPCReaction->SetText(Presentation.NPCReaction);
	if (Image_Commission) Image_Commission->SetBrushFromTexture(Presentation.CommissionImage, false);
	if (Image_NPCPortrait) Image_NPCPortrait->SetBrushFromTexture(Presentation.NPCPortrait, false);
}

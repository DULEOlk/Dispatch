#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/Item.h"
#include "Quest/ClueSubsystem.h"
#include "Quest/QuestTypes.h"
#include "TimerManager.h"
#include "Widget/CommissionDispatchUIBase.h"
#include "Widget/NotebookCommissionData.h"
#include "PlayerNotebookWidget.generated.h"

class ADispatchPlayerController;
class UBackgroundBlur;
class UButton;
class UClueRecordItemWidget;
class UClueSubsystem;
class UDailyWritingSubsystem;
class UDayDefinition;
class UImage;
class UInventorySlotWidget;
class ULetterDefinition;
class ULetterWidgetBase;
class UPanelWidget;
class UQuestListItemWidget;
class URichTextBlock;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UWidgetSwitcher;
class UWrapBox;
class UCommissionSubsystem;
class UNPCInfoComponent;

UENUM(BlueprintType)
enum class EClueComparisonState : uint8
{
	None,
	AwaitingSecondClue,
	Failed,
	Succeeded
};

enum class EInventoryItemAction : uint8
{
	None,
	View,
	Equip,
	Unequip
};

UCLASS()
class DISPATCH_API UPlayerNotebookWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr int32 InventorySlotsPerPage = 16;
	static constexpr int32 InventoryColumnsPerPage = 4;
	static constexpr float InventorySlotWidth = 142.0f;
	static constexpr float InventorySlotHeight = 129.0f;
	static constexpr float InventorySlotPadding = 1.0f;
	static constexpr float InventoryGridWrapWidth =
		InventoryColumnsPerPage * (InventorySlotWidth + InventorySlotPadding * 2.0f);
	static float ResolveQuestTabBodyOffset(bool bSelected, bool bHovered, bool bPressed);
	static float ResolveQuestTabBodyScale(bool bSelected, bool bHovered, bool bPressed);
	void InitializeNotebookTabInteraction();
	void InitializeCommissionFilterInteraction();
	int32 GetSelectedCommissionFilterIndex() const { return SelectedCommissionFilterIndex; }

	void RebuildInventoryGrid();
	void BuildInventoryGrid(const TArray<FDispatchItemInfo>& InventoryItems);
	void ShowInventoryItemPreview(const FDispatchItemInfo& ItemInfo);
	void ClearInventoryItemPreview();

	UFUNCTION(BlueprintPure, Category = "Inventory|Letter")
	bool CanReadSelectedLetter() const;

	UFUNCTION(BlueprintCallable, Category = "Inventory|Letter")
	bool OpenSelectedLetter();

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void BuildQuestList(const TArray<FQuestInfo>& QuestArray);

    /** Pre-associated sources; no NPC selection or gameplay dispatch occurs here. */
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    bool BuildAssociatedQuestRecords(const TArray<FNotebookCommissionRecord>& Records);
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    void RefreshCommissionRecords();
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    bool ReadQuestDispatchPresentation(FName QuestID, FCommissionDispatchPresentation& OutData) const;
    /** Disable before constructing an isolated UI preview. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Quest|Notebook")
    bool bUseRuntimeCommissionRecords = true;

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	bool RegisterQuestItem(UQuestListItemWidget* QuestItem);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	bool SelectQuestItem(UQuestListItemWidget* QuestItem);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ClearQuestSelection();

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	bool BuildCluePage(int32 Day);

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void BuildClueRecordList();

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	bool SelectClue(FName ClueID);

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	bool CompareSelectedClues();

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	bool IsCluePageInteractive() const;

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void ClearClueSelection();

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void RefreshClueComparisonResult();

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook")
	void ShowClueInferenceResult();

	UFUNCTION(BlueprintCallable, Category = "Clue|Notebook|Debug|Legacy", meta = (DevelopmentOnly, DeprecatedFunction,
		DeprecationMessage = "Legacy simple clue test. Designers should use Story Workspace UI Preview."))
	bool StartSimpleClueTest();

	virtual FReply NativeOnPreviewMouseButtonDown(
		const FGeometry& InGeometry,
		const FPointerEvent& InMouseEvent) override;

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FName GetFirstSelectedClueID() const { return FirstSelectedClueID; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	EClueComparisonState GetClueComparisonState() const { return ClueComparisonState; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FText GetClueComparisonMessage() const { return ClueComparisonResultText; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FText GetClueComparisonPairText() const { return ClueComparisonPairText; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FText GetClueComparisonResultText() const { return ClueComparisonResultText; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	bool IsShowingClueInferenceResult() const { return bShowingClueInferenceResult; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FText GetClueInferenceText() const { return ClueInferenceText; }

	UFUNCTION(BlueprintPure, Category = "Clue|Notebook")
	FText GetClueInvestigationDirection() const { return ClueInvestigationDirection; }

	const TArray<FCollectedClueRecord>& GetDisplayedClueRecords() const { return DisplayedClueRecords; }
	UDayDefinition* GetDisplayedClueDayDefinition() const { return DisplayedClueDayDefinition; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	UQuestListItemWidget* GetSelectedQuestItem() const { return SelectedQuestItem; }

	UFUNCTION(BlueprintPure, Category = "Quest|Notebook")
	bool HasQuestSelection() const { return SelectedQuestItem != nullptr; }

    /** Caller supplies only information already known to the player. Never reads hidden outcomes. */
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    void SetQuestDispatchPresentation(FName QuestID, const FCommissionDispatchPresentation& Presentation);
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    bool OpenQuestDispatchPage(UQuestListItemWidget* QuestItem);
    UFUNCTION(BlueprintCallable, Category="Quest|Notebook")
    void CloseQuestDispatchPage();

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void ActivateModalPresentation(ADispatchPlayerController* InPlayerController);

	UFUNCTION(BlueprintCallable, Category = "Quest|Notebook")
	void DeactivateModalPresentation();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Quest|Notebook")
	TSubclassOf<UQuestListItemWidget> QuestListItemClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Notebook")
	TSubclassOf<UInventorySlotWidget> InventorySlotClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory|Letter")
	TSubclassOf<ULetterWidgetBase> LetterWidgetClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clue|Notebook")
	TSubclassOf<UClueRecordItemWidget> ClueRecordItemClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clue|Notebook")
	TArray<TObjectPtr<UDayDefinition>> NotebookDayDefinitions;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clue|Notebook|Feedback", meta = (ClampMin = "0.0"))
	float ClueSuccessFeedbackDuration = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clue|Notebook|Feedback", meta = (ClampMin = "0.0"))
	float ClueFailureFeedbackDuration = 3.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clue|Notebook|Feedback", meta = (ClampMin = "0.0"))
	float ClueInferenceFeedbackDuration = 5.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Clue|Notebook|Debug|Legacy", meta = (DevelopmentOnly,
		DeprecatedProperty, DeprecationMessage = "Legacy simple clue test. Designers should use Story Workspace UI Preview."))
	bool bEnableSimpleClueTestOnConstruct = false;

#if WITH_DEV_AUTOMATION_TESTS
	void SetCluePageDependenciesForTesting(UClueSubsystem* InClues, UDailyWritingSubsystem* InWriting);
#endif

protected:
    virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UScrollBox> ScrollBox_QuestList;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UPanelWidget> Panel_QuestDetailContent;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Title;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<URichTextBlock> Text_Description;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UTextBlock> Text_Meta;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_QuestRequester;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_QuestLocation;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_QuestReward;

	UPROPERTY(Transient, meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Text_QuestSpecialRequirements;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> QuestDetailImage;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Quest|Notebook")
	TObjectPtr<UImage> QuestMapImage;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UWrapBox> WrapBox_BagItems;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UPanelWidget> DetailPanel;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UImage> Image_DetailIcon;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UTextBlock> Text_DetailName;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Notebook")
	TObjectPtr<UTextBlock> Text_DetailDescription;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Action")
	TObjectPtr<UButton> Button_ItemAction;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Inventory|Action")
	TObjectPtr<UTextBlock> Text_ItemAction;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UScrollBox> ScrollBox_ClueRecords;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueDay;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueLocation;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UImage> Image_ClueDay;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueMarginNote;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UPanelWidget> Panel_ClueComparePrompt;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueComparePrompt;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueComparePair;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueCompareResult;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UPanelWidget> Panel_ClueInference;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueInference;

	UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional), Category = "Clue|Notebook")
	TObjectPtr<UTextBlock> Text_ClueInvestigationDirection;

private:
    void BindCommissionRecordSources();
    void UnbindCommissionRecordSources();
    void HandleNotebookCommissionChanged(const FCommissionInstance& Instance);
    void HandleNotebookNPCChanged(const FNPCInfo& Previous, const FNPCInfo& Current);
    bool ReadAssociatedRecord(const FNotebookCommissionRecord& Record, FQuestInfo& OutQuest, FCommissionDispatchPresentation& OutData) const;
    UPROPERTY(Transient) TArray<FNotebookCommissionRecord> AssociatedCommissionRecords;
    UPROPERTY(Transient) TMap<FName,FNotebookCommissionRecord> RuntimeCommissionRecords;
    UPROPERTY(Transient) TArray<FQuestInfo> BaseQuestRecords;
    TWeakObjectPtr<UCommissionSubsystem> BoundCommissionSource;
    TArray<TWeakObjectPtr<UNPCInfoComponent>> BoundNotebookNPCs;
    bool bRefreshingCommissionRecords = false;
    FName OpenDispatchQuestID = NAME_None;
    UPROPERTY(Transient) FNotebookCommissionRecord OpenDispatchSourceRecord;
    bool bHasOpenDispatchSource = false;
    void PinOpenDispatchSource(FName QuestID);
	UFUNCTION()
	void HandleQuestItemClicked(UQuestListItemWidget* QuestItem);
    UFUNCTION() void HandleQuestStatusTagClicked(UQuestListItemWidget* QuestItem);
    UPROPERTY(Transient) TObjectPtr<UCommissionDispatchUIBase> OpenDispatchPage;
    UPROPERTY(Transient) TMap<FName,FCommissionDispatchPresentation> QuestDispatchPresentations;
    UPROPERTY(Transient) TMap<TObjectPtr<UWidget>,ESlateVisibility> DispatchHiddenWidgets;

	void EnsureModalBackground();
	void ResolveInventoryWidgetBindings();
	EInventoryItemAction ResolveInventoryItemAction() const;
	void BindInventoryItemAction();
	void RefreshInventoryItemAction();
	void PopulateQuestDetails(const FQuestInfo& QuestData);
	void ApplyQuestTexture(
		UImage* TargetImage,
		const TSoftObjectPtr<UTexture2D>& Texture,
		FName QuestID,
		const TCHAR* FieldName) const;
	void HandleInventorySlotSelected(UInventorySlotWidget* InventorySlot);
	void ReleaseGeneratedInventorySlots();
	void ReleaseGeneratedClueItems();
	UClueSubsystem* ResolveClueSubsystem() const;
	UDailyWritingSubsystem* ResolveDailyWritingSubsystem() const;
	const FCollectedClueRecord* FindDisplayedClueRecord(FName ClueID) const;
	bool FindDisplayedClueDefinition(FName ClueID, FClueDefinitionRow& OutDefinition) const;
	void SetGeneratedClueSelection(FName SelectedClueID);
	FText ResolveDisplayedClueTitle(FName ClueID) const;
	void AddSimpleClueTestRecord(FName ClueID);
	bool TryCompleteSimpleClueTestPair();
	void ScheduleClueInferenceResult();
	void ScheduleClueFeedbackDismissal(float Duration);
	void DismissClueFeedback();
	void ClearClueInferenceTimer();
	void ResolveNotebookTabBindings();
	void BindNotebookTabInteraction();
	void UnbindNotebookTabInteraction();
	void ConfigureNotebookTabAppearance();
	void ConfigureNotebookTabDrawoutLayouts();
	void UpdateNotebookTabTargets();
	void ApplyNotebookTabBodyTransforms();
	void BindCommissionFilterButtons();
	void UnbindCommissionFilterButtons();
	void UpdateCommissionFilterLabelColors(float DeltaTime);
	void SelectCommissionFilter(int32 FilterIndex);
	void RebuildFilteredQuestList();

	UFUNCTION()
	void HandleCommissionPendingClicked();

	UFUNCTION()
	void HandleCommissionActiveClicked();

	UFUNCTION()
	void HandleCommissionCompletedClicked();

	UFUNCTION()
	void HandleQuestTabHovered();

	UFUNCTION()
	void HandleQuestTabUnhovered();

	UFUNCTION()
	void HandleQuestTabPressed();

	UFUNCTION()
	void HandleQuestTabReleased();

	UFUNCTION()
	void HandleQuestTabClicked();

	UFUNCTION()
	void HandleBagTabClicked();

	UFUNCTION()
	void HandleClueTabClicked();

	UFUNCTION()
	void HandleBagTabHovered();

	UFUNCTION()
	void HandleBagTabUnhovered();

	UFUNCTION()
	void HandleBagTabPressed();

	UFUNCTION()
	void HandleBagTabReleased();

	UFUNCTION()
	void HandleClueTabHovered();

	UFUNCTION()
	void HandleClueTabUnhovered();

	UFUNCTION()
	void HandleClueTabPressed();

	UFUNCTION()
	void HandleClueTabReleased();

	UFUNCTION()
	void HandleItemActionClicked();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UQuestListItemWidget>> RegisteredQuestItems;

	UPROPERTY(Transient)
	TArray<FQuestInfo> QuestRecords;

	UPROPERTY(Transient)
	TObjectPtr<UQuestListItemWidget> SelectedQuestItem;

	UPROPERTY(Transient)
	TObjectPtr<ADispatchPlayerController> ModalPlayerController;

	UPROPERTY(Transient)
	TObjectPtr<UBackgroundBlur> ModalBackgroundBlur;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventorySlotWidget>> GeneratedInventorySlots;

	UPROPERTY(Transient)
	TObjectPtr<UInventorySlotWidget> SelectedInventorySlot;

	UPROPERTY(Transient)
	TObjectPtr<ULetterDefinition> PreviewedLetterDefinition;

	UPROPERTY(Transient)
	TObjectPtr<ULetterWidgetBase> ActiveLetterWidget;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UClueRecordItemWidget>> GeneratedClueItems;

	UPROPERTY(Transient)
	TArray<FCollectedClueRecord> DisplayedClueRecords;

	UPROPERTY(Transient)
	TObjectPtr<UDayDefinition> DisplayedClueDayDefinition;

	UPROPERTY(Transient)
	TObjectPtr<UClueSubsystem> ClueSubsystemForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UDailyWritingSubsystem> DailyWritingSubsystemForTesting;

	UPROPERTY(Transient)
	TObjectPtr<UButton> QuestTabButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> BagTabButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> ClueTabButton;

	UPROPERTY(Transient)
	TObjectPtr<UImage> QuestTabBodyImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> QuestTabFixedRootImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> BagTabBodyImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> BagTabFixedRootImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ClueTabBodyImage;

	UPROPERTY(Transient)
	TObjectPtr<UImage> ClueTabFixedRootImage;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetSwitcher> PageSwitcher;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> CommissionFilterButtons;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> CommissionFilterLabels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CommissionFilterFills;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CommissionFilterFrames;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CommissionFilterHoverImages;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CommissionFilterPressedImages;
	float CommissionHoverBlend[3] = {0.f, 0.f, 0.f};
	float CommissionPressedBlend[3] = {0.f, 0.f, 0.f};

	int32 SelectedCommissionFilterIndex = 0;

	UPROPERTY(Transient)
	TObjectPtr<UDayDefinition> SimpleClueTestDayDefinition;

	UPROPERTY(Transient)
	TMap<FName, FClueDefinitionRow> SimpleClueTestDefinitions;

	FName FirstSelectedClueID = NAME_None;
	FName SecondSelectedClueID = NAME_None;
	EClueComparisonState ClueComparisonState = EClueComparisonState::None;
	FText ClueComparisonPairText;
	FText ClueComparisonResultText;
	FText ClueInferenceText;
	FText ClueInvestigationDirection;
	FTimerHandle ClueInferenceTimerHandle;
	bool bShowingClueInferenceResult = false;
	bool bSimpleClueTestActive = false;
	bool bSimpleClueTestGeneratedC = false;

	EInventoryItemAction CurrentInventoryItemAction = EInventoryItemAction::None;

	bool bModalPresentationActive = false;
	bool bRestorePlayerHUDOnDeactivate = false;
	bool bPlayerHUDWasVisibleBeforeNotebook = true;
	bool bQuestTabSelected = true;
	bool bQuestTabHovered = false;
	bool bQuestTabPressed = false;
	bool bBagTabSelected = false;
	bool bBagTabHovered = false;
	bool bBagTabPressed = false;
	bool bClueTabSelected = false;
	bool bClueTabHovered = false;
	bool bClueTabPressed = false;
	bool bQuestTabInteractionBound = false;
	bool bQuestTabDrawoutLayoutCaptured = false;
	FVector2D QuestTabBaseSlotPosition = FVector2D::ZeroVector;
	FVector2D QuestTabBaseSlotSize = FVector2D::ZeroVector;
	bool bBagTabDrawoutLayoutCaptured = false;
	FVector2D BagTabBaseSlotPosition = FVector2D::ZeroVector;
	FVector2D BagTabBaseSlotSize = FVector2D::ZeroVector;
	bool bClueTabDrawoutLayoutCaptured = false;
	FVector2D ClueTabBaseSlotPosition = FVector2D::ZeroVector;
	FVector2D ClueTabBaseSlotSize = FVector2D::ZeroVector;
	float QuestTabBodyCurrentOffsetX = 0.0f;
	float QuestTabBodyTargetOffsetX = 0.0f;
	float QuestTabBodyCurrentScale = 1.0f;
	float QuestTabBodyTargetScale = 1.0f;
	FVector2D QuestTabBodyBaseTranslation = FVector2D::ZeroVector;
	FVector2D QuestTabBodyBaseScale = FVector2D(1.0f, 1.0f);
	float BagTabBodyCurrentOffsetX = 0.0f;
	float BagTabBodyTargetOffsetX = 0.0f;
	float BagTabBodyCurrentScale = 1.0f;
	float BagTabBodyTargetScale = 1.0f;
	FVector2D BagTabBodyBaseTranslation = FVector2D::ZeroVector;
	FVector2D BagTabBodyBaseScale = FVector2D(1.0f, 1.0f);
	float ClueTabBodyCurrentOffsetX = 0.0f;
	float ClueTabBodyTargetOffsetX = 0.0f;
	float ClueTabBodyCurrentScale = 1.0f;
	float ClueTabBodyTargetScale = 1.0f;
	FVector2D ClueTabBodyBaseTranslation = FVector2D::ZeroVector;
	FVector2D ClueTabBodyBaseScale = FVector2D(1.0f, 1.0f);
};

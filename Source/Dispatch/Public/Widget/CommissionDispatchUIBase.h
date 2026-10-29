#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Commission/CommissionTypes.h"
#include "CommissionDispatchUIBase.generated.h"

class UImage;
class UButton;
class UTextBlock;
class UTexture2D;
class UUserWidget;
class UCommissionDefinition;
class UNPCDefinition;
class UCanvasPanel;
class UPreparationSelectionWidgetBase;
class UPreparationSlotWidgetBase;
class UCommissionDispatchPageBase;
class UWidgetSwitcher;

UENUM(BlueprintType)
enum class ECommissionDispatchPageMode : uint8
{
    Preparation,
    InProgress,
    Completed
};

DECLARE_MULTICAST_DELEGATE(FOnCommissionDispatchReturnRequestedNative);
DECLARE_MULTICAST_DELEGATE_OneParam(
	FOnCommissionDispatchPreviewConfirmedNative,
	const struct FCommissionDispatchPreviewResult&);

/** UI-only preview confirmation. No outcome, save, or runtime state. */
USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionDispatchPreviewResult
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly) FName CommissionID = NAME_None;
	UPROPERTY(BlueprintReadOnly) FName NPCID = NAME_None;
	UPROPERTY(BlueprintReadOnly) TArray<FCommissionPreparationRef> Preparations;
};

/** Known information supplied by a caller; this widget never discovers or collects it. */
USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionObservationPresentation
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText SourceLine;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText BodyText;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UTexture2D> Illustration = nullptr;
};

/** Display data only. Data assets and preview/runtime adapters supply this later. */
UENUM(BlueprintType)
enum class ECommissionCarriedItemResult : uint8 { None, Used, Lost, Returned };

USTRUCT(BlueprintType)
struct DISPATCH_API FCommissionDispatchPresentation
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText CommissionTitle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UTexture2D> CommissionImage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText CommissionDescription;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText SpecialRequirements;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText NPCName;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) TObjectPtr<UTexture2D> NPCPortrait;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText NPCDescription;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText NPCStatus;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText NPCReaction;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FCommissionObservationPresentation> RelatedObservations;
    /** Up to three display slots; an all-empty entry leaves that slot vacant. AvailableCount is not a carried quantity. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<FCommissionPreparationViewData> CarriedItems;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText NPCHealth;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText NPCBody;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText NPCState;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FText NPCTrust;
    /** Per slot, independent display results; never infers inventory transactions. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) TArray<ECommissionCarriedItemResult> CarriedItemResults;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta=(MultiLine=true)) FText ReportText;
    /** Calendar days supplied by the active session/instance; zero means not available. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 CurrentDay = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ReturnedDay = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 ExpectedDurationDays = 0;
};

/** Dossier presentation and isolated preview draft; no inventory, runtime dispatch or save side effects. */
UCLASS()
class DISPATCH_API UCommissionDispatchUIBase : public UUserWidget
{
	GENERATED_BODY()
public:
	UCommissionDispatchUIBase(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category="Commission|Page")
    void SetPageMode(ECommissionDispatchPageMode Mode);
    UFUNCTION(BlueprintPure, Category="Commission|Page")
    ECommissionDispatchPageMode GetPageMode() const { return PageMode; }
    UFUNCTION(BlueprintPure, Category="Commission|Page")
    UCommissionDispatchPageBase* GetPage(ECommissionDispatchPageMode Mode) const;

	UFUNCTION(BlueprintCallable, Category="Commission|Presentation")
	void ApplyPresentation(const FCommissionDispatchPresentation& InPresentation);

	/** Same display mapping for editor previews and future runtime callers. No state is modified. */
	UFUNCTION(BlueprintCallable, Category="Commission|Presentation")
	bool InitializeFromDefinitions(const UCommissionDefinition* Commission, const UNPCDefinition* NPC);

	/** UI-only preview draft. Rejects null definitions and non-three slot prototypes; clears all previous state. */
	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	bool InitializePreviewDraft(
		const UCommissionDefinition* Commission,
		const UNPCDefinition* NPC,
		const TArray<FCommissionPreparationViewData>& AvailablePreparations);

	/** Selects the draft slot that a subsequent ChoosePreviewPreparation fills. Only indices 0–2 are accepted. */
	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	bool SelectPreparationSlot(int32 SlotIndex);

	/** Moves the desk to the resident selection sheet; never spawns a viewport page. */
	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	bool OpenPreparationPageForSlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	void ClosePreparationPage();

	UFUNCTION(BlueprintPure, Category="Commission|Draft")
	bool IsPreparationPageOpen() const;

	UFUNCTION(BlueprintPure, Category="Commission|Draft")
	UUserWidget* GetPreparationPage() const;

	/** Fills the selected slot with the chosen preview preparation. Rejects the same preparation in two slots. */
	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	bool ChoosePreviewPreparation(int32 PreparationIndex);

    /** Clear one UI draft slot; never consumes inventory or opens the delivery sheet. */
    UFUNCTION(BlueprintCallable, Category="Commission|Draft")
    bool ClearPreviewPreparation(int32 SlotIndex);

	/** Confirms the draft and broadcasts exactly one preview result. Idempotent; never touches UCommissionSubsystem. */
	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	bool RequestPreviewDispatch();

	/** Returns to the selection page. Only an active, unconfirmed draft returns once. */
	UFUNCTION(BlueprintCallable, Category="Commission|Draft")
	void RequestReturn();

	UFUNCTION(BlueprintPure, Category="Commission|Draft")
	const TArray<FCommissionPreparationRef>& GetPreviewDraftSlots() const { return PreviewDraftSlots; }

	UFUNCTION(BlueprintPure, Category="Commission|Draft")
	const TArray<FCommissionPreparationViewData>& GetAvailablePreviewPreparations() const { return AvailablePreviewPreparations; }

	UFUNCTION(BlueprintPure, Category="Commission|Draft")
	int32 GetSelectedPreparationSlotIndex() const { return SelectedPreparationSlotIndex; }

	UFUNCTION(BlueprintPure, Category="Commission|Draft")
	bool IsPreviewDraftConfirmed() const { return bPreviewDispatchConfirmed; }

	UPROPERTY(BlueprintReadOnly, Transient, Category="Commission|Presentation")
	FCommissionDispatchPresentation Presentation;

	FOnCommissionDispatchReturnRequestedNative OnCommissionDispatchReturnRequestedNative;
	FOnCommissionDispatchPreviewConfirmedNative OnCommissionDispatchPreviewConfirmedNative;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UCanvasPanel> Canvas_DeskContent;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UCanvasPanel> Canvas_Root;
	UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UPreparationSelectionWidgetBase> PreparationSelection;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Commission|Page", meta=(AllowPrivateAccess=true))
    ECommissionDispatchPageMode PageMode = ECommissionDispatchPageMode::Preparation;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UWidgetSwitcher> Switcher_DispatchPages;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UCommissionDispatchPageBase> Page_Preparation;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UCommissionDispatchPageBase> Page_InProgress;
    UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UCommissionDispatchPageBase> Page_Completed;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_CommissionTitle;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UImage> Image_Commission;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_CommissionDescription;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidget), Category="Commission|Widgets") TObjectPtr<UTextBlock> Text_SpecialRequirements;

private:
    UWidget* FindPreparationWidget(FName Name) const;
    void RefreshPageMode();
	void RefreshPresentation();
	void EnsurePreparationSlotButtons();
	void ResetDeskNavigation();
	void RefreshDeskNavigation();
	void UnbindPreparationSlots();
	void HandlePreparationSlotClicked(int32 SlotIndex);
    void HandlePreparationRemoveRequested(int32 SlotIndex);
	void HandlePreparationCommitRequested(int32 PreparationIndex);
	void RefreshPreparationSlotDisplay();
	UFUNCTION() void HandleDispatchActionHovered();
	UFUNCTION() void HandleDispatchActionUnhovered();
	UFUNCTION() void HandleDispatchActionPressed();
	UFUNCTION() void HandleDispatchActionReleased();
	enum class EDeskState : uint8 { Dossier, MovingToPreparation, Preparation, MovingToDossier };
	EDeskState DeskState = EDeskState::Dossier;
	float DeskProgress = 0.f;
	float ReturnHoverProgress = 0.f;
	float ReturnPressProgress = 0.f;
	float DispatchHoverProgress = 0.f;
	float DispatchPressProgress = 0.f;
	bool bDispatchHoverTarget = false;
	bool bDispatchPressTarget = false;
	UPROPERTY(Transient) TArray<TObjectPtr<UPreparationSlotWidgetBase>> BoundPreparationSlots;

	UPROPERTY(Transient) FName DraftCommissionID = NAME_None;
	UPROPERTY(Transient) FName DraftNPCID = NAME_None;
	UPROPERTY(Transient) TArray<FCommissionPreparationRef> PreviewDraftSlots;
	UPROPERTY(Transient) TArray<FCommissionPreparationViewData> AvailablePreviewPreparations;
	UPROPERTY(Transient) int32 SelectedPreparationSlotIndex = INDEX_NONE;
	UPROPERTY(Transient) bool bPreviewDispatchConfirmed = false;
	UPROPERTY(Transient) bool bReturnRequested = false;

	bool bHasPresentation = false;
};

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "DialogueUIControllerSubsystem.generated.h"

class UDialogueScreenWidget;
class UDialogueSubsystem;
class UDialogueOptionEntryWidget;
class UDialogueOptionViewModel;
class UCommissionUIBase;
class ANPCCharacter;
class APlayerCharacter;
enum class EDialogueSessionMode : uint8;
enum class ENPCInteractionActionType : uint8;

UCLASS()
class DISPATCH_API UDialogueUIControllerSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void CreateDialogueWidget();
	void DestroyDialogueWidget();
	void OnContinuePressed();
	void OnOptionSelected(UDialogueOptionViewModel* ViewModel);
	void OnReturnToMenuPressed();
	void OnSessionClosed();
	/** Opens without taking over another commission presentation. */
	bool OpenStoryCommission(ANPCCharacter* TargetNPC);
	void CloseStoryCommission(UCommissionUIBase* OwnedWidget);

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void RefreshDialogueWidget();

	UFUNCTION(BlueprintPure, Category = "Dialogue|UI")
	UDialogueScreenWidget* GetDialogueWidget() const { return DialogueWidget; }

	UFUNCTION(BlueprintPure, Category = "Dialogue|UI")
	UCommissionUIBase* GetCommissionWidget() const { return CommissionWidget; }

private:
	void BindToDialogueSubsystem();
	void UnbindFromDialogueSubsystem();
	void OnDialogueModeChanged(EDialogueSessionMode NewMode);
	void OnDialogueEnded();
	void OnSpecialInteractionRequested(ENPCInteractionActionType ActionType, ANPCCharacter* TargetNPC);
	bool CreateCommissionWidget(ANPCCharacter* TargetNPC);
	void DestroyCommissionWidget(bool bCancelDraft);
	void OnCommissionCancelled();
	void OnCommissionDispatched(const struct FCommissionInstance& Instance);

	APlayerCharacter* ResolveLocalPlayerCharacter() const;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueScreenWidget> DialogueWidget;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueSubsystem> BoundSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UCommissionUIBase> CommissionWidget;

	FDelegateHandle ModeChangedHandle;
	FDelegateHandle DialogueEndedHandle;
	FDelegateHandle SessionClosedHandle;
	FDelegateHandle SpecialInteractionHandle;
	FDelegateHandle CommissionCancelledHandle;
	FDelegateHandle CommissionDispatchedHandle;
};

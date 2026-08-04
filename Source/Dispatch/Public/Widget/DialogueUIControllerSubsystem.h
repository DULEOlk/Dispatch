#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "DialogueUIControllerSubsystem.generated.h"

class UDialogueScreenWidget;
class UDialogueSubsystem;
class UDialogueOptionEntryWidget;
class UDialogueOptionViewModel;
class APlayerCharacter;
enum class EDialogueSessionMode : uint8;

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

	UFUNCTION(BlueprintCallable, Category = "Dialogue|UI")
	void RefreshDialogueWidget();

	UFUNCTION(BlueprintPure, Category = "Dialogue|UI")
	UDialogueScreenWidget* GetDialogueWidget() const { return DialogueWidget; }

private:
	void BindToDialogueSubsystem();
	void UnbindFromDialogueSubsystem();
	void OnDialogueModeChanged(EDialogueSessionMode NewMode);
	void OnDialogueEnded();

	APlayerCharacter* ResolveLocalPlayerCharacter() const;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueScreenWidget> DialogueWidget;

	UPROPERTY(Transient)
	TObjectPtr<UDialogueSubsystem> BoundSubsystem;

	FDelegateHandle ModeChangedHandle;
	FDelegateHandle DialogueEndedHandle;
	FDelegateHandle SessionClosedHandle;
};

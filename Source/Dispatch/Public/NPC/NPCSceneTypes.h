#pragma once

#include "CoreMinimal.h"
#include "Component/NPCRoutineComponent.h"
#include "Engine/DataTable.h"
#include "NPCSceneTypes.generated.h"

UENUM(BlueprintType)
enum class ENPCSceneArrivalMode : uint8
{
	KeepPosition,
	Teleport,
	Move
};

UENUM(BlueprintType)
enum class ENPCSceneExitPolicy : uint8
{
	StayAtAnchor,
	RestorePrevious
};

UENUM(BlueprintType)
enum class ENPCSceneEntryDialoguePolicy : uint8
{
	Immediate,
	OnSeePlayer,
	ManualInteraction
};

UENUM(BlueprintType)
enum class ENPCSceneStatus : uint8
{
	Inactive,
	Moving,
	WaitingForPlayer,
	WaitingForEntryDialogue,
	Active,
	Failed
};

USTRUCT(BlueprintType)
struct DISPATCH_API FNPCSceneRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") FName NPCID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") FName AnchorID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") ENPCSceneArrivalMode ArrivalMode = ENPCSceneArrivalMode::KeepPosition;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene", meta = (ClampMin = "0.0")) float AcceptanceRadius = 60.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") ENPCRoutineState RoutineState = ENPCRoutineState::Idle;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") FName EntryDialogueTreeID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") ENPCSceneEntryDialoguePolicy EntryDialoguePolicy = ENPCSceneEntryDialoguePolicy::OnSeePlayer;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene", meta = (ClampMin = "1.0")) float EntryDialogueRadius = 500.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene", meta = (ClampMin = "1.0", ClampMax = "180.0")) float EntryDialogueHalfAngle = 60.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") bool bRequireLineOfSight = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") FName InteractionDialogueTreeID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") FName InteractionSetID = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") bool bWaitForEntryDialogue = true;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene", meta = (ClampMin = "0.0")) float IdleRadius = 150.0f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Scene") ENPCSceneExitPolicy ExitPolicy = ENPCSceneExitPolicy::StayAtAnchor;
};

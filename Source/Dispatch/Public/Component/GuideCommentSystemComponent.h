#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Story/State/StoryStateTypes.h"
#include "GuideCommentSystemComponent.generated.h"

class AStoryDirector;
class UPlayerHUDWidget;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FGuideCommentShownSignature,
	FText,
	CommentText,
	float,
	Duration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FGuideCommentHiddenSignature);

UENUM(BlueprintType)
enum class EGuideCommentPlayPolicy : uint8
{
	OnceEver,
	OncePerDay,
	Repeatable
};

UENUM(BlueprintType)
enum class EGuideCommentBusyPolicy : uint8
{
	Queue,
	Interrupt,
	IgnoreWhileBusy
};

USTRUCT(BlueprintType)
struct DISPATCH_API FGuideCommentConditions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conditions")
	FGameplayTagContainer RequiredWorldTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conditions")
	FGameplayTagContainer BlockedWorldTags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conditions", meta = (ClampMin = "0"))
	int32 MinDay = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conditions", meta = (ClampMin = "0"))
	int32 MaxDay = 0;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FGuideCommentPlayback
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Playback", meta = (ClampMin = "0.01"))
	float Duration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Playback")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Playback")
	EGuideCommentPlayPolicy PlayPolicy = EGuideCommentPlayPolicy::OnceEver;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Playback")
	EGuideCommentBusyPolicy BusyPolicy = EGuideCommentBusyPolicy::Queue;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FGuideCommentRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Trigger")
	FGameplayTag Trigger;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Trigger")
	FName SourceID = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Content", meta = (MultiLine = "true"))
	FText CommentText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment")
	FGuideCommentConditions Conditions;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment")
	FGuideCommentPlayback Playback;
};

struct FQueuedGuideComment
{
	FName RowName = NAME_None;
	FGuideCommentRow Row;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class DISPATCH_API UGuideCommentSystemComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGuideCommentSystemComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment")
	TObjectPtr<UDataTable> GuideCommentTable = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Presentation", meta = (ClampMin = "0.0"))
	float DefaultTypeSpeed = 0.04f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Presentation")
	TObjectPtr<USoundBase> DefaultTypeSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Presentation", meta = (ClampMin = "0.0"))
	float DefaultTypeSoundVolume = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Guide Comment|Presentation", meta = (ClampMin = "1"))
	int32 DefaultSoundEveryChars = 2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guide Comment|Legacy")
	FName CurrentGuideStage = TEXT("None");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guide Comment")
	TSet<FName> ShownCommentIDs;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Guide Comment")
	TSet<FName> DailyShownCommentIDs;

	// Compatibility delegates can be removed after old Blueprint bindings are deleted.
	UPROPERTY(BlueprintAssignable, Category = "Guide Comment|Legacy")
	FGuideCommentShownSignature OnGuideCommentShown;

	UPROPERTY(BlueprintAssignable, Category = "Guide Comment|Legacy")
	FGuideCommentHiddenSignature OnGuideCommentHidden;

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void Initialize(UPlayerHUDWidget* InHUD);

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	bool HandleStorySignal(const FStorySignal& Signal, AStoryDirector* Director);

	const FGuideCommentRow* FindBestMatchingComment(
		const FStoryEvaluationContext& Context,
		FName& OutRowName) const;

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void ResetForDay(int32 Day);

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void ClearAllComments();

	UFUNCTION(BlueprintPure, Category = "Guide Comment")
	int32 GetPendingCommentCount() const { return PendingComments.Num(); }

	UFUNCTION(BlueprintPure, Category = "Guide Comment")
	FName GetActiveCommentID() const { return ActiveCommentID; }

	UFUNCTION(BlueprintCallable, Category = "Guide Comment")
	void HideCurrentComment();

	// Legacy Blueprint entry points.
	UFUNCTION(BlueprintCallable, Category = "Guide Comment|Legacy")
	void InitGuideCommentSystem();

	UFUNCTION(BlueprintCallable, Category = "Guide Comment|Legacy")
	void HandleGuideEvent(FName EventID);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool MatchesRow(
		const FGuideCommentRow& Row,
		const FName RowName,
		const FStoryEvaluationContext& Context) const;
	EGuideCommentPlayPolicy GetEffectivePlayPolicy(const FGuideCommentRow& Row) const;
	bool EnqueueOrPresent(const FName RowName, const FGuideCommentRow& Row);
	void Present(const FName RowName, const FGuideCommentRow& Row);
	void MarkPresented(const FName RowName, const FGuideCommentRow& Row);

	TWeakObjectPtr<UPlayerHUDWidget> BoundHUD;
	TArray<FQueuedGuideComment> PendingComments;
	FName ActiveCommentID = NAME_None;
	int32 ActiveDay = 0;
	FTimerHandle HideCommentTimerHandle;
};

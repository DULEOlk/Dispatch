#pragma once

#include "CoreMinimal.h"
#include "IntroTypes.generated.h"

class USoundBase;
class UTexture2D;

USTRUCT(BlueprintType)
struct DISPATCH_API FIntroCameraBeat
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera")
	FVector2D TargetOffset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera", meta = (ClampMin = "1.0", UIMin = "1.0"))
	float TargetScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float MoveDuration = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float HoldDuration = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera", meta = (MultiLine = "true"))
	FText Caption;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera")
	TObjectPtr<USoundBase> BeatSound = nullptr;
};

USTRUCT(BlueprintType)
struct DISPATCH_API FIntroSlideData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro")
	TObjectPtr<UTexture2D> Illustration = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro", meta = (MultiLine = "true"))
	FText Caption;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro", meta = (ClampMin = "0.0", UIMin = "0.0"))
	float HoldDuration = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro")
	TObjectPtr<USoundBase> SlideSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Story|Intro|Camera")
	TArray<FIntroCameraBeat> CameraBeats;
};

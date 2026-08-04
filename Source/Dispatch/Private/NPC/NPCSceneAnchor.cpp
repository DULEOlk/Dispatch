#include "NPC/NPCSceneAnchor.h"

#include "Components/SceneComponent.h"
#include "NPC/NPCSceneSubsystem.h"

ANPCSceneAnchor::ANPCSceneAnchor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
}

void ANPCSceneAnchor::BeginPlay()
{
	Super::BeginPlay();
	if (UNPCSceneSubsystem* Scenes = GetWorld() ? GetWorld()->GetSubsystem<UNPCSceneSubsystem>() : nullptr)
	{
		Scenes->RegisterAnchor(this);
	}
}

void ANPCSceneAnchor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UNPCSceneSubsystem* Scenes = GetWorld() ? GetWorld()->GetSubsystem<UNPCSceneSubsystem>() : nullptr)
	{
		Scenes->UnregisterAnchor(this);
	}
	Super::EndPlay(EndPlayReason);
}

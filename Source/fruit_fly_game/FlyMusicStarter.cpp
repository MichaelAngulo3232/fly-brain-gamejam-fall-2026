#include "FlyMusicStarter.h"

#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "FlyMusicSubsystem.h"

AFlyMusicStarter::AFlyMusicStarter()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));   // so it can sit in the level
}

void AFlyMusicStarter::BeginPlay()
{
    Super::BeginPlay();

    if (UGameInstance* GameInstance = GetGameInstance())
    {
        if (UFlyMusicSubsystem* MusicPlayer = GameInstance->GetSubsystem<UFlyMusicSubsystem>())
        {
            MusicPlayer->PlayMusic(Music, Volume);
        }
    }
}

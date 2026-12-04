#include "FlyMusicStarter.h"

#include "Components/SceneComponent.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "FlyMusicSubsystem.h"
#include "FlySpawner.h"

AFlyMusicStarter::AFlyMusicStarter()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));   // so it can sit in the level
}

void AFlyMusicStarter::BeginPlay()
{
    Super::BeginPlay();

    PlaySong(Music);

    // in the kitchen there's a fly spawner: switch songs when the later generations arrive.
    // on the title screen there isn't one, so this does nothing there
    TActorIterator<AFlySpawner> Spawner(GetWorld());
    if (Spawner)
    {
        Spawner->OnGenerationStarted.AddUObject(this, &AFlyMusicStarter::HandleGenerationStarted);
    }
}

void AFlyMusicStarter::HandleGenerationStarted(int32 NewGeneration, int32 FlyCount)
{
    if (NewGeneration == 2 && Generation2Music)
    {
        PlaySong(Generation2Music);
    }
    else if (NewGeneration >= 3 && Generation3Music)
    {
        PlaySong(Generation3Music);
    }
}

void AFlyMusicStarter::PlaySong(USoundBase* Song)
{
    if (UGameInstance* GameInstance = GetGameInstance())
    {
        if (UFlyMusicSubsystem* MusicPlayer = GameInstance->GetSubsystem<UFlyMusicSubsystem>())
        {
            MusicPlayer->PlayMusic(Song, Volume, FadeSeconds);
        }
    }
}

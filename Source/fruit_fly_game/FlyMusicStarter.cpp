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

    // in the kitchen there's a fly spawner: switch songs when the later generations arrive and when you win.
    // on the title screen there isn't one, so this does nothing there
    TActorIterator<AFlySpawner> Spawner(GetWorld());
    if (Spawner)
    {
        Spawner->OnGenerationStarted.AddUObject(this, &AFlyMusicStarter::HandleGenerationStarted);
        Spawner->OnAllGenerationsCleared.AddUObject(this, &AFlyMusicStarter::HandleAllGenerationsCleared);
    }
}

void AFlyMusicStarter::HandleGenerationStarted(int32 NewGeneration, int32 FlyCount)
{
    // generation 1 again means the round restarted: back to the level's song
    // (if that song is already playing, the music subsystem leaves it alone)
    if (NewGeneration == 1)
    {
        PlaySong(Music);
    }
    else if (NewGeneration == 2 && Generation2Music)
    {
        PlaySong(Generation2Music);
    }
    else if (NewGeneration >= 3 && Generation3Music)
    {
        PlaySong(Generation3Music);
    }
}

void AFlyMusicStarter::HandleAllGenerationsCleared()
{
    if (WinMusic)
    {
        PlaySong(WinMusic);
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

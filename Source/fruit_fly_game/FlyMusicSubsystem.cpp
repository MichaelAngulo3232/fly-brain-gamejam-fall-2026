#include "FlyMusicSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UFlyMusicSubsystem::PlayMusic(USoundBase* Track, float Volume)
{
    if (!Track)
    {
        return;
    }

    // same song already on (we came from the title screen): don't touch it, that's the seamless part
    if (Music && Music->IsPlaying() && CurrentTrack == Track)
    {
        return;
    }

    StopMusic(0.0f);

    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    Music = UGameplayStatics::SpawnSound2D(World, Track, Volume, 1.0f, 0.0f, nullptr,
                                           true,    // keep playing through level changes
                                           false);  // keep the component around so we can check on it
    CurrentTrack = Music ? Track : nullptr;
}

void UFlyMusicSubsystem::StopMusic(float FadeOutSeconds)
{
    if (!Music)
    {
        return;
    }

    if (FadeOutSeconds > 0.0f)
    {
        Music->FadeOut(FadeOutSeconds, 0.0f);
    }
    else
    {
        Music->Stop();
    }
    Music = nullptr;
    CurrentTrack = nullptr;
}

void UFlyMusicSubsystem::Deinitialize()
{
    StopMusic(0.0f);
    Super::Deinitialize();
}

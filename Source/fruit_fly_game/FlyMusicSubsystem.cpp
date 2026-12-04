#include "FlyMusicSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UFlyMusicSubsystem::PlayMusic(USoundBase* Track, float Volume, float FadeSeconds)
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

    StopMusic(FadeSeconds);   // the old song fades out at the same time the new one fades in

    // made silent first (CreateSound2D doesn't start it), so it can fade in
    UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
    Music = UGameplayStatics::CreateSound2D(World, Track, Volume, 1.0f, 0.0f, nullptr,
                                            true,    // keep playing through level changes
                                            false);  // keep the component around so we can check on it
    if (Music)
    {
        if (FadeSeconds > 0.0f)
        {
            Music->FadeIn(FadeSeconds, 1.0f);
        }
        else
        {
            Music->Play();
        }
    }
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

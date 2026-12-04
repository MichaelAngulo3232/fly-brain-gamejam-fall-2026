// FlyMusicSubsystem: one music track for the whole game. It keeps playing when the level changes
// (title screen -> kitchen), and asking for the track that's already on does nothing, so it never restarts.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FlyMusicSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

UCLASS()
class FRUIT_FLY_GAME_API UFlyMusicSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

private:
    /** the music that's playing right now (null = none) */
    UPROPERTY()
    TObjectPtr<UAudioComponent> Music;

    /** which song Music is playing */
    UPROPERTY()
    TObjectPtr<USoundBase> CurrentTrack;

public:
    /** plays Track. if Track is already playing, it just keeps going.
     *  FadeSeconds > 0: the old song fades out while Track fades in over that long */
    UFUNCTION(BlueprintCallable, Category = "Music")
    void PlayMusic(USoundBase* Track, float Volume = 1.0f, float FadeSeconds = 0.0f);

    /** fades the music out (0 = stop right away) */
    UFUNCTION(BlueprintCallable, Category = "Music")
    void StopMusic(float FadeOutSeconds = 1.0f);

    /** game closing (or Play stopped in the editor): stop the music so it doesn't keep going */
    virtual void Deinitialize() override;
};

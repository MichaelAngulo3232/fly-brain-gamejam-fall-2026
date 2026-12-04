// FlyMusicStarter: drop one in a level and pick a song. When the level starts it asks the music subsystem
// to play it. Put the same song in the title level and the kitchen and the music flows straight through.
// In the kitchen it can also switch songs when generation 2 and 3 arrive, and when you win (crossfade).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlyMusicStarter.generated.h"

class USoundBase;

UCLASS()
class FRUIT_FLY_GAME_API AFlyMusicStarter : public AActor
{
    GENERATED_BODY()

private:
    /** new generation spawned: switch to its song */
    void HandleGenerationStarted(int32 NewGeneration, int32 FlyCount);

    /** every generation cleared: switch to the win song */
    void HandleAllGenerationsCleared();

    /** asks the music subsystem to play Song */
    void PlaySong(USoundBase* Song);

protected:
    /** the song for this level (turn on Looping in the song's own settings) */
    UPROPERTY(EditAnywhere, Category = "Music")
    TObjectPtr<USoundBase> Music;

    /** song once generation 2 arrives (empty = keep the current song) */
    UPROPERTY(EditAnywhere, Category = "Music")
    TObjectPtr<USoundBase> Generation2Music;

    /** song once generation 3 arrives (empty = keep the current song) */
    UPROPERTY(EditAnywhere, Category = "Music")
    TObjectPtr<USoundBase> Generation3Music;

    /** song once you clear every generation (empty = keep the current song) */
    UPROPERTY(EditAnywhere, Category = "Music")
    TObjectPtr<USoundBase> WinMusic;

    /** 1 = full volume */
    UPROPERTY(EditAnywhere, Category = "Music", meta = (ClampMin = "0", ClampMax = "2"))
    float Volume = 1.0f;

    /** how long songs fade in, and how long the old one fades out when they switch */
    UPROPERTY(EditAnywhere, Category = "Music", meta = (ClampMin = "0", Units = "s"))
    float FadeSeconds = 2.0f;

    virtual void BeginPlay() override;

public:
    AFlyMusicStarter();
};

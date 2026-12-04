// FlyMusicStarter: drop one in a level and pick a song. When the level starts it asks the music subsystem
// to play it. Put the same song in the title level and the kitchen and the music flows straight through.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlyMusicStarter.generated.h"

class USoundBase;

UCLASS()
class FRUIT_FLY_GAME_API AFlyMusicStarter : public AActor
{
    GENERATED_BODY()

protected:
    /** the song for this level (turn on Looping in the song's own settings) */
    UPROPERTY(EditAnywhere, Category = "Music")
    TObjectPtr<USoundBase> Music;

    /** 1 = full volume */
    UPROPERTY(EditAnywhere, Category = "Music", meta = (ClampMin = "0", ClampMax = "2"))
    float Volume = 1.0f;

    virtual void BeginPlay() override;

public:
    AFlyMusicStarter();
};

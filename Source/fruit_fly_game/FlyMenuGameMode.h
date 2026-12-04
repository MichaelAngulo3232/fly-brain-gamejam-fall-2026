// FlyMenuGameMode: rules for the title screen level. No banana, just the menu player.
// Pick it in the title level's World Settings, under GameMode Override.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FlyMenuGameMode.generated.h"

UCLASS()
class FRUIT_FLY_GAME_API AFlyMenuGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFlyMenuGameMode();
};

// FlyMenuPlayerController: the player on the title screen. Shows the main menu and gives the mouse to it.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "FlyMenuPlayerController.generated.h"

class UFlyMainMenu;

UCLASS()
class FRUIT_FLY_GAME_API AFlyMenuPlayerController : public APlayerController
{
    GENERATED_BODY()

private:
    /** the menu on screen */
    UPROPERTY()
    TObjectPtr<UFlyMainMenu> Menu;

protected:
    virtual void BeginPlay() override;
};

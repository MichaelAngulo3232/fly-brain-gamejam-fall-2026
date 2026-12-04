#include "FlyMenuGameMode.h"

#include "FlyMenuPlayerController.h"

AFlyMenuGameMode::AFlyMenuGameMode()
{
    PlayerControllerClass = AFlyMenuPlayerController::StaticClass();
    DefaultPawnClass = nullptr;   // nothing to walk around on the title screen
}

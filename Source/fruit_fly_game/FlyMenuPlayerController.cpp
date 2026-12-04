#include "FlyMenuPlayerController.h"

#include "FlyMainMenu.h"

void AFlyMenuPlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (!IsLocalPlayerController())
    {
        return;
    }

    Menu = CreateWidget<UFlyMainMenu>(this, UFlyMainMenu::StaticClass());
    if (Menu)
    {
        Menu->AddToViewport();

        // mouse is for clicking buttons here, not looking around
        SetInputMode(FInputModeUIOnly());
        SetShowMouseCursor(true);
    }
}

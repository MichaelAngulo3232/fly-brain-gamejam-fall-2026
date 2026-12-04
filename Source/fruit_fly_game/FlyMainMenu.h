// FlyMainMenu: the title screen. The menu art (T_MainMenuBackground) behind the game name, START and QUIT,
// in the HUD's lettering. Built in code, so there's no widget asset to set up. Shown by AFlyMenuPlayerController.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FlyMainMenu.generated.h"

class UButton;
class UFont;

UCLASS()
class FRUIT_FLY_GAME_API UFlyMainMenu : public UUserWidget
{
    GENERATED_BODY()

private:
    /** START: hands the mouse back to the game and loads the kitchen */
    UFUNCTION()
    void HandleStart();

    /** QUIT: closes the game */
    UFUNCTION()
    void HandleQuit();

    /** one menu button: dark rounded box, yellow edge, the word in the HUD font */
    UButton* MakeButton(const FString& Word, UFont* Font);

protected:
    /** builds the menu (runs once, when the menu is created) */
    virtual void NativeOnInitialized() override;
};

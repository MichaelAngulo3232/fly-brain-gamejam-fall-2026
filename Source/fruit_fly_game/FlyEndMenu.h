// FlyEndMenu: the menu over the kitchen, in the title screen's style. Built in code, so there's no widget asset.
//   GameOver: the last banana in the bunch spoiled -> RETRY, QUIT GAME
//   Won:      all generations cleared. it only opens when you ask (P / Esc / Options), so you can run around first
//             -> KEEP PLAYING, PLAY AGAIN, QUIT GAME
//   Paused:   P / Esc / Options during the game -> RESUME, RETRY, QUIT GAME
// The game is paused while it's up. Works with the mouse and a controller (the first button starts selected).
// Opened by ACombatPlayerController.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FlyEndMenu.generated.h"

class UButton;
class UFont;
class UTextBlock;

/** which menu it is */
enum class EFlyEndMenu : uint8
{
    GameOver,
    Won,
    Paused
};

UCLASS()
class FRUIT_FLY_GAME_API UFlyEndMenu : public UUserWidget
{
    GENERATED_BODY()

private:
    EFlyEndMenu Kind = EFlyEndMenu::Paused;

    UPROPERTY()
    TObjectPtr<UTextBlock> Title;

    UPROPERTY()
    TObjectPtr<UTextBlock> Subtitle;

    /** the buttons, top to bottom. the first one starts selected (for the controller) */
    UPROPERTY()
    TArray<TObjectPtr<UButton>> Buttons;

    /** the button the mouse was on last frame */
    TWeakObjectPtr<UButton> LastHovered;

    /** a button was pressed: ignore the rest (the level may be reloading) */
    bool bLeaving = false;

    /** RESUME / KEEP PLAYING: closes the menu, the game goes on */
    UFUNCTION()
    void HandleResume();

    /** RETRY / PLAY AGAIN: starts the kitchen over from generation 1 */
    UFUNCTION()
    void HandleRetry();

    /** QUIT GAME: closes the game */
    UFUNCTION()
    void HandleQuit();

    /** one menu button: dark rounded box, yellow edge, the word in the HUD font */
    UButton* MakeButton(const FString& Word, UFont* Font);

protected:
    /** keeps one button selected for the controller (the mouse selects what it points at) and shows it bigger */
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    /** P / Esc / Options (or B / Circle) closes it again, except the game over menu */
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

public:
    /** builds the menu for Kind, puts it on screen, pauses the game and hands the mouse / controller to it */
    void Open(EFlyEndMenu InKind, const FString& InTitle, const FString& InSubtitle);

    /** which menu it is */
    EFlyEndMenu GetKind() const { return Kind; }
};

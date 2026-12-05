// FlyGameHUDStyle: gives Beth's WBP_HUD the fruity-horror look when the game starts: Nosifer font with outlines,
// the banana-peel ripeness bar, the red hunger bar, and SPOILED / RIPE and STARVING / FULL inside the ends of the bars.
// also builds the big center messages (eggs laid, you win) in the same lettering, and renames GENERATION to GEN.
// her widget asset isn't changed. the look is in SourceArt/UI/HUD_TargetLook.png.

#pragma once

#include "CoreMinimal.h"

class UBorder;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UUserWidget;
class UVerticalBox;
class UWidget;

namespace FlyGameHUDStyle
{
    /** which center message it is. each kind has its own colors */
    enum class EAnnouncement : uint8
    {
        EggsLaid,
        Win,
        Boss,
        Spoiled,
        Cold        // the fridge: icy blue
    };

    /** restyles the HUD. needs the kit imported into Content/FlyGame/UI/Style (font + T_RipenessFill + T_HungerFill) */
    void Apply(UUserWidget* HUD);

    /** adds the big center message (a title with a smaller line under it) to the HUD, hidden for now.
     *  HeightOnScreen: 0 = top of the screen, 1 = bottom. returns null if WBP_HUD has no Canvas Panel */
    UVerticalBox* MakeAnnouncement(UUserWidget* HUD, float TitleSize, float SubtitleSize, float HeightOnScreen);

    /** puts new words in the center message, in that kind's colors. an empty Subtitle hides the second line */
    void SetAnnouncement(UVerticalBox* Box, EAnnouncement Kind, const FString& Title, const FString& Subtitle);

    /** the GEN title and the generation number (TXT_Generation) in WBP_HUD, so they can pop up and fade.
     *  call it before MakeAnnouncement, the center messages have the word GENERATION in them too */
    TArray<UWidget*> FindGenerationWidgets(UUserWidget* HUD);

    /** moves Beth's brain picture (WBP_BrainView) and its mood line (TXT_BrainMood) to the top right corner,
     *  Scale times the size she made it (the mood word too), Margin from the edges, inside a frame (OutFrame) that's invisible
     *  until something lights it (the hit flash). a small specimen tag sits in the picture's empty spots:
     *  the fly's kind top left (OutKindLabel), its neuron count bottom center (OutNeuronsLabel), TagScale times the normal size.
     *  returns the brain picture (null if none) */
    UUserWidget* PlaceBrainView(UUserWidget* HUD, float Scale, float Margin, float TagScale, UBorder*& OutFrame,
        UTextBlock*& OutKindLabel, UTextBlock*& OutNeuronsLabel);

    /** a layer on top of Beth's brain picture, the same size and spot as her T_BrainBase, for a live picture of every
     *  neuron (the boss's brain). hidden until there's a picture to show. null if her widget has no BrainOverlay */
    UImage* AddLiveBrainLayer(UUserWidget* BrainView);

    /** the banana's lives: a bunch of Count bananas (T_BananaLife, Will's banana model) fanned out from one stem,
     *  Spread degrees apart. if WBP_HUD has a box named BananaBunchSpot (placed in its Designer), the bunch goes in that
     *  box at its height and the box is hidden; else right after the word RIPENESS, level with it.
     *  IconSize = one banana's height. returns the bananas, back to front */
    TArray<UImage*> MakeBananaBunch(UUserWidget* HUD, int32 Count, float IconSize, float Spread);

    /** a small line of text at the bottom middle of the screen, hidden for now (e.g. how to open the menu after the win) */
    UTextBlock* MakeHint(UUserWidget* HUD, float Size);

    /** the swarm kill counter: the squashed fly icon (T_FlyKill) and "0/0", just under the hunger bar.
     *  IconSize = icon height in pixels. returns the number text, to update */
    UTextBlock* MakeKillCounter(UUserWidget* HUD, float IconSize);

    /** the salt gun's crosshair: four white ticks with dark edges and a dot, in the middle of the screen
     *  (where the gun shoots: it aims at whatever is under the middle of the screen). hidden for now */
    UCanvasPanel* MakeCrosshair(UUserWidget* HUD);
}

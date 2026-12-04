// FlyEndMenu.cpp

#include "FlyEndMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
    FLinearColor EndMenuHex(const TCHAR* Code)
    {
        return FLinearColor(FColor::FromHex(Code));
    }

    /** HUD font (or the default one if the kit isn't imported) at Size, with the dark outline (same as the title screen) */
    void EndMenuText(UTextBlock* Text, UFont* Font, float Size, const TCHAR* Color)
    {
        FSlateFontInfo Info = Font ? FSlateFontInfo(Font, Size) : Text->GetFont();
        Info.Size = Size;
        Info.OutlineSettings.OutlineSize = 2;
        Info.OutlineSettings.OutlineColor = EndMenuHex(TEXT("1C120C"));
        Text->SetFont(Info);
        Text->SetColorAndOpacity(FSlateColor(EndMenuHex(Color)));
    }

    /** rounded box in Fill with a yellow edge (Edge thick when the button is selected) */
    FSlateBrush EndMenuBox(const TCHAR* Fill, float Edge)
    {
        FSlateBrush Brush;
        Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
        Brush.TintColor = FSlateColor(EndMenuHex(Fill));
        Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
        Brush.OutlineSettings.Color = FSlateColor(EndMenuHex(TEXT("F5CD3C")));
        Brush.OutlineSettings.Width = Edge;
        return Brush;
    }
}

void UFlyEndMenu::Open(EFlyEndMenu InKind, const FString& InTitle, const FString& InSubtitle)
{
    Kind = InKind;
    APlayerController* Player = GetOwningPlayer();
    if (!WidgetTree || !Player)
    {
        return;
    }

    UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/FlyGame/UI/Style/Nosifer_Regular_Font.Nosifer_Regular_Font"));

    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
    WidgetTree->RootWidget = Root;

    // the kitchen stays visible behind a dark veil (solid for the game over)
    UBorder* Veil = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Veil"));
    FLinearColor VeilColor = EndMenuHex(TEXT("1C120C"));
    VeilColor.A = Kind == EFlyEndMenu::GameOver ? 0.88f : 0.7f;
    Veil->SetBrushColor(VeilColor);
    UCanvasPanelSlot* VeilSlot = Root->AddChildToCanvas(Veil);
    VeilSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    VeilSlot->SetOffsets(FMargin(0.f));

    UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
    UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
    ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
    ColumnSlot->SetAlignment(FVector2D(0.5, 0.5));
    ColumnSlot->SetAutoSize(true);

    // title in the same colors as the center messages: red for the game over, yellow for the win
    const TCHAR* TitleColor = Kind == EFlyEndMenu::GameOver ? TEXT("D63E2C") : (Kind == EFlyEndMenu::Won ? TEXT("F5CD3C") : TEXT("E1DCCD"));
    Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
    Title->SetText(FText::FromString(InTitle));
    Title->SetJustification(ETextJustify::Center);
    EndMenuText(Title, Font, 58.f, TitleColor);
    UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Title);
    TitleSlot->SetHorizontalAlignment(HAlign_Center);
    TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, InSubtitle.IsEmpty() ? 44.f : 10.f));

    if (!InSubtitle.IsEmpty())
    {
        Subtitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Subtitle"));
        Subtitle->SetText(FText::FromString(InSubtitle));
        Subtitle->SetJustification(ETextJustify::Center);
        EndMenuText(Subtitle, Font, 22.f, TEXT("F2EBD9"));
        UVerticalBoxSlot* SubtitleSlot = Column->AddChildToVerticalBox(Subtitle);
        SubtitleSlot->SetHorizontalAlignment(HAlign_Center);
        SubtitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 44.f));
    }

    // the buttons for this kind of menu
    auto AddButton = [this, Column, Font](const TCHAR* Word)
    {
        UButton* Button = MakeButton(Word, Font);
        UVerticalBoxSlot* ButtonSlot = Column->AddChildToVerticalBox(Button);
        ButtonSlot->SetHorizontalAlignment(HAlign_Center);
        ButtonSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
        Buttons.Add(Button);
        return Button;
    };
    if (Kind != EFlyEndMenu::GameOver)
    {
        AddButton(Kind == EFlyEndMenu::Won ? TEXT("KEEP PLAYING") : TEXT("RESUME"))->OnClicked.AddDynamic(this, &UFlyEndMenu::HandleResume);
    }
    AddButton(Kind == EFlyEndMenu::Won ? TEXT("PLAY AGAIN") : TEXT("RETRY"))->OnClicked.AddDynamic(this, &UFlyEndMenu::HandleRetry);
    AddButton(TEXT("QUIT GAME"))->OnClicked.AddDynamic(this, &UFlyEndMenu::HandleQuit);

    // on screen, game paused, mouse and controller go to the menu
    SetIsFocusable(true);
    AddToViewport(50);
    Player->SetPause(true);
    FInputModeUIOnly Mode;
    Mode.SetWidgetToFocus(Buttons[0]->TakeWidget());
    Player->SetInputMode(Mode);
    Player->SetShowMouseCursor(true);
}

UButton* UFlyEndMenu::MakeButton(const FString& Word, UFont* Font)
{
    UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

    FButtonStyle Style = Button->GetStyle();
    Style.SetNormal(EndMenuBox(TEXT("3C2D23"), 2.f));
    Style.SetHovered(EndMenuBox(TEXT("5A4434"), 4.f));    // lighter, thicker edge under the mouse or when selected
    Style.SetPressed(EndMenuBox(TEXT("2A1F18"), 4.f));
    Style.SetNormalPadding(FMargin(56.f, 14.f));
    Style.SetPressedPadding(FMargin(56.f, 16.f, 56.f, 12.f));
    Button->SetStyle(Style);

    UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
    Label->SetText(FText::FromString(Word));
    EndMenuText(Label, Font, 28.f, TEXT("F2EBD9"));
    Button->AddChild(Label);
    return Button;
}

void UFlyEndMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    APlayerController* Player = GetOwningPlayer();
    if (bLeaving || !Player || Buttons.Num() == 0)
    {
        return;
    }

    UButton* Selected = nullptr;
    UButton* Hovered = nullptr;
    for (UButton* Button : Buttons)
    {
        Selected = (!Selected && Button->HasUserFocus(Player)) ? Button : Selected;
        Hovered = (!Hovered && Button->IsHovered()) ? Button : Hovered;
    }

    // only while the game has focus. in the editor, clicking another panel mustn't get pulled back here
    UGameViewportClient* GameViewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
    const bool bGameHasFocus = Selected || (GameViewport && GameViewport->Viewport && GameViewport->Viewport->HasFocus());
    if (bGameHasFocus)
    {
        if (Hovered && Hovered != LastHovered.Get())
        {
            // pointing the mouse at a button selects it, so the mouse and the controller agree.
            // only when the mouse moves onto a new button: a mouse resting on one mustn't undo the D-pad
            Hovered->SetUserFocus(Player);
            Selected = Hovered;
        }
        else if (!Selected)
        {
            // nothing selected (just opened, or a click on the background): select the first button,
            // so the controller always has something for X / A to press
            Buttons[0]->SetUserFocus(Player);
            Selected = Buttons[0];
        }
    }
    LastHovered = Hovered;

    // the selected button a bit bigger
    for (UButton* Button : Buttons)
    {
        const float Scale = Button == Selected ? 1.1f : 1.f;
        if (Button->GetRenderTransform().Scale.X != Scale)
        {
            Button->SetRenderScale(FVector2D(Scale, Scale));
        }
    }
}

void UFlyEndMenu::HandleResume()
{
    bLeaving = true;
    if (APlayerController* Player = GetOwningPlayer())
    {
        Player->SetPause(false);
        Player->SetInputMode(FInputModeGameOnly());
        Player->SetShowMouseCursor(false);
    }
    RemoveFromParent();
}

void UFlyEndMenu::HandleRetry()
{
    bLeaving = true;
    if (APlayerController* Player = GetOwningPlayer())
    {
        Player->SetPause(false);
        Player->SetInputMode(FInputModeGameOnly());
        Player->SetShowMouseCursor(false);
    }
    // the same level again, from the start
    UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void UFlyEndMenu::HandleQuit()
{
    bLeaving = true;
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

FReply UFlyEndMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    const bool bCloseKey = Key == EKeys::P || Key == EKeys::Escape || Key == EKeys::Gamepad_Special_Right
        || Key == EKeys::Gamepad_FaceButton_Right;
    if (bCloseKey && Kind != EFlyEndMenu::GameOver)
    {
        HandleResume();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

#include "FlyMainMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
    // PLACEHOLDER: put the real game name here
    const TCHAR* MenuTitle = TEXT("FRUIT FLY GAME");

    // the level START opens
    const TCHAR* MenuLevel = TEXT("/Game/FlyGame/Maps/Lvl_Kitchen");

    FLinearColor MenuHex(const TCHAR* Code)
    {
        return FLinearColor(FColor::FromHex(Code));
    }

    /** HUD font (or the default one if the kit isn't imported) at Size, with the dark outline */
    void MenuText(UTextBlock* Text, UFont* Font, float Size, const TCHAR* Color)
    {
        FSlateFontInfo Info = Font ? FSlateFontInfo(Font, Size) : Text->GetFont();
        Info.Size = Size;
        Info.OutlineSettings.OutlineSize = 2;
        Info.OutlineSettings.OutlineColor = MenuHex(TEXT("1C120C"));
        Text->SetFont(Info);
        Text->SetColorAndOpacity(FSlateColor(MenuHex(Color)));
    }

    /** rounded box in Fill, with a thin yellow edge */
    FSlateBrush MenuBox(const TCHAR* Fill)
    {
        FSlateBrush Brush;
        Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
        Brush.TintColor = FSlateColor(MenuHex(Fill));
        Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
        Brush.OutlineSettings.Color = FSlateColor(MenuHex(TEXT("F5CD3C")));
        Brush.OutlineSettings.Width = 2.f;
        return Brush;
    }
}

void UFlyMainMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (!WidgetTree || WidgetTree->RootWidget)
    {
        return;   // already built
    }

    // the HUD's font (FlyHUD). if it isn't there, the menu uses the default font
    UFont* Font = LoadObject<UFont>(nullptr, TEXT("/Game/FlyGame/UI/Style/Nosifer_Regular_Font.Nosifer_Regular_Font"));

    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
    WidgetTree->RootWidget = Root;

    // dark background over the whole screen
    UBorder* Backdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("Backdrop"));
    Backdrop->SetBrushColor(MenuHex(TEXT("1C120C")));
    UCanvasPanelSlot* BackdropSlot = Root->AddChildToCanvas(Backdrop);
    BackdropSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
    BackdropSlot->SetOffsets(FMargin(0.f));

    // the name and the buttons, stacked in the middle of the screen
    UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("Column"));
    UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
    ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
    ColumnSlot->SetAlignment(FVector2D(0.5, 0.5));
    ColumnSlot->SetAutoSize(true);

    UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Title"));
    Title->SetText(FText::FromString(MenuTitle));
    Title->SetJustification(ETextJustify::Center);
    MenuText(Title, Font, 64.f, TEXT("F5CD3C"));
    UVerticalBoxSlot* TitleSlot = Column->AddChildToVerticalBox(Title);
    TitleSlot->SetHorizontalAlignment(HAlign_Center);
    TitleSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 56.f));

    UButton* Start = MakeButton(TEXT("START"), Font);
    Start->OnClicked.AddDynamic(this, &UFlyMainMenu::HandleStart);
    UVerticalBoxSlot* StartSlot = Column->AddChildToVerticalBox(Start);
    StartSlot->SetHorizontalAlignment(HAlign_Center);
    StartSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));

    UButton* Quit = MakeButton(TEXT("QUIT"), Font);
    Quit->OnClicked.AddDynamic(this, &UFlyMainMenu::HandleQuit);
    UVerticalBoxSlot* QuitSlot = Column->AddChildToVerticalBox(Quit);
    QuitSlot->SetHorizontalAlignment(HAlign_Center);
}

UButton* UFlyMainMenu::MakeButton(const FString& Word, UFont* Font)
{
    UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

    FButtonStyle Style = Button->GetStyle();
    Style.SetNormal(MenuBox(TEXT("3C2D23")));
    Style.SetHovered(MenuBox(TEXT("5A4434")));   // a bit lighter under the mouse
    Style.SetPressed(MenuBox(TEXT("2A1F18")));   // a bit darker when clicked
    Style.SetNormalPadding(FMargin(56.f, 14.f));
    Style.SetPressedPadding(FMargin(56.f, 16.f, 56.f, 12.f));   // the word dips a little when pressed
    Button->SetStyle(Style);

    UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
    Label->SetText(FText::FromString(Word));
    MenuText(Label, Font, 28.f, TEXT("F2EBD9"));
    Button->AddChild(Label);
    return Button;
}

void UFlyMainMenu::HandleStart()
{
    // the menu took the mouse for clicking. give it back so the banana can look around in the kitchen
    if (APlayerController* Player = GetOwningPlayer())
    {
        Player->SetInputMode(FInputModeGameOnly());
        Player->SetShowMouseCursor(false);
    }
    UGameplayStatics::OpenLevel(this, FName(MenuLevel));
}

void UFlyMainMenu::HandleQuit()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

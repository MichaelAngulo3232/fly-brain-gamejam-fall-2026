// FlyGameHUDStyle.cpp

#include "FlyGameHUDStyle.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "fruit_fly_game.h"

namespace
{
    const FName StyleFolder(TEXT("/Game/FlyGame/UI/Style"));

    // colors from the mockup, as hex like Unreal's color picker
    FLinearColor Hex(const TCHAR* Code) { return FLinearColor(FColor::FromHex(Code)); }

    /** the Font asset made when the .ttf was imported (whatever it got named) */
    UFont* FindFont()
    {
        IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
        TArray<FAssetData> Assets;
        Registry.GetAssetsByPath(StyleFolder, Assets, true);
        for (const FAssetData& Asset : Assets)
        {
            if (Asset.IsInstanceOf(UFont::StaticClass()))
            {
                return Cast<UFont>(Asset.GetAsset());
            }
        }
        return nullptr;
    }

    /** a lab-label font (Courier Prime) by name, e.g. CourierPrime_Bold. kept in its own folder (UI/Fonts),
        so FindFont never mixes it up with the HUD font */
    UFont* FindLabelFont(const TCHAR* NamePart)
    {
        IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
        TArray<FAssetData> Assets;
        Registry.GetAssetsByPath(FName(TEXT("/Game/FlyGame/UI/Fonts")), Assets, true);
        for (const FAssetData& Asset : Assets)
        {
            if (Asset.IsInstanceOf(UFont::StaticClass()) && Asset.AssetName.ToString().Contains(NamePart))
            {
                return Cast<UFont>(Asset.GetAsset());
            }
        }
        return nullptr;
    }

    UTexture2D* FindArt(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("%s/%s.%s"), *StyleFolder.ToString(), Name, Name);
        return LoadObject<UTexture2D>(nullptr, *Path);
    }

    /** Nosifer at the size Beth picked, with a dark outline so it reads on anything */
    void StyleText(UTextBlock* Text, UFont* Font, const FLinearColor& Color, float Size = 0.f)
    {
        FSlateFontInfo Info(Font, Size > 0.f ? Size : Text->GetFont().Size);
        Info.OutlineSettings.OutlineSize = 2;
        Info.OutlineSettings.OutlineColor = Hex(TEXT("1C120C"));
        Text->SetFont(Info);
        Text->SetColorAndOpacity(FSlateColor(Color));
    }

    /** rounded bar: dark track with a dark outline, filled with the hand-drawn bar art */
    void StyleBar(UProgressBar* Bar, UTexture2D* Art)
    {
        FProgressBarStyle Style = Bar->GetWidgetStyle();

        Style.BackgroundImage = FSlateBrush();
        Style.BackgroundImage.TintColor = FSlateColor(Hex(TEXT("3C2D23")));
        Style.BackgroundImage.DrawAs = ESlateBrushDrawType::RoundedBox;
        Style.BackgroundImage.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
        Style.BackgroundImage.OutlineSettings.Color = FSlateColor(Hex(TEXT("1C120C")));
        Style.BackgroundImage.OutlineSettings.Width = 3.f;

        Style.FillImage = FSlateBrush();
        Style.FillImage.SetResourceObject(Art);
        Style.FillImage.ImageSize = FVector2D(static_cast<double>(Art->GetSizeX()), static_cast<double>(Art->GetSizeY()));
        Style.FillImage.TintColor = FSlateColor(FLinearColor::White);
        Style.FillImage.DrawAs = ESlateBrushDrawType::RoundedBox;
        Style.FillImage.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
        Style.FillImage.OutlineSettings.Width = 0.f;

        Bar->SetWidgetStyle(Style);
        Bar->SetFillColorAndOpacity(FLinearColor::White);   // white = the art's real colors
    }

    /** small labels inside the two ends of a bar, so they never bump into Beth's titles */
    void AddEndLabels(UUserWidget* HUD, UProgressBar* Bar, UFont* Font, const TCHAR* Left, const TCHAR* Right)
    {
        UCanvasPanel* Canvas = Cast<UCanvasPanel>(Bar->GetParent());
        UCanvasPanelSlot* BarSlot = Cast<UCanvasPanelSlot>(Bar->Slot);
        if (!Canvas || !BarSlot)
        {
            return;
        }
        const FAnchors Anchors = BarSlot->GetAnchors();
        if (Anchors.Minimum != Anchors.Maximum)
        {
            return;   // stretched bar, skip
        }

        const FVector2D Size = BarSlot->GetSize();
        const FVector2D TopLeft = BarSlot->GetPosition() - BarSlot->GetAlignment() * Size;
        const float LabelSize = FMath::Clamp(static_cast<float>(Size.Y) * 0.5f, 9.f, 16.f);
        for (int32 Side = 0; Side < 2; ++Side)
        {
            UTextBlock* Label = HUD->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
            Label->SetText(FText::FromString(Side == 0 ? Left : Right));
            StyleText(Label, Font, Hex(TEXT("F2EBD9")), LabelSize);

            UCanvasPanelSlot* LabelSlot = Canvas->AddChildToCanvas(Label);
            LabelSlot->SetAnchors(Anchors);
            LabelSlot->SetAutoSize(true);
            LabelSlot->SetZOrder(BarSlot->GetZOrder() + 1);
            LabelSlot->SetAlignment(FVector2D(Side == 0 ? 0.0 : 1.0, 0.5));
            LabelSlot->SetPosition(TopLeft + FVector2D(Side == 0 ? 10.0 : Size.X - 10.0, Size.Y * 0.5));
        }
    }

    /** puts the GEN word and its number (TXT_Generation) in one row, at the spot GEN has in the designer.
        separately they drift apart on other screen sizes; in one row the number always sits right after GEN.
        to move them, move GEN in WBP_HUD: the number follows */
    void HUDGlueGenNumber(UUserWidget* HUD)
    {
        UTextBlock* Word = nullptr;
        UTextBlock* Number = nullptr;
        HUD->WidgetTree->ForEachWidget([&Word, &Number](UWidget* Widget)
        {
            if (UTextBlock* Text = Cast<UTextBlock>(Widget))
            {
                if (Text->GetFName() == TEXT("TXT_Generation"))
                {
                    Number = Text;
                }
                else if (Text->GetText().ToString().TrimStartAndEnd().ToUpper() == TEXT("GEN"))
                {
                    Word = Text;
                }
            }
        });

        UCanvasPanelSlot* WordSlot = Word ? Cast<UCanvasPanelSlot>(Word->Slot) : nullptr;
        UCanvasPanel* Canvas = WordSlot ? Cast<UCanvasPanel>(Word->GetParent()) : nullptr;
        if (!Number || !Canvas)
        {
            return;   // not the layout we expect (or already in a row): leave it alone
        }

        // remember where GEN was put, before taking it out
        const FAnchorData Layout = WordSlot->GetLayout();
        const int32 ZOrder = WordSlot->GetZOrder();

        Word->RemoveFromParent();
        Number->RemoveFromParent();

        UHorizontalBox* Row = HUD->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
        UCanvasPanelSlot* RowSlot = Canvas->AddChildToCanvas(Row);
        RowSlot->SetLayout(Layout);
        RowSlot->SetAutoSize(true);   // exactly as wide as "GEN 1"
        RowSlot->SetZOrder(ZOrder);

        UHorizontalBoxSlot* WordInRow = Row->AddChildToHorizontalBox(Word);
        WordInRow->SetVerticalAlignment(VAlign_Center);

        UHorizontalBoxSlot* NumberInRow = Row->AddChildToHorizontalBox(Number);
        NumberInRow->SetVerticalAlignment(VAlign_Center);
        NumberInRow->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));   // small gap after GEN

        // same size as the word, so it reads "GEN 1"
        FSlateFontInfo NumberFont = Number->GetFont();
        NumberFont.Size = Word->GetFont().Size;
        Number->SetFont(NumberFont);
    }
}

void FlyGameHUDStyle::Apply(UUserWidget* HUD)
{
    if (!HUD || !HUD->WidgetTree)
    {
        return;
    }

    UFont* Font = FindFont();
    UTexture2D* RipenessArt = FindArt(TEXT("T_RipenessFill"));
    UTexture2D* HungerArt = FindArt(TEXT("T_HungerFill"));
    UProgressBar* RipenessBar = Cast<UProgressBar>(HUD->GetWidgetFromName(TEXT("PB_Ripeness")));
    UProgressBar* HungerBar = Cast<UProgressBar>(HUD->GetWidgetFromName(TEXT("PB_Hunger")));

    UE_LOG(Logfruit_fly_game, Warning, TEXT("HUD style: font %s, ripeness art %s, hunger art %s, bars %s"),
        Font ? TEXT("found") : TEXT("MISSING"), RipenessArt ? TEXT("found") : TEXT("MISSING"),
        HungerArt ? TEXT("found") : TEXT("MISSING"), (RipenessBar && HungerBar) ? TEXT("found") : TEXT("MISSING"));

    // kit not imported yet: leave Beth's HUD exactly as it is, and say what to do
    if (!Font || !RipenessArt || !HungerArt)
    {
        if (GEngine)
        {
            GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Orange,
                TEXT("HUD kit not imported yet: run tools/import_hud_kit.py in the Cmd box, click Yes on the font"));
        }
        return;
    }

    if (RipenessBar)
    {
        StyleBar(RipenessBar, RipenessArt);
    }
    if (HungerBar)
    {
        StyleBar(HungerBar, HungerArt);
    }

    // Beth's texts keep her sizes and spots, they just get the new font and colors
    TArray<UTextBlock*> Texts;
    HUD->WidgetTree->ForEachWidget([&Texts](UWidget* Widget)
    {
        if (UTextBlock* Text = Cast<UTextBlock>(Widget))
        {
            Texts.Add(Text);
        }
    });

    for (UTextBlock* Text : Texts)
    {
        const FString Words = Text->GetText().ToString().TrimStartAndEnd().ToUpper();
        if (Text->GetFName() == TEXT("TXT_Generation"))
        {
            StyleText(Text, Font, Hex(TEXT("82BE3C")));   // the green number
        }
        else if (Words.Contains(TEXT("RIPENESS")))
        {
            StyleText(Text, Font, Hex(TEXT("F5CD3C")));
        }
        else if (Words.Contains(TEXT("HUNGER")))
        {
            Text->SetText(FText::FromString(TEXT("SWARM HUNGER")));   // it's the flies' hunger, not the banana's
            StyleText(Text, Font, Hex(TEXT("D63E2C")));
        }
        else
        {
            if (Words == TEXT("GENERATION"))
            {
                Text->SetText(FText::FromString(TEXT("GEN")));   // shorter, fits a small corner spot
            }
            StyleText(Text, Font, Hex(TEXT("E1DCCD")));    // GEN and anything else
        }
    }

    if (RipenessBar)
    {
        AddEndLabels(HUD, RipenessBar, Font, TEXT("SPOILED"), TEXT("RIPE"));      // full bar = ripe, drains left
    }
    if (HungerBar)
    {
        AddEndLabels(HUD, HungerBar, Font, TEXT("STARVING"), TEXT("FULL"));      // empty bar = starving, fills right
    }

    HUDGlueGenNumber(HUD);   // after the GENERATION -> GEN rename above, so it finds "GEN"
}

UVerticalBox* FlyGameHUDStyle::MakeAnnouncement(UUserWidget* HUD, float TitleSize, float SubtitleSize, float HeightOnScreen)
{
    if (!HUD || !HUD->WidgetTree)
    {
        return nullptr;
    }

    // the full-screen canvas: WBP_HUD's top widget, or else the first canvas inside it
    UCanvasPanel* Canvas = Cast<UCanvasPanel>(HUD->WidgetTree->RootWidget);
    if (!Canvas)
    {
        HUD->WidgetTree->ForEachWidget([&Canvas](UWidget* Widget)
        {
            if (!Canvas)
            {
                Canvas = Cast<UCanvasPanel>(Widget);
            }
        });
    }
    if (!Canvas)
    {
        UE_LOG(Logfruit_fly_game, Warning, TEXT("HUD messages: WBP_HUD has no Canvas Panel, so no center messages"));
        return nullptr;
    }

    // a title and a smaller line under it, both centered, same lettering and outline as the rest of the HUD
    UFont* Font = FindFont();
    UVerticalBox* Box = HUD->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
    const float Sizes[] = { TitleSize, SubtitleSize };
    for (const float Size : Sizes)
    {
        UTextBlock* Text = HUD->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
        Text->SetJustification(ETextJustify::Center);
        if (Font)
        {
            StyleText(Text, Font, Hex(TEXT("F2EBD9")), Size);
        }
        else
        {
            FSlateFontInfo Info = Text->GetFont();   // kit not imported: default font, right size
            Info.Size = Size;
            Text->SetFont(Info);
        }
        UVerticalBoxSlot* TextSlot = Box->AddChildToVerticalBox(Text);
        TextSlot->SetHorizontalAlignment(HAlign_Center);
    }

    // middle of the screen, on top of everything, sized to the words
    UCanvasPanelSlot* BoxSlot = Canvas->AddChildToCanvas(Box);
    BoxSlot->SetAnchors(FAnchors(0.5f, HeightOnScreen));
    BoxSlot->SetAlignment(FVector2D(0.5, 0.5));
    BoxSlot->SetPosition(FVector2D::ZeroVector);
    BoxSlot->SetAutoSize(true);
    BoxSlot->SetZOrder(100);

    Box->SetRenderTransformPivot(FVector2D(0.5, 0.5));   // pops from its center
    Box->SetVisibility(ESlateVisibility::Collapsed);
    return Box;
}

void FlyGameHUDStyle::SetAnnouncement(UVerticalBox* Box, EAnnouncement Kind, const FString& Title, const FString& Subtitle)
{
    if (!Box || Box->GetChildrenCount() < 2)
    {
        return;
    }
    UTextBlock* TitleText = Cast<UTextBlock>(Box->GetChildAt(0));
    UTextBlock* SubtitleText = Cast<UTextBlock>(Box->GetChildAt(1));
    if (!TitleText || !SubtitleText)
    {
        return;
    }

    // same colors as the HUD: red like SWARM HUNGER, cream like GEN, yellow like RIPENESS, green like the number
    FLinearColor TitleColor = Hex(TEXT("E1DCCD"));
    FLinearColor SubtitleColor = Hex(TEXT("F2EBD9"));
    switch (Kind)
    {
    case EAnnouncement::EggsLaid:
        TitleColor = Hex(TEXT("D63E2C"));
        SubtitleColor = Hex(TEXT("F2EBD9"));
        break;
    case EAnnouncement::Win:
        TitleColor = Hex(TEXT("F5CD3C"));
        SubtitleColor = Hex(TEXT("82BE3C"));
        break;
    case EAnnouncement::Boss:
        TitleColor = Hex(TEXT("FF3D5A"));    // the boss's eye color
        SubtitleColor = Hex(TEXT("F2EBD9"));
        break;
    case EAnnouncement::Spoiled:
        TitleColor = Hex(TEXT("8C5A2E"));    // spoiled-banana brown, like the SPOILED end of the ripeness bar
        SubtitleColor = Hex(TEXT("F5CD3C"));
        break;
    case EAnnouncement::Cold:
        TitleColor = Hex(TEXT("8FD3FF"));    // fridge-light blue
        SubtitleColor = Hex(TEXT("F2EBD9"));
        break;
    }

    TitleText->SetText(FText::FromString(Title));
    TitleText->SetColorAndOpacity(FSlateColor(TitleColor));
    SubtitleText->SetText(FText::FromString(Subtitle));
    SubtitleText->SetColorAndOpacity(FSlateColor(SubtitleColor));
    SubtitleText->SetVisibility(Subtitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

TArray<UWidget*> FlyGameHUDStyle::FindGenerationWidgets(UUserWidget* HUD)
{
    TArray<UWidget*> Found;
    if (!HUD || !HUD->WidgetTree)
    {
        return Found;
    }
    HUD->WidgetTree->ForEachWidget([&Found](UWidget* Widget)
    {
        if (const UTextBlock* Text = Cast<UTextBlock>(Widget))
        {
            const FString Words = Text->GetText().ToString().TrimStartAndEnd().ToUpper();
            if (Text->GetFName() == TEXT("TXT_Generation") || Words == TEXT("GEN") || Words == TEXT("GENERATION"))
            {
                Found.Add(Widget);
            }
        }
    });
    return Found;
}

UUserWidget* FlyGameHUDStyle::PlaceBrainView(UUserWidget* HUD, float Scale, float Margin, float TagScale, UBorder*& OutFrame,
    UTextBlock*& OutKindLabel, UTextBlock*& OutNeuronsLabel)
{
    OutFrame = nullptr;
    OutKindLabel = nullptr;
    OutNeuronsLabel = nullptr;
    if (!HUD || !HUD->WidgetTree)
    {
        return nullptr;
    }

    // Beth's brain picture is its own widget (WBP_BrainView) placed in WBP_HUD
    UUserWidget* BrainView = nullptr;
    HUD->WidgetTree->ForEachWidget([&BrainView](UWidget* Widget)
    {
        UUserWidget* Inner = Cast<UUserWidget>(Widget);
        if (!BrainView && Inner && Inner->GetClass()->GetName().StartsWith(TEXT("WBP_BrainView")))
        {
            BrainView = Inner;
        }
    });
    UCanvasPanel* Root = Cast<UCanvasPanel>(HUD->GetRootWidget());
    if (!BrainView || !Root)
    {
        return BrainView;   // nothing to move (or nowhere to put it): leave her layout alone
    }

    // the size she gave it, scaled. her art is 640 x 340, used if her spot sizes itself to the content
    FVector2D Size(320.0, 170.0);
    if (const UCanvasPanelSlot* OldSlot = Cast<UCanvasPanelSlot>(BrainView->Slot))
    {
        if (!OldSlot->GetAutoSize() && OldSlot->GetSize().X > 1.0 && OldSlot->GetSize().Y > 1.0)
        {
            Size = OldSlot->GetSize();
        }
    }
    Size *= Scale;

    UTextBlock* Mood = Cast<UTextBlock>(HUD->GetWidgetFromName(TEXT("TXT_BrainMood")));
    BrainView->RemoveFromParent();
    if (Mood)
    {
        Mood->RemoveFromParent();
    }

    // top right corner: a column with the picture, and the mood word under it
    UVerticalBox* Column = HUD->WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
    UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
    ColumnSlot->SetAnchors(FAnchors(1.f, 0.f));
    ColumnSlot->SetAlignment(FVector2D(1.0, 0.0));
    ColumnSlot->SetPosition(FVector2D(-Margin, Margin));
    ColumnSlot->SetAutoSize(true);

    // the frame around the picture: a rounded box, see-through until the hit flash colors it.
    // it sits behind and around the brain, so game effects never touch the brain picture itself
    FSlateBrush FrameBrush;
    FrameBrush.DrawAs = ESlateBrushDrawType::RoundedBox;
    FrameBrush.TintColor = FSlateColor(FLinearColor::White);
    FrameBrush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
    FrameBrush.OutlineSettings.CornerRadii = FVector4(10.0, 10.0, 10.0, 10.0);
    FrameBrush.OutlineSettings.Width = 3.f;
    FrameBrush.OutlineSettings.Color = FSlateColor(FLinearColor::White);
    UBorder* Frame = HUD->WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
    Frame->SetBrush(FrameBrush);
    Frame->SetBrushColor(FLinearColor::Transparent);
    Frame->SetPadding(FMargin(6.f));
    Frame->SetHorizontalAlignment(HAlign_Fill);
    Frame->SetVerticalAlignment(VAlign_Fill);

    // the picture: exactly Size, whatever size her images are inside (the scale box shrinks them to fit)
    USizeBox* PictureSize = HUD->WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
    PictureSize->SetWidthOverride(static_cast<float>(Size.X));
    PictureSize->SetHeightOverride(static_cast<float>(Size.Y));
    UScaleBox* Fit = HUD->WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
    Fit->SetStretch(EStretch::ScaleToFit);
    Fit->AddChild(BrainView);
    PictureSize->AddChild(Fit);

    // specimen tag, like a typed lab label: the kind of fly in the top left corner (bold), its neuron count
    // centered along the bottom edge. sized to the picture. measured on the art: the top ~12% and the bottom ~9%
    // under the brain are empty, so the tag never covers any of the brain (up to Tag Scale 1.2)
    UFont* KindFont = FindLabelFont(TEXT("CourierPrime_Bold"));
    UFont* CountFont = FindLabelFont(TEXT("CourierPrime_Regular"));
    if (!KindFont)
    {
        KindFont = CountFont ? CountFont : FindFont();   // the HUD font until the lab fonts are imported
    }
    if (!CountFont)
    {
        CountFont = KindFont;
    }
    auto MakeTagLine = [&](UFont* LineFont, float FontSize, float Opacity)
    {
        UTextBlock* Line = HUD->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
        if (LineFont)
        {
            Line->SetFont(FSlateFontInfo(LineFont, FontSize));
        }
        Line->SetColorAndOpacity(FSlateColor(Hex(TEXT("F2EBD9"))));
        Line->SetRenderOpacity(Opacity);
        return Line;
    };
    const float TagSize = static_cast<float>(Size.Y) * FMath::Clamp(TagScale, 0.3f, 1.2f);
    const float KindPoints = FMath::Max(TagSize * 0.066f, 3.f);
    const float CountPoints = FMath::Max(TagSize * 0.058f, 3.f);
    UTextBlock* KindLabel = MakeTagLine(KindFont, KindPoints, 0.85f);
    UTextBlock* NeuronsLabel = MakeTagLine(CountFont, CountPoints, 0.85f);   // same ink as the name, like one typed label

    UOverlay* Layers = HUD->WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
    Layers->AddChildToOverlay(PictureSize);
    const float SideGap = static_cast<float>(Size.X) * 0.035f;
    const float TopGap = static_cast<float>(Size.Y) * 0.045f;
    UOverlaySlot* KindSlot = Layers->AddChildToOverlay(KindLabel);
    KindSlot->SetHorizontalAlignment(HAlign_Left);
    KindSlot->SetVerticalAlignment(VAlign_Top);
    KindSlot->SetPadding(FMargin(SideGap, TopGap, 0.f, 0.f));
    // the count sits in the empty strip under the brain, just above the picture's bottom edge. centered under
    // the middle of the brain, not the box: the brain sits a bit right of the box's center (measured in game at
    // 53.5% across), so a box-centered count looks off. Slate's center alignment slides the label by the whole
    // left padding, so a padding of (CountCenter - 0.5) x width puts its middle at CountCenter
    const float CountCenter = 0.535f;
    UOverlaySlot* CountSlot = Layers->AddChildToOverlay(NeuronsLabel);
    CountSlot->SetHorizontalAlignment(HAlign_Center);
    CountSlot->SetVerticalAlignment(VAlign_Bottom);
    CountSlot->SetPadding(FMargin(static_cast<float>(Size.X) * (CountCenter - 0.5f), 0.f, 0.f,
                                  static_cast<float>(Size.Y) * 0.03f));

    Frame->AddChild(Layers);
    Column->AddChildToVerticalBox(Frame);
    OutFrame = Frame;
    OutKindLabel = KindLabel;
    OutNeuronsLabel = NeuronsLabel;

    if (Mood)
    {
        // the word shrinks with the picture
        FSlateFontInfo MoodFont = Mood->GetFont();
        MoodFont.Size = FMath::Max(MoodFont.Size * Scale, 8.f);
        Mood->SetFont(MoodFont);

        UVerticalBoxSlot* MoodSlot = Column->AddChildToVerticalBox(Mood);
        MoodSlot->SetHorizontalAlignment(HAlign_Center);
        MoodSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
    }
    return BrainView;
}

UImage* FlyGameHUDStyle::AddLiveBrainLayer(UUserWidget* BrainView)
{
    UOverlay* Layers = BrainView ? Cast<UOverlay>(BrainView->GetWidgetFromName(TEXT("BrainOverlay"))) : nullptr;
    if (!Layers || !BrainView->WidgetTree)
    {
        return nullptr;
    }

    UImage* Live = BrainView->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("IMG_BrainLive"));
    UOverlaySlot* LiveSlot = Layers->AddChildToOverlay(Live);   // on top of her layers

    // same size and spot as her base picture, so every neuron's dot lands on its dim dot
    const UImage* Base = Cast<UImage>(BrainView->GetWidgetFromName(TEXT("IMG_BrainBase")));
    const UOverlaySlot* BaseSlot = Base ? Cast<UOverlaySlot>(Base->Slot) : nullptr;
    if (BaseSlot)
    {
        LiveSlot->SetHorizontalAlignment(BaseSlot->GetHorizontalAlignment());
        LiveSlot->SetVerticalAlignment(BaseSlot->GetVerticalAlignment());
        LiveSlot->SetPadding(BaseSlot->GetPadding());
    }
    else
    {
        LiveSlot->SetHorizontalAlignment(HAlign_Fill);
        LiveSlot->SetVerticalAlignment(VAlign_Fill);
    }
    FSlateBrush Brush;
    Brush.ImageSize = FVector2D(640.0, 340.0);   // her art's size
    if (Base)
    {
        Brush.ImageSize = Base->GetBrush().ImageSize;
    }
    Live->SetBrush(Brush);
    Live->SetVisibility(ESlateVisibility::Collapsed);
    return Live;
}

TArray<UImage*> FlyGameHUDStyle::MakeBananaBunch(UUserWidget* HUD, int32 Count, float IconSize, float Spread)
{
    TArray<UImage*> Bananas;
    UCanvasPanel* Root = HUD ? Cast<UCanvasPanel>(HUD->GetRootWidget()) : nullptr;
    UTexture2D* Art = FindArt(TEXT("T_BananaLife"));
    if (!Root || !Art || Count <= 0)
    {
        UE_LOG(Logfruit_fly_game, Warning, TEXT("HUD: banana bunch not shown (%s)"),
            !Art ? TEXT("T_BananaLife missing, run tools/import_banana_icon.py") : TEXT("no canvas"));
        return Bananas;
    }

    // placing it by hand: a box in WBP_HUD's Designer named BananaBunchSpot (any widget, e.g. an Image) overrides
    // the spot below. the bunch is drawn in that box, as tall as the box, and the box itself is hidden in the game
    UWidget* Spot = HUD->GetWidgetFromName(TEXT("BananaBunchSpot"));
    const UCanvasPanelSlot* SpotSlot = Spot ? Cast<UCanvasPanelSlot>(Spot->Slot) : nullptr;
    if (SpotSlot && SpotSlot->GetAnchors().Minimum == SpotSlot->GetAnchors().Maximum && SpotSlot->GetSize().Y > 1.0)
    {
        IconSize = static_cast<float>(SpotSlot->GetSize().Y);
    }
    if (Spot)
    {
        Spot->SetVisibility(ESlateVisibility::Collapsed);
    }

    // the stem's spot in T_BananaLife (printed by tools/make_banana_icon.py): every banana turns around it,
    // so they all meet at one stem like a real bunch. each banana drawn a bit narrower than the art (skinnier)
    const FVector2D Stem(0.864, 0.023);
    const float Skinny = 0.72f;
    const FVector2D Size(IconSize * Skinny * Art->GetSizeX() / FMath::Max(Art->GetSizeY(), 1), IconSize);

    UOverlay* Bunch = HUD->WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
    for (int32 i = 0; i < Count; ++i)
    {
        UImage* Banana = HUD->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
        Banana->SetBrushFromTexture(Art);
        Banana->SetDesiredSizeOverride(Size);
        Banana->SetRenderTransformPivot(Stem);
        Banana->SetRenderTransformAngle((i - (Count - 1) / 2.f) * Spread);   // degrees, clockwise
        Banana->SetVisibility(ESlateVisibility::HitTestInvisible);
        UOverlaySlot* BananaSlot = Bunch->AddChildToOverlay(Banana);
        BananaSlot->SetHorizontalAlignment(HAlign_Center);   // all in the middle of the box, at their own size
        BananaSlot->SetVerticalAlignment(VAlign_Center);
        Bananas.Add(Banana);
    }

    // the RIPENESS title (Beth's text), found by its words and measured at its real size
    UTextBlock* Title = nullptr;
    HUD->WidgetTree->ForEachWidget([&Title](UWidget* Widget)
    {
        UTextBlock* Text = Cast<UTextBlock>(Widget);
        if (!Title && Text && Text->GetText().ToString().TrimStartAndEnd().ToUpper() == TEXT("RIPENESS"))
        {
            Title = Text;
        }
    });
    FVector2D TitleSize = FVector2D::ZeroVector;
    if (Title)
    {
        Title->TakeWidget();
        Title->ForceLayoutPrepass();
        TitleSize = Title->GetDesiredSize();
    }
    const UCanvasPanelSlot* TitleSlot = Title ? Cast<UCanvasPanelSlot>(Title->Slot) : nullptr;

    UCanvasPanelSlot* BunchSlot = Root->AddChildToCanvas(Bunch);
    BunchSlot->SetAutoSize(true);
    BunchSlot->SetAlignment(FVector2D(0.0, 0.0));
    const UProgressBar* RipenessBar = Cast<UProgressBar>(HUD->GetWidgetFromName(TEXT("PB_Ripeness")));
    const UCanvasPanelSlot* BarSlot = RipenessBar ? Cast<UCanvasPanelSlot>(RipenessBar->Slot) : nullptr;
    if (SpotSlot && SpotSlot->GetAnchors().Minimum == SpotSlot->GetAnchors().Maximum)
    {
        // exactly where the box is in the Designer
        BunchSlot->SetAutoSize(false);
        BunchSlot->SetAnchors(SpotSlot->GetAnchors());
        BunchSlot->SetAlignment(SpotSlot->GetAlignment());
        BunchSlot->SetOffsets(SpotSlot->GetOffsets());
        BunchSlot->SetZOrder(SpotSlot->GetZOrder() + 1);
    }
    else if (TitleSlot && TitleSlot->GetAnchors().Minimum == TitleSlot->GetAnchors().Maximum && TitleSize.X > 1.0)
    {
        // right after the word RIPENESS, level with it (the title is left aligned in its box)
        const FVector2D SlotSize = TitleSlot->GetAutoSize() ? TitleSize : TitleSlot->GetSize();
        const FVector2D TopLeft = TitleSlot->GetPosition() - TitleSlot->GetAlignment() * SlotSize;
        BunchSlot->SetAnchors(TitleSlot->GetAnchors());
        BunchSlot->SetPosition(FVector2D(TopLeft.X + FMath::Min(TitleSize.X, SlotSize.X) + IconSize * 0.6,
                                         TopLeft.Y + SlotSize.Y * 0.5 - IconSize * 0.45));
        BunchSlot->SetZOrder(TitleSlot->GetZOrder() + 1);
    }
    else if (BarSlot && BarSlot->GetAnchors().Minimum == BarSlot->GetAnchors().Maximum)
    {
        // no title to measure: right after the ripeness bar's end, level with the bar's middle
        const FVector2D BarSize = BarSlot->GetSize();
        const FVector2D TopLeft = BarSlot->GetPosition() - BarSlot->GetAlignment() * BarSize;
        BunchSlot->SetAnchors(BarSlot->GetAnchors());
        BunchSlot->SetPosition(FVector2D(TopLeft.X + BarSize.X + IconSize * 0.6,
                                         TopLeft.Y + BarSize.Y * 0.5 - IconSize * 0.45));
        BunchSlot->SetZOrder(BarSlot->GetZOrder() + 1);
    }
    else
    {
        BunchSlot->SetAnchors(FAnchors(0.f, 1.f));
        BunchSlot->SetAlignment(FVector2D(0.0, 1.0));
        BunchSlot->SetPosition(FVector2D(40.0, -120.0));
    }
    return Bananas;
}

UTextBlock* FlyGameHUDStyle::MakeHint(UUserWidget* HUD, float Size)
{
    UCanvasPanel* Root = HUD ? Cast<UCanvasPanel>(HUD->GetRootWidget()) : nullptr;
    if (!Root)
    {
        return nullptr;
    }
    UTextBlock* Hint = HUD->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
    Hint->SetJustification(ETextJustify::Center);
    if (UFont* Font = FindFont())
    {
        StyleText(Hint, Font, Hex(TEXT("F2EBD9")), Size);
    }
    Hint->SetVisibility(ESlateVisibility::Collapsed);
    UCanvasPanelSlot* HintSlot = Root->AddChildToCanvas(Hint);
    HintSlot->SetAnchors(FAnchors(0.5f, 1.f));
    HintSlot->SetAlignment(FVector2D(0.5, 1.0));
    HintSlot->SetPosition(FVector2D(0.0, -28.0));
    HintSlot->SetAutoSize(true);
    return Hint;
}

UTextBlock* FlyGameHUDStyle::MakeKillCounter(UUserWidget* HUD, float IconSize)
{
    UCanvasPanel* Root = HUD ? Cast<UCanvasPanel>(HUD->GetRootWidget()) : nullptr;
    if (!Root)
    {
        return nullptr;
    }

    // icon and number side by side
    UHorizontalBox* Row = HUD->WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
    if (UTexture2D* Icon = FindArt(TEXT("T_FlyKill")))
    {
        UImage* IconImage = HUD->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
        IconImage->SetBrushFromTexture(Icon);
        IconImage->SetDesiredSizeOverride(FVector2D(IconSize, IconSize));
        UHorizontalBoxSlot* IconSlot = Row->AddChildToHorizontalBox(IconImage);
        IconSlot->SetVerticalAlignment(VAlign_Center);
    }
    UTextBlock* Number = HUD->WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
    Number->SetText(FText::FromString(TEXT("0/0")));
    if (UFont* Font = FindFont())
    {
        StyleText(Number, Font, Hex(TEXT("F2EBD9")), IconSize * 0.6f);
    }
    UHorizontalBoxSlot* NumberSlot = Row->AddChildToHorizontalBox(Number);
    NumberSlot->SetVerticalAlignment(VAlign_Center);
    NumberSlot->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));

    // just under the hunger bar (same corner it's pinned to), else the top left of the screen
    UCanvasPanelSlot* RowSlot = Root->AddChildToCanvas(Row);
    RowSlot->SetAutoSize(true);
    const UProgressBar* HungerBar = Cast<UProgressBar>(HUD->GetWidgetFromName(TEXT("PB_Hunger")));
    const UCanvasPanelSlot* BarSlot = HungerBar ? Cast<UCanvasPanelSlot>(HungerBar->Slot) : nullptr;
    if (BarSlot && BarSlot->GetAnchors().Minimum == BarSlot->GetAnchors().Maximum)
    {
        const FVector2D BarSize = BarSlot->GetSize();
        const FVector2D TopLeft = BarSlot->GetPosition() - BarSlot->GetAlignment() * BarSize;
        RowSlot->SetAnchors(BarSlot->GetAnchors());
        RowSlot->SetAlignment(FVector2D(0.0, 0.0));
        RowSlot->SetPosition(TopLeft + FVector2D(4.0, BarSize.Y + 8.0));
        RowSlot->SetZOrder(BarSlot->GetZOrder() + 1);
    }
    else
    {
        RowSlot->SetAnchors(FAnchors(0.f, 0.f));
        RowSlot->SetPosition(FVector2D(24.0, 120.0));
    }
    return Number;
}

UCanvasPanel* FlyGameHUDStyle::MakeCrosshair(UUserWidget* HUD)
{
    UCanvasPanel* Root = HUD ? Cast<UCanvasPanel>(HUD->GetRootWidget()) : nullptr;
    if (!Root)
    {
        return nullptr;
    }

    // a 40 x 40 box in the middle of the screen
    constexpr float CrossBoxSize = 40.f;
    UCanvasPanel* Cross = HUD->WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SaltGunCrosshair"));
    Cross->SetVisibility(ESlateVisibility::Collapsed);
    UCanvasPanelSlot* CrossSlot = Root->AddChildToCanvas(Cross);
    CrossSlot->SetAnchors(FAnchors(0.5f, 0.5f));
    CrossSlot->SetAlignment(FVector2D(0.5, 0.5));
    CrossSlot->SetPosition(FVector2D::ZeroVector);
    CrossSlot->SetSize(FVector2D(CrossBoxSize, CrossBoxSize));

    // a plain colored rectangle (an image with no picture draws solid)
    auto AddBar = [HUD, Cross](float X, float Y, float W, float H, const FLinearColor& Color)
    {
        UImage* Bar = HUD->WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
        Bar->SetColorAndOpacity(Color);
        UCanvasPanelSlot* BarSlot = Cross->AddChildToCanvas(Bar);
        BarSlot->SetPosition(FVector2D(X, Y));
        BarSlot->SetSize(FVector2D(W, H));
    };

    // four ticks around a gap, and a dot: the dark edge first (1 px bigger all round), the white on top
    constexpr float CrossMiddle = CrossBoxSize * 0.5f;
    constexpr float CrossGap = 5.f;
    constexpr float CrossLength = 9.f;
    constexpr float CrossThick = 3.f;
    struct FCrossBar { float X, Y, W, H; };
    const FCrossBar Bars[] = {
        { CrossMiddle - CrossThick * 0.5f, CrossMiddle - CrossGap - CrossLength, CrossThick, CrossLength },   // top
        { CrossMiddle - CrossThick * 0.5f, CrossMiddle + CrossGap, CrossThick, CrossLength },            // bottom
        { CrossMiddle - CrossGap - CrossLength, CrossMiddle - CrossThick * 0.5f, CrossLength, CrossThick },   // left
        { CrossMiddle + CrossGap, CrossMiddle - CrossThick * 0.5f, CrossLength, CrossThick },            // right
        { CrossMiddle - 1.f, CrossMiddle - 1.f, 2.f, 2.f },                         // dot
    };
    for (const FCrossBar& Bar : Bars)
    {
        AddBar(Bar.X - 1.f, Bar.Y - 1.f, Bar.W + 2.f, Bar.H + 2.f, Hex(TEXT("1C120C")));
    }
    for (const FCrossBar& Bar : Bars)
    {
        AddBar(Bar.X, Bar.Y, Bar.W, Bar.H, FLinearColor::White);
    }
    return Cross;
}

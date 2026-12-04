// FlyTV.cpp

#include "FlyTV.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "CombatCharacter.h"
#include "CombatPlayerController.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DodgerFly.h"
#include "Engine/Canvas.h"
#include "Engine/CanvasRenderTarget2D.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FlyBase.h"
#include "FlySpawner.h"
#include "KitchenFridge.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    // the logo font (the HUD's) and the lab font folder (Courier Prime) for the ticker
    const TCHAR* TVLogoFontPath = TEXT("/Game/FlyGame/UI/Style/Nosifer_Regular_Font.Nosifer_Regular_Font");
    const TCHAR* TVTickerFontFolder = TEXT("/Game/FlyGame/UI/Fonts");

    // how long the channel banner (and the static) shows after a switch
    constexpr float TVBannerSeconds = 2.5f;
    constexpr float TVStaticSeconds = 0.3f;

    // ticker speed, pixels per second on the finished picture
    constexpr float TVTickerSpeed = 70.f;

    // a fly this close to the banana makes good TV
    constexpr float TVInterestingDistance = 1600.f;

    // colors (the HUD's)
    const FLinearColor TVYellow = FLinearColor(FColor(0xF5, 0xCD, 0x3C));
    const FLinearColor TVRed = FLinearColor(FColor(0xD6, 0x3E, 0x2C));
    const FLinearColor TVCream = FLinearColor(FColor(0xF2, 0xEB, 0xD9));
    const FLinearColor TVGreen = FLinearColor(FColor(0x82, 0xBE, 0x3C));
    const FLinearColor TVInk = FLinearColor(FColor(0x1C, 0x12, 0x0C));

    UFont* FindTickerFont()
    {
        IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
        TArray<FAssetData> Found;
        Registry.GetAssetsByPath(FName(TVTickerFontFolder), Found, true);
        for (const FAssetData& Asset : Found)
        {
            if (Asset.IsInstanceOf(UFont::StaticClass()) && Asset.AssetName.ToString().Contains(TEXT("CourierPrime_Bold")))
            {
                return Cast<UFont>(Asset.GetAsset());
            }
        }
        return nullptr;
    }

    /** text scale that makes Font's letters Pixels tall */
    float TVTextScale(UCanvas* Canvas, UFont* Font, float Pixels)
    {
        const FVector2D Size = Canvas->K2_StrLen(Font, TEXT("Mg"));
        return Size.Y > 1.0 ? Pixels / static_cast<float>(Size.Y) : 1.f;
    }

    void TVText(UCanvas* Canvas, UFont* Font, const FString& Words, FVector2D Where, float Pixels, const FLinearColor& Color, bool bCenterX = false)
    {
        const float Scale = TVTextScale(Canvas, Font, Pixels);
        Canvas->K2_DrawText(Font, Words, Where, FVector2D(Scale, Scale), Color, 0.f, TVInk, FVector2D(1.0, 1.0),
            bCenterX, false, true, TVInk);
    }

    void TVBox(UCanvas* Canvas, FVector2D Where, FVector2D Size, const FLinearColor& Color)
    {
        Canvas->K2_DrawTexture(nullptr, Where, Size, FVector2D::ZeroVector, FVector2D::UnitVector, Color, BLEND_Translucent);
    }

    FString TVNumber(int32 Value)
    {
        return FText::AsNumber(Value).ToString();
    }
}

AFlyTV::AFlyTV()
{
    PrimaryActorTick.bCanEverTick = true;   // redraws the picture

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionProfileName(TEXT("BlockAll"));
    RootComponent = Body;
    Tags.Add(FName(TEXT("Grapple")));       // hook the top of the TV and swing

    // the camera flies around the world on its own (it isn't carried by the TV)
    ChannelCamera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("ChannelCamera"));
    ChannelCamera->SetupAttachment(Body);
    ChannelCamera->SetUsingAbsoluteLocation(true);
    ChannelCamera->SetUsingAbsoluteRotation(true);
    ChannelCamera->SetUsingAbsoluteScale(true);
    ChannelCamera->bCaptureEveryFrame = false;
    ChannelCamera->bCaptureOnMovement = false;
    ChannelCamera->bAlwaysPersistRenderingState = true;   // keeps its exposure between pictures, like a real camera
    ChannelCamera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
    ChannelCamera->ShowFlags.SetDynamicShadows(false);    // cheap: it's a small TV picture
    ChannelCamera->ShowFlags.SetMotionBlur(false);
    ChannelCamera->ShowFlags.SetTemporalAA(false);
    ChannelCamera->ShowFlags.SetAntiAliasing(false);
    ChannelCamera->PostProcessSettings.bOverride_AutoExposureSpeedUp = true;
    ChannelCamera->PostProcessSettings.AutoExposureSpeedUp = 6.f;
    ChannelCamera->PostProcessSettings.bOverride_AutoExposureSpeedDown = true;
    ChannelCamera->PostProcessSettings.AutoExposureSpeedDown = 6.f;

    Glow = CreateDefaultSubobject<URectLightComponent>(TEXT("Glow"));
    Glow->SetupAttachment(Body);
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetRelativeLocation(FVector(0.f, -40.f, 422.f));
    Glow->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));   // shines out the front (-Y)
    Glow->SetIntensityUnits(ELightUnits::Candelas);
    Glow->SetLightColor(FLinearColor(0.72f, 0.82f, 1.0f));
    Glow->SetAttenuationRadius(1800.f);
    Glow->SetCastShadows(false);
}

void AFlyTV::BeginPlay()
{
    Super::BeginPlay();

    // the glow fits the screen
    Glow->SetRelativeLocation(FVector(0.f, -40.f, ScreenHeight));
    Glow->SetSourceWidth(static_cast<float>(ScreenSize.X));
    Glow->SetSourceHeight(static_cast<float>(ScreenSize.Y));
    Glow->SetIntensity(GlowIntensity);

    // the camera's picture, and the finished picture (camera + logo + ticker)
    CameraPicture = UKismetRenderingLibrary::CreateRenderTarget2D(this, FMath::Max(CameraResolution.X, 16), FMath::Max(CameraResolution.Y, 16),
        RTF_RGBA8_SRGB, FLinearColor::Black, false);
    ChannelCamera->TextureTarget = CameraPicture;
    ScreenPicture = Cast<UCanvasRenderTarget2D>(UCanvasRenderTarget2D::CreateCanvasRenderTarget2D(this, UCanvasRenderTarget2D::StaticClass(),
        FMath::Max(ScreenResolution.X, 16), FMath::Max(ScreenResolution.Y, 16)));
    if (ScreenPicture)
    {
        ScreenPicture->ClearColor = FLinearColor::Black;
        ScreenPicture->OnCanvasRenderTargetUpdate.AddDynamic(this, &AFlyTV::DrawScreen);
    }

    // put the picture on the screen
    const int32 SlotIndex = Body->GetMaterialIndex(ScreenSlot);
    if (SlotIndex != INDEX_NONE && ScreenPicture)
    {
        ScreenMaterial = Body->CreateDynamicMaterialInstance(SlotIndex);
        if (ScreenMaterial)
        {
            ScreenMaterial->SetTextureParameterValue(ScreenParameter, ScreenPicture);
        }
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("%s: the TV mesh has no '%s' material slot, the screen stays dark (run tools/living_room.py)"),
            *GetName(), *ScreenSlot.ToString());
    }

    LogoFont = LoadObject<UFont>(nullptr, TVLogoFontPath);
    TickerFont = FindTickerFont();
    if (!TickerFont && GEngine)
    {
        TickerFont = GEngine->GetMediumFont();
    }
    if (!LogoFont)
    {
        LogoFont = TickerFont;
    }
}

void AFlyTV::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    SinceSwitch += DeltaTime;
    SinceRedraw += DeltaTime;
    ShowTime = GetWorld()->GetTimeSeconds();

    // the glow flickers while the channel changes
    if (SinceSwitch < TVStaticSeconds)
    {
        Glow->SetIntensity(GlowIntensity * FMath::FRandRange(0.3f, 1.6f));
    }
    else if (Glow->Intensity != GlowIntensity)
    {
        Glow->SetIntensity(GlowIntensity);
    }

    RedrawTimer -= DeltaTime;
    if (RedrawTimer > 0.f || !ScreenPicture)
    {
        return;
    }
    RedrawTimer = 1.f / FMath::Max(PicturesPerSecond, 1.f);

    // only while someone can see it: the screen was on screen just now, and the banana is close enough
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    if (!Player || !Body->WasRecentlyRendered(0.3f) || FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) > FMath::Square(WatchDistance))
    {
        SinceRedraw = 0.f;
        return;
    }

    // the boss died while Brain TV was on: back to the flies
    BrainPicture = FindBrainPicture();
    if (Channel == EFlyTVChannel::BrainTV && !BrainPicture)
    {
        Channel = EFlyTVChannel::FlyChannel;
        SinceSwitch = 0.f;
    }

    if (AimCamera(SinceRedraw))
    {
        ChannelCamera->CaptureScene();
    }
    SinceRedraw = 0.f;
    TickerText = MakeTicker();
    ScreenPicture->UpdateResource();   // runs DrawScreen
}

void AFlyTV::NextChannel()
{
    switch (Channel)
    {
    case EFlyTVChannel::FlyChannel:
        Channel = EFlyTVChannel::BananaChannel;
        break;
    case EFlyTVChannel::BananaChannel:
        Channel = FindBrainPicture() ? EFlyTVChannel::BrainTV : EFlyTVChannel::FlyChannel;
        break;
    default:
        Channel = EFlyTVChannel::FlyChannel;
        break;
    }
    SinceSwitch = 0.f;
    CameraFly.Reset();
    RedrawTimer = 0.f;   // show it right away
}

UTexture2D* AFlyTV::FindBrainPicture() const
{
    TActorIterator<AFlySpawner> It(GetWorld());
    const ADodgerFly* Boss = It ? Cast<ADodgerFly>(It->GetBoss()) : nullptr;
    return (Boss && !Boss->IsDead()) ? Boss->GetLiveBrainPicture() : nullptr;
}

AFlyBase* AFlyTV::PickFly() const
{
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    TArray<AFlyBase*> Near;
    TArray<AFlyBase*> All;
    for (TActorIterator<AFlyBase> It(GetWorld()); It; ++It)
    {
        if (It->IsDead() || *It == CameraFly.Get())
        {
            continue;
        }
        All.Add(*It);
        if (Player && FVector::DistSquared(It->GetActorLocation(), Player->GetActorLocation()) < FMath::Square(TVInterestingDistance))
        {
            Near.Add(*It);
        }
    }
    const TArray<AFlyBase*>& From = Near.Num() > 0 ? Near : All;
    if (From.Num() == 0)
    {
        return CameraFly.IsValid() && !CameraFly->IsDead() ? CameraFly.Get() : nullptr;   // the only one left
    }
    return From[FMath::RandRange(0, From.Num() - 1)];
}

bool AFlyTV::AimCamera(float Seconds)
{
    const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
    bShowingFly = false;

    if (Channel == EFlyTVChannel::BrainTV)
    {
        OnScreenLabel = TEXT("LIVE NEURONS");
        return false;   // the brain picture is drawn straight onto the screen
    }

    // fly channel: ride on a fly, looking where it's heading, turned toward the banana it's after
    if (Channel == EFlyTVChannel::FlyChannel)
    {
        OnFlyFor += Seconds;
        if (!CameraFly.IsValid() || CameraFly->IsDead() || OnFlyFor > SecondsPerFly)
        {
            CameraFly = PickFly();
            OnFlyFor = 0.f;
        }
        if (AFlyBase* Fly = CameraFly.Get())
        {
            FVector Heading = Fly->GetVelocity().Size() > 50.0 ? Fly->GetVelocity().GetSafeNormal() : Fly->GetActorForwardVector();
            if (Player)
            {
                const FVector ToBanana = Player->GetActorLocation() - Fly->GetActorLocation();
                if (ToBanana.SizeSquared() < FMath::Square(TVInterestingDistance))
                {
                    Heading = FMath::Lerp(Heading, ToBanana.GetSafeNormal(), 0.6f).GetSafeNormal();
                }
            }
            if (HiddenFromCamera.Get() != Fly)
            {
                ChannelCamera->ClearHiddenComponents();
                ChannelCamera->HideActorComponents(Fly);   // don't film the inside of its own head
                HiddenFromCamera = Fly;
            }
            ChannelCamera->FOVAngle = FlyCamFOV;
            ChannelCamera->SetWorldLocationAndRotation(Fly->GetActorLocation() + Heading * 25.0, Heading.Rotation());
            const ADodgerFly* Dodger = Cast<ADodgerFly>(Fly);
            OnScreenLabel = Dodger ? FString::Printf(TEXT("FLY CAM: %s"), *Dodger->GetKindName()) : FString(TEXT("FLY CAM"));
            bShowingFly = true;
            return true;
        }
        // no flies on the air: show the banana instead
    }

    // banana channel: circle the banana slowly, keeping out of walls
    if (!Player)
    {
        OnScreenLabel = TEXT("NO SIGNAL");
        return false;
    }
    if (HiddenFromCamera.IsValid())
    {
        ChannelCamera->ClearHiddenComponents();
        HiddenFromCamera.Reset();
    }
    OrbitAngle = FMath::Fmod(OrbitAngle + 14.f * Seconds, 360.f);
    const FVector Target = Player->GetActorLocation() + FVector(0.0, 0.0, 40.0);
    const FVector Wanted = Target + FRotator(0.f, OrbitAngle, 0.f).Vector() * BananaCamDistance + FVector(0.0, 0.0, BananaCamHeight);
    FVector CameraSpot = Wanted;
    FHitResult Hit;
    FCollisionQueryParams Ignore(SCENE_QUERY_STAT(FlyTVCamera), false, Player);
    if (GetWorld()->LineTraceSingleByChannel(Hit, Target, Wanted, ECC_Camera, Ignore))
    {
        CameraSpot = Hit.Location + (Target - Wanted).GetSafeNormal() * 30.0;   // just in front of the wall
    }
    ChannelCamera->FOVAngle = 70.f;
    ChannelCamera->SetWorldLocationAndRotation(CameraSpot, (Target - CameraSpot).Rotation());
    OnScreenLabel = Channel == EFlyTVChannel::FlyChannel ? FString(TEXT("NO FLIES ON THE AIR")) : FString(TEXT("BANANA CAM"));
    return true;
}

FString AFlyTV::MakeTicker() const
{
    TArray<FString> Lines;

    // the swarm
    TActorIterator<AFlySpawner> SpawnerIt(GetWorld());
    if (SpawnerIt && SpawnerIt->GetGeneration() > 0)
    {
        const int32 Left = SpawnerIt->GetGenerationSize() - SpawnerIt->GetKilledThisGeneration();
        if (SpawnerIt->GetGenerationsCleared() >= SpawnerIt->GetNumGenerations())
        {
            Lines.Add(TEXT("BREAKING: ALL GENERATIONS DEFEATED. THE BANANA WINS"));
        }
        else
        {
            Lines.Add(FString::Printf(TEXT("GENERATION %d OF %d"), SpawnerIt->GetGeneration(), SpawnerIt->GetNumGenerations()));
            Lines.Add(Left == 1 ? FString(TEXT("1 FLY STILL BUZZING")) : FString::Printf(TEXT("%d FLIES STILL BUZZING"), Left));
        }
    }

    // the banana
    if (const ACombatCharacter* Banana = Cast<ACombatCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
    {
        Lines.Add(FString::Printf(TEXT("BANANA RIPENESS %d%%"), FMath::RoundToInt(Banana->GetHealthPercent() * 100.f)));
    }
    if (const ACombatPlayerController* PlayerController = Cast<ACombatPlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
    {
        const int32 Bananas = PlayerController->GetBananasLeft();
        Lines.Add(Bananas == 1 ? FString(TEXT("LAST BANANA IN THE BUNCH")) : FString::Printf(TEXT("%d BANANAS LEFT IN THE BUNCH"), Bananas));
    }
    for (TActorIterator<AKitchenFridge> It(GetWorld()); It; ++It)
    {
        if (It->IsBananaHidden())
        {
            Lines.Add(TEXT("WITNESSES REPORT A BANANA HIDING IN THE FRIDGE"));
        }
    }

    // the show
    switch (Channel)
    {
    case EFlyTVChannel::FlyChannel:
        if (const ADodgerFly* Dodger = Cast<ADodgerFly>(CameraFly.Get()))
        {
            Lines.Insert(FString(TEXT("LIVE FROM INSIDE THE SWARM")), 0);
            Lines.Add(FString::Printf(TEXT("NOW WATCHING THROUGH THE EYES OF A %s, %s NEURONS"), *Dodger->GetKindName(), *TVNumber(Dodger->GetNeuronCount())));
        }
        else
        {
            Lines.Insert(FString(TEXT("THE FLY CHANNEL: ALL FLIES, ALL DAY")), 0);
        }
        break;
    case EFlyTVChannel::BananaChannel:
        Lines.Insert(FString(TEXT("BANANA CHANNEL: STARRING YOU")), 0);
        Lines.Add(TEXT("TIP: SHUT YOURSELF IN THE FRIDGE TO SLOW YOUR RIPENING"));
        break;
    case EFlyTVChannel::BrainTV:
        {
            TActorIterator<AFlySpawner> It(GetWorld());
            if (const ADodgerFly* Boss = It ? Cast<ADodgerFly>(It->GetBoss()) : nullptr)
            {
                Lines.Insert(FString(TEXT("LIVE FROM INSIDE THE BOSS'S HEAD")), 0);
                Lines.Add(FString::Printf(TEXT("%s NEURONS, %s STILL ALIVE"), *TVNumber(Boss->GetNeuronCount()), *TVNumber(Boss->GetAliveNeuronCount())));
                Lines.Add(TEXT("EVERY DOT IS A REAL NEURON FROM THE FRUIT FLY BRAIN (FLYWIRE)"));
            }
        }
        break;
    }
    return FString::Join(Lines, TEXT("   *   ")) + TEXT("   *   ");
}

void AFlyTV::DrawScreen(UCanvas* Canvas, int32 Width, int32 Height)
{
    if (!Canvas)
    {
        return;
    }
    const FVector2D Size(Width, Height);
    const float Unit = static_cast<float>(Height) / 288.f;   // everything below is laid out for a 512 x 288 picture

    // ---- the picture ----
    if (Channel == EFlyTVChannel::BrainTV && BrainPicture)
    {
        TVBox(Canvas, FVector2D::ZeroVector, Size, FLinearColor(0.01f, 0.01f, 0.015f, 1.f));
        const float PictureHeight = Height * 0.78f;
        const float PictureWidth = PictureHeight * BrainPicture->GetSizeX() / FMath::Max(BrainPicture->GetSizeY(), 1);
        Canvas->K2_DrawTexture(BrainPicture, FVector2D((Width - PictureWidth) * 0.5f, Height * 0.08f), FVector2D(PictureWidth, PictureHeight),
            FVector2D::ZeroVector, FVector2D::UnitVector, FLinearColor::White, BLEND_Translucent);
    }
    else if (CameraPicture)
    {
        Canvas->K2_DrawTexture(CameraPicture, FVector2D::ZeroVector, Size, FVector2D::ZeroVector, FVector2D::UnitVector,
            FLinearColor::White, BLEND_Opaque);
    }

    // ---- fly's-eye view: a faint honeycomb of facets ----
    if (bShowingFly && Channel == EFlyTVChannel::FlyChannel)
    {
        const float R = 16.f * Unit;                       // facet size
        const float RowStep = FMath::Sqrt(3.f) * R;
        const FLinearColor Facet(0.f, 0.f, 0.f, 0.22f);
        for (int32 Col = 0; Col * 1.5f * R < Width + R; ++Col)
        {
            const float CX = Col * 1.5f * R;
            const float Offset = (Col % 2) ? RowStep * 0.5f : 0.f;
            for (float CY = Offset; CY < Height + RowStep; CY += RowStep)
            {
                // three of the six edges per cell: the neighbors draw the other three
                const FVector2D P0(CX + R, CY);
                const FVector2D P1(CX + R * 0.5f, CY - RowStep * 0.5f);
                const FVector2D P2(CX - R * 0.5f, CY - RowStep * 0.5f);
                const FVector2D P3(CX - R, CY);
                Canvas->K2_DrawLine(P0, P1, 1.f, Facet);
                Canvas->K2_DrawLine(P1, P2, 1.f, Facet);
                Canvas->K2_DrawLine(P2, P3, 1.f, Facet);
            }
        }
        // darker toward the edges, like the eye's curve
        TVBox(Canvas, FVector2D::ZeroVector, FVector2D(Width * 0.08f, Height), FLinearColor(0.f, 0.f, 0.f, 0.25f));
        TVBox(Canvas, FVector2D(Width * 0.92f, 0.f), FVector2D(Width * 0.08f, Height), FLinearColor(0.f, 0.f, 0.f, 0.25f));
    }

    UFont* Logo = LogoFont;
    UFont* Words = TickerFont;
    if (!Logo || !Words)
    {
        return;
    }

    // ---- channel logo (top left) and LIVE (top right) ----
    const TCHAR* ChannelName = Channel == EFlyTVChannel::FlyChannel ? TEXT("FLY CHANNEL")
        : (Channel == EFlyTVChannel::BananaChannel ? TEXT("BANANA CHANNEL") : TEXT("BRAIN TV"));
    const FLinearColor LogoColor = Channel == EFlyTVChannel::FlyChannel ? TVRed : (Channel == EFlyTVChannel::BananaChannel ? TVYellow : TVCream);
    TVText(Canvas, Logo, ChannelName, FVector2D(12.f, 9.f) * Unit, 20.f * Unit, LogoColor);
    TVText(Canvas, Words, OnScreenLabel, FVector2D(13.f, 36.f) * Unit, 11.f * Unit, TVCream);
    if (FMath::Fmod(ShowTime, 1.2) < 0.8)
    {
        Canvas->K2_DrawPolygon(nullptr, FVector2D(Width - 62.f * Unit, 19.f * Unit), FVector2D(5.f * Unit, 5.f * Unit), 16, TVRed);
    }
    TVText(Canvas, Words, TEXT("LIVE"), FVector2D(Width - 52.f * Unit, 11.f * Unit), 14.f * Unit, TVCream);

    // ---- news ticker along the bottom ----
    const float BarHeight = 26.f * Unit;
    const float BarTop = Height - BarHeight;
    TVBox(Canvas, FVector2D(0.f, BarTop), FVector2D(Width, BarHeight), FLinearColor(0.02f, 0.015f, 0.01f, 0.82f));
    TVBox(Canvas, FVector2D(0.f, BarTop), FVector2D(Width, 2.f * Unit), LogoColor);
    TVBox(Canvas, FVector2D(0.f, BarTop + 2.f * Unit), FVector2D(70.f * Unit, BarHeight - 2.f * Unit), TVRed);
    TVText(Canvas, Words, TEXT("NEWS"), FVector2D(35.f * Unit, BarTop + 6.f * Unit), 13.f * Unit, TVCream, true);
    const float TickerScale = TVTextScale(Canvas, Words, 13.f * Unit);
    const float TextWidth = TickerText.IsEmpty() ? 0.f : static_cast<float>(Canvas->K2_StrLen(Words, TickerText).X) * TickerScale;
    if (TextWidth > 1.f)
    {
        const float Lane = Width - 76.f * Unit;
        const float Travel = FMath::Fmod(static_cast<float>(ShowTime) * TVTickerSpeed * Unit, TextWidth + Lane);
        const float X = Width - Travel;
        for (float Copy = X; Copy < Width; Copy += TextWidth)
        {
            if (Copy + TextWidth > 76.f * Unit)
            {
                TVText(Canvas, Words, TickerText, FVector2D(Copy, BarTop + 6.f * Unit), 13.f * Unit, TVCream);
            }
        }
        TVBox(Canvas, FVector2D(0.f, BarTop + 2.f * Unit), FVector2D(70.f * Unit, BarHeight - 2.f * Unit), TVRed);   // the ticker slides under NEWS
        TVText(Canvas, Words, TEXT("NEWS"), FVector2D(35.f * Unit, BarTop + 6.f * Unit), 13.f * Unit, TVCream, true);
    }

    // ---- just switched: static, then the channel number like an old TV ----
    if (SinceSwitch < TVStaticSeconds)
    {
        for (int32 i = 0; i < 260; ++i)
        {
            const float Gray = FMath::FRand();
            const FVector2D Speck(FMath::FRandRange(0.f, Width), FMath::FRandRange(0.f, Height));
            TVBox(Canvas, Speck, FVector2D(FMath::FRandRange(3.f, 14.f), 2.f) * Unit, FLinearColor(Gray, Gray, Gray, 0.85f));
        }
    }
    if (SinceSwitch < TVBannerSeconds)
    {
        const int32 Number = Channel == EFlyTVChannel::FlyChannel ? 1 : (Channel == EFlyTVChannel::BananaChannel ? 2 : 3);
        TVText(Canvas, Words, FString::Printf(TEXT("CH %d"), Number), FVector2D(Width - 120.f * Unit, 40.f * Unit), 30.f * Unit, TVGreen);
    }
}

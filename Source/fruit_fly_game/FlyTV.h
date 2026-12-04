// FlyTV: the living room TV. it's live, drawn several times a second while the banana can see it:
//   CH 1  FLY CHANNEL     what a fly sees right now: a camera rides on one of the flies, behind a compound-eye grid
//   CH 2  BANANA CHANNEL  a nature-documentary camera slowly circling the banana (you)
//   CH 3  BRAIN TV        the boss's brain, every real neuron lighting up as it fires (only while the boss is alive)
// a news ticker runs along the bottom (generation, flies left, ripeness, bananas left).
// hit the TV remote (TVRemote) to change the channel. nothing is drawn while nobody can see the screen.
// needs the TV mesh to have a material slot called "Screen" with M_TVScreen on it (tools/living_room.py sets that up).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlyTV.generated.h"

class UStaticMeshComponent;
class USceneCaptureComponent2D;
class URectLightComponent;
class UTextureRenderTarget2D;
class UCanvasRenderTarget2D;
class UMaterialInstanceDynamic;
class UCanvas;
class UFont;
class UTexture2D;
class AFlyBase;

UENUM()
enum class EFlyTVChannel : uint8
{
    FlyChannel,
    BananaChannel,
    BrainTV
};

UCLASS()
class FRUIT_FLY_GAME_API AFlyTV : public AActor
{
    GENERATED_BODY()

private:
    // ---- parts ----

    /** the TV (SM_TV). its "Screen" slot shows the picture */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TV", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> Body;

    /** the channel camera (moves to a fly, or around the banana) */
    UPROPERTY(VisibleAnywhere, Category = "TV")
    TObjectPtr<USceneCaptureComponent2D> ChannelCamera;

    /** the screen's glow on the room */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "TV", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<URectLightComponent> Glow;

    // ---- pictures ----

    /** what the channel camera sees */
    UPROPERTY(Transient)
    TObjectPtr<UTextureRenderTarget2D> CameraPicture;

    /** the finished picture: camera + logo + ticker, drawn by DrawScreen */
    UPROPERTY(Transient)
    TObjectPtr<UCanvasRenderTarget2D> ScreenPicture;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ScreenMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UFont> LogoFont;

    UPROPERTY(Transient)
    TObjectPtr<UFont> TickerFont;

    /** the boss's live brain picture, for Brain TV (null when there's none) */
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> BrainPicture;

    // ---- state ----

    EFlyTVChannel Channel = EFlyTVChannel::FlyChannel;
    float SinceSwitch = 100.f;          // seconds since the channel changed (the banner shows for a bit)
    float RedrawTimer = 0.f;
    float SinceRedraw = 0.f;
    double ShowTime = 0.0;              // game time, for the ticker and the blinking LIVE dot
    float OrbitAngle = 0.f;             // the banana channel's camera, around the banana

    /** the fly the camera rides on, and how long it's been on it */
    TWeakObjectPtr<AFlyBase> CameraFly;
    float OnFlyFor = 0.f;
    TWeakObjectPtr<AActor> HiddenFromCamera;

    /** what's on right now (the fly channel falls back to the banana when there are no flies) */
    bool bShowingFly = false;
    FString OnScreenLabel;
    FString TickerText;

    /** moves the channel camera for this channel. false = nothing to film (Brain TV draws the brain instead) */
    bool AimCamera(float Seconds);

    /** a new fly to ride on (one near the banana, if there is one) */
    AFlyBase* PickFly() const;

    /** the news line along the bottom */
    FString MakeTicker() const;

    /** is the boss alive with a live brain (Brain TV is on the air) */
    UTexture2D* FindBrainPicture() const;

    /** draws the finished picture (the canvas render target calls this) */
    UFUNCTION()
    void DrawScreen(UCanvas* Canvas, int32 Width, int32 Height);

protected:
    virtual void BeginPlay() override;

    /** the TV mesh's material slot that shows the picture */
    UPROPERTY(EditAnywhere, Category = "TV")
    FName ScreenSlot = TEXT("Screen");

    /** the texture parameter on that material */
    UPROPERTY(EditAnywhere, Category = "TV")
    FName ScreenParameter = TEXT("Screen");

    /** where the screen's middle is, above the TV's pivot (for the glow) */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (Units = "cm"))
    float ScreenHeight = 422.f;

    /** screen size, for the glow */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (Units = "cm"))
    FVector2D ScreenSize = FVector2D(1225.0, 705.0);

    /** pictures per second while someone's watching */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (ClampMin = "1", ClampMax = "60"))
    float PicturesPerSecond = 15.f;

    /** it only draws while the banana is this close */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (ClampMin = "0", Units = "cm"))
    float WatchDistance = 7000.f;

    /** the channel camera's picture size (small is cheap; it's a TV) */
    UPROPERTY(EditAnywhere, Category = "TV")
    FIntPoint CameraResolution = FIntPoint(320, 180);

    /** the finished picture's size */
    UPROPERTY(EditAnywhere, Category = "TV")
    FIntPoint ScreenResolution = FIntPoint(512, 288);

    /** the fly channel's lens (wide, like a fly's eye) */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (ClampMin = "30", ClampMax = "170", Units = "deg"))
    float FlyCamFOV = 110.f;

    /** the camera hops to another fly after this long */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (ClampMin = "1", Units = "s"))
    float SecondsPerFly = 8.f;

    /** the banana channel's camera: how far from the banana, and how high */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (ClampMin = "50", Units = "cm"))
    float BananaCamDistance = 480.f;

    UPROPERTY(EditAnywhere, Category = "TV", meta = (Units = "cm"))
    float BananaCamHeight = 170.f;

    /** how bright the screen glows on the room */
    UPROPERTY(EditAnywhere, Category = "TV", meta = (ClampMin = "0"))
    float GlowIntensity = 60.f;

public:
    AFlyTV();

    virtual void Tick(float DeltaTime) override;

    /** next channel (the remote does this). Brain TV is skipped unless the boss is alive */
    UFUNCTION(BlueprintCallable, Category = "TV")
    void NextChannel();

    /** what's on */
    UFUNCTION(BlueprintPure, Category = "TV")
    EFlyTVChannel GetChannel() const { return Channel; }
};

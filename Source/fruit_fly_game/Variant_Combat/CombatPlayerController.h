// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Styling/SlateColor.h"
#include "FlyGameHUDStyle.h"
#include "CombatPlayerController.generated.h"

class UInputMappingContext;
class ACombatCharacter;
class UVerticalBox;
class UWidget;

/**
 *  Simple Player Controller for a third person combat game
 *  Manages input mappings
 *  Respawns the player character at the checkpoint when it's destroyed
 */
UCLASS(abstract, Config="Game")
class ACombatPlayerController : public APlayerController
{
	GENERATED_BODY()

private:

	/** the big center message (eggs laid, you win). built on the HUD at start, hidden until needed */
	UPROPERTY()
	TObjectPtr<UVerticalBox> Announcement;

	/** how long the current center message has been up, and how long it stays (0 = none up) */
	float AnnouncementAge = 0.0f;
	float AnnouncementLength = 0.0f;

	/** shows a center message for Seconds: pops in, then fades out */
	void Announce(FlyGameHUDStyle::EAnnouncement Kind, const FString& Title, const FString& Subtitle, float Seconds);

	/** runs the pop in and fade out */
	void UpdateAnnouncement(float DeltaTime);

	/** the fly spawner's events, turned into center messages */
	void HandleEggsLaid(int32 ExtraFlies);
	void HandleAllGenerationsCleared();
	void HandleBossArrived(class AFlyBase* Boss);

	/** GEN and the generation number in WBP_HUD. hidden, except for a few seconds when a generation spawns */
	UPROPERTY()
	TArray<TObjectPtr<UWidget>> GenerationWidgets;

	/** how long GEN has been up (negative = not showing) */
	float GenerationShownFor = -1.0f;

	/** fades GEN in, holds it, fades it out */
	void UpdateGenerationPopup(float DeltaTime);

	/** Beth's brain picture (WBP_BrainView, top right) and the mood word under it (TXT_BrainMood) */
	UPROPERTY()
	TObjectPtr<UUserWidget> BrainView;

	UPROPERTY()
	TObjectPtr<class UTextBlock> BrainMood;

	/** the frame around the brain picture. game effects (the hit flash) go here, never on the brain itself */
	UPROPERTY()
	TObjectPtr<class UBorder> BrainFrame;

	/** the mood word's normal color (brain words). game words (HIT!, SPLAT) use Brain View Hit Color */
	FSlateColor BrainWordColor;

	/** the specimen tag in the brain picture's corner: DODGER / SNIFFER, and its neuron count */
	UPROPERTY()
	TObjectPtr<class UTextBlock> BrainKind;

	UPROPERTY()
	TObjectPtr<class UTextBlock> BrainNeurons;

	FString LastShownKind;
	int32 LastShownAlive = -1;

	/** the live layer on the brain picture: every neuron of a brain that runs nonstop (the boss), lighting up as it fires */
	UPROPERTY()
	TObjectPtr<class UImage> BrainLive;

	UPROPERTY()
	TObjectPtr<class UTexture2D> LastShownLivePicture;

	/** the swarm kill counter's number (e.g. 5/10) */
	UPROPERTY()
	TObjectPtr<class UTextBlock> KillCounter;
	int32 LastShownKills = -1;
	int32 LastShownSwarm = -1;

	/** shows how many of this generation are dead */
	void UpdateKillCounter();

	/** the dodger fly whose brain the picture is showing */
	TWeakObjectPtr<class ADodgerFly> BrainViewFly;

	/** last mood word and hit flash shown, so the picture only changes when they do */
	FString LastShownMood;
	float LastShownHitFlash = -1.0f;

	/** picks which fly to show (the one you just swung at, else the boss, else the one already shown, else the nearest)
	 *  and lights the brain picture with its activity */
	void UpdateBrainView();

protected:

	/** Input mapping context for this player */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Character class to respawn when the possessed pawn is destroyed */
	UPROPERTY(EditAnywhere, Category="Respawn")
	TSubclassOf<ACombatCharacter> CharacterClass;

	/** Transform to respawn the character at. Can be set to create checkpoints */
	FTransform RespawnTransform;

	/** false until a checkpoint (or the first spawn) sets RespawnTransform */
	bool bRespawnTransformSet = false;

	/** Beth's HUD (ripeness, hunger, generation). shown when the game starts */
	UPROPERTY(EditAnywhere, Category="HUD")
	TSoftClassPtr<UUserWidget> HUDWidgetClass = TSoftClassPtr<UUserWidget>(FSoftObjectPath(TEXT("/Game/FlyGame/UI/WBP_HUD.WBP_HUD_C")));

	/** the HUD on screen */
	UPROPERTY()
	TObjectPtr<UUserWidget> HUDWidget;

	/** center messages: how long each one stays up (YOU WIN stays twice as long) */
	UPROPERTY(EditAnywhere, Category="HUD|Messages", meta=(ClampMin="0.5", Units="s"))
	float MessageSeconds = 3.0f;

	/** center messages: size of the big line */
	UPROPERTY(EditAnywhere, Category="HUD|Messages", meta=(ClampMin="8"))
	float MessageTitleSize = 44.0f;

	/** center messages: size of the smaller line under it */
	UPROPERTY(EditAnywhere, Category="HUD|Messages", meta=(ClampMin="8"))
	float MessageSubtitleSize = 22.0f;

	/** center messages: how far down the screen they sit (0 = top, 0.5 = middle, 1 = bottom) */
	UPROPERTY(EditAnywhere, Category="HUD|Messages", meta=(ClampMin="0", ClampMax="1"))
	float MessageHeight = 0.35f;

	/** GEN popup: how long it stays up when a generation spawns, fade out included */
	UPROPERTY(EditAnywhere, Category="HUD|Messages", meta=(ClampMin="1", Units="s"))
	float GenerationShowSeconds = 5.0f;

	/** kill counter: height of the squashed fly icon (the number is sized to match) */
	UPROPERTY(EditAnywhere, Category="HUD|Kill Counter", meta=(ClampMin="8"))
	float KillCounterSize = 30.0f;

	/** brain picture and the word under it: size compared to how Beth made them (1 = her size) */
	UPROPERTY(EditAnywhere, Category="HUD|Brain View", meta=(ClampMin="0.2", ClampMax="2"))
	float BrainViewScale = 0.45f;

	/** brain picture: size of the specimen tag (DODGER / SNIFFER top left, neuron count bottom center). 1 = normal.
	 *  1.2 is the biggest that stays clear of the brain */
	UPROPERTY(EditAnywhere, Category="HUD|Brain View", meta=(ClampMin="0.3", ClampMax="1.2"))
	float BrainTagSize = 1.0f;

	/** brain picture: gap from the top and right edges of the screen */
	UPROPERTY(EditAnywhere, Category="HUD|Brain View", meta=(ClampMin="0"))
	float BrainViewMargin = 24.0f;

	/** brain picture: after you swing at a fly, it keeps showing that fly at least this long */
	UPROPERTY(EditAnywhere, Category="HUD|Brain View", meta=(ClampMin="0", Units="s"))
	float BrainViewSwingMemory = 3.0f;

	/** brain picture: a fly you killed stays up this long (SPLAT) before it moves on to the next fly */
	UPROPERTY(EditAnywhere, Category="HUD|Brain View", meta=(ClampMin="0", Units="s"))
	float BrainViewDeathHold = 1.0f;

	/** brain picture: the color the frame flashes when the fly gets hit (also HIT! and SPLAT) */
	UPROPERTY(EditAnywhere, Category="HUD|Brain View")
	FLinearColor BrainViewHitColor = FLinearColor(1.0f, 0.15f, 0.1f);

	/** last values sent to the HUD, so it only updates on change */
	float LastShownRipeness = -1.0f;
	float LastShownHunger = -1.0f;
	int32 LastShownGeneration = -1;

	/** the level's fly spawner: swarm hunger and generation come from it */
	TWeakObjectPtr<class AFlySpawner> FlySpawner;
	bool bLookedForSpawner = false;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Keeps the HUD in sync with the banana (runs every frame for the local player) */
	virtual void PlayerTick(float DeltaTime) override;

	/** Sends ripeness, swarm hunger and generation to the HUD (Beth's updateRipeness / updateHunger / updateGeneration) */
	void UpdateHUD();

	/** Initialize input bindings */
	virtual void SetupInputComponent() override;

	/** Pawn initialization */
	virtual void OnPossess(APawn* InPawn) override;

public:

	/** Updates the character respawn transform */
	void SetRespawnTransform(const FTransform& NewRespawn);

protected:

	/** Called if the possessed pawn is destroyed */
	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedActor);

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

};

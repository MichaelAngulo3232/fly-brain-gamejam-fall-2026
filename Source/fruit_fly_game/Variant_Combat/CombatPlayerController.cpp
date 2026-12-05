// Copyright Epic Games, Inc. All Rights Reserved.


#include "Variant_Combat/CombatPlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "CombatCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "Components/WidgetComponent.h"
#include "Components/VerticalBox.h"
#include "fruit_fly_game.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "UObject/UnrealType.h"
#include "EngineUtils.h"
#include "FlySpawner.h"
#include "FlyGameHUDStyle.h"
#include "DodgerFly.h"
#include "FlyEndMenu.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "HAL/IConsoleManager.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** calls a Blueprint function on a widget by name, passing Value as its first number input.
	 *  lets C++ use Beth's updateRipeness / updateHunger / updateGeneration without her widget being C++ */
	bool CallWidgetFunction(UUserWidget* Widget, FName FunctionName, double Value)
	{
		UFunction* Function = Widget ? Widget->FindFunction(FunctionName) : nullptr;
		if (!Function)
		{
			return false;
		}

		// space for the function's inputs, set up empty
		uint8* Params = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Function->ParmsSize, 1)));
		FMemory::Memzero(Params, Function->ParmsSize);
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			It->InitializeValue_InContainer(Params);
		}

		// put the value in the first number input (float, double or int)
		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			if (FNumericProperty* Number = CastField<FNumericProperty>(*It))
			{
				void* Slot = Number->ContainerPtrToValuePtr<void>(Params);
				if (Number->IsFloatingPoint())
				{
					Number->SetFloatingPointPropertyValue(Slot, Value);
				}
				else
				{
					Number->SetIntPropertyValue(Slot, static_cast<int64>(FMath::RoundToDouble(Value)));
				}
				break;
			}
		}

		Widget->ProcessEvent(Function, Params);

		for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
		{
			It->DestroyValue_InContainer(Params);
		}
		return true;
	}

	/** the first local player's controller, for the test commands */
	ACombatPlayerController* TestingController(UWorld* World)
	{
		return World ? Cast<ACombatPlayerController>(World->GetFirstPlayerController()) : nullptr;
	}

	FAutoConsoleCommandWithWorld SpoilBananaCommand(
		TEXT("Fly.SpoilBanana"),
		TEXT("Testing: the banana spoils right now (one banana off the bunch, or game over on the last one)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (ACombatPlayerController* Player = TestingController(World))
			{
				Player->SpoilBananaNow();
			}
		}));

	FAutoConsoleCommandWithWorld WinNowCommand(
		TEXT("Fly.WinNow"),
		TEXT("Testing: counts as clearing every generation (win message, menu hint)."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (ACombatPlayerController* Player = TestingController(World))
			{
				Player->WinNow();
			}
		}));

	/** sets a number variable on a Blueprint widget by name (Blueprint floats are doubles). false if it has none */
	bool SetWidgetNumber(UUserWidget* Widget, FName VariableName, double Value)
	{
		FProperty* Property = Widget ? Widget->GetClass()->FindPropertyByName(VariableName) : nullptr;
		if (FDoubleProperty* AsDouble = CastField<FDoubleProperty>(Property))
		{
			AsDouble->SetPropertyValue_InContainer(Widget, Value);
			return true;
		}
		if (FFloatProperty* AsFloat = CastField<FFloatProperty>(Property))
		{
			AsFloat->SetPropertyValue_InContainer(Widget, static_cast<float>(Value));
			return true;
		}
		return false;
	}

	/** one layer of the brain picture: Beth's variable for it (her Tick turns it into the image's opacity),
	 *  and the image's opacity directly too, in case her Tick doesn't handle that layer */
	void SetBrainLayer(UUserWidget* BrainView, FName VariableName, FName ImageName, float Activity)
	{
		SetWidgetNumber(BrainView, VariableName, Activity);
		if (UWidget* Layer = BrainView->GetWidgetFromName(ImageName))
		{
			Layer->SetRenderOpacity(Activity);
		}
	}
}

void ACombatPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// show Beth's HUD
	if (IsLocalPlayerController())
	{
		if (UClass* HUDClass = HUDWidgetClass.LoadSynchronous())
		{
			HUDWidget = CreateWidget<UUserWidget>(this, HUDClass);
			if (HUDWidget)
			{
				FlyGameHUDStyle::Apply(HUDWidget);   // fruity-horror look on top of Beth's layout

				// GEN starts hidden, it pops up when the first generation spawns
				for (UWidget* Widget : FlyGameHUDStyle::FindGenerationWidgets(HUDWidget))
				{
					Widget->SetRenderOpacity(0.0f);
					GenerationWidgets.Add(Widget);
				}
				UE_LOG(Logfruit_fly_game, Log, TEXT("HUD: GEN popup has %d widgets (the GEN title + the number)"), GenerationWidgets.Num());

				Announcement = FlyGameHUDStyle::MakeAnnouncement(HUDWidget, MessageTitleSize, MessageSubtitleSize, MessageHeight);

				// Beth's brain picture: top right, a bit smaller, mood word under it
				UBorder* Frame = nullptr;
				UTextBlock* Kind = nullptr;
				UTextBlock* Neurons = nullptr;
				BrainView = FlyGameHUDStyle::PlaceBrainView(HUDWidget, BrainViewScale, BrainViewMargin, BrainTagSize, Frame, Kind, Neurons);
				BrainFrame = Frame;
				BrainKind = Kind;
				BrainNeurons = Neurons;
				BrainLive = FlyGameHUDStyle::AddLiveBrainLayer(BrainView);   // the boss's live neurons, on top of her picture

				// swarm kill counter under the hunger bar
				KillCounter = FlyGameHUDStyle::MakeKillCounter(HUDWidget, KillCounterSize);

				// lives: the banana bunch on the ripeness bar, and the hint line for after the win
				BananasLeft = BananasInBunch;
				for (UImage* Banana : FlyGameHUDStyle::MakeBananaBunch(HUDWidget, BananasInBunch, BananaBunchSize, BananaBunchSpread))
				{
					BunchBananas.Add(Banana);
				}
				MenuHint = FlyGameHUDStyle::MakeHint(HUDWidget, 18.0f);
				Crosshair = FlyGameHUDStyle::MakeCrosshair(HUDWidget);   // the salt gun's, hidden until it's out
				HUDWidget->WidgetTree->ForEachWidget([this](UWidget* Widget)
				{
					UTextBlock* Text = Cast<UTextBlock>(Widget);
					if (!RipenessTitle.IsValid() && Text && Text->GetText().ToString().TrimStartAndEnd().ToUpper() == TEXT("RIPENESS"))
					{
						RipenessTitle = Text;
					}
				});
				BrainMood = Cast<UTextBlock>(HUDWidget->GetWidgetFromName(TEXT("TXT_BrainMood")));
				if (BrainMood)
				{
					BrainWordColor = BrainMood->GetColorAndOpacity();
				}
				UE_LOG(Logfruit_fly_game, Log, TEXT("HUD: brain picture %s, mood text %s"),
					BrainView ? TEXT("found") : TEXT("NOT FOUND"), BrainMood ? TEXT("found") : TEXT("NOT FOUND"));
				HUDWidget->AddToPlayerScreen(1);
			}
		}
		else
		{
			UE_LOG(Logfruit_fly_game, Warning, TEXT("HUD widget not found: %s"), *HUDWidgetClass.ToString());
		}

		// every salt gun shot gets dressed up as a spray of salt
		if (UWorld* World = GetWorld())
		{
			ActorSpawnedHandle = World->AddOnActorSpawnedHandler(
				FOnActorSpawned::FDelegate::CreateUObject(this, &ACombatPlayerController::HandleActorSpawned));
		}
	}
}

void ACombatPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ACombatPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateHUD();
	UpdateAnnouncement(DeltaTime);
	UpdateGenerationPopup(DeltaTime);
	UpdateBrainView();
	UpdateKillCounter();
	UpdateBananaDrop(DeltaTime);
	PlaceBunchAfterTitle();
	CheckMenuKey();
	UpdateSaltGun();
	UpdateSaltSprays(DeltaTime);
}

void ACombatPlayerController::PlaceBunchAfterTitle()
{
	UTextBlock* Title = RipenessTitle.Get();
	UCanvasPanel* HUDCanvas = HUDWidget ? Cast<UCanvasPanel>(HUDWidget->GetRootWidget()) : nullptr;
	UWidget* Bunch = BunchBananas.Num() > 0 && BunchBananas[0] ? BunchBananas[0]->GetParent() : nullptr;
	UCanvasPanelSlot* BunchSlot = Bunch ? Cast<UCanvasPanelSlot>(Bunch->Slot) : nullptr;
	if (!Title || !HUDCanvas || !BunchSlot || HUDWidget->GetWidgetFromName(TEXT("BananaBunchSpot")))
	{
		return;   // nothing to line up with (or the spot was placed by hand in the Designer)
	}
	const FGeometry& TitleBox = Title->GetCachedGeometry();
	const FGeometry& CanvasBox = HUDCanvas->GetCachedGeometry();
	const FVector2D TextSize = Title->GetDesiredSize();   // the word at its real (styled) size
	if (TitleBox.GetLocalSize().Y <= 0.0 || TextSize.X <= 0.0)
	{
		return;   // not drawn yet
	}

	// the bananas' size follows the word: Banana Bunch Scale times the line's height (skinny: 72% of the art's width)
	const float Height = static_cast<float>(TextSize.Y) * BananaBunchScale;
	if (!FMath::IsNearlyEqual(Height, BunchHeightShown, 0.1f))
	{
		BunchHeightShown = Height;
		for (UImage* Banana : BunchBananas)
		{
			const UTexture2D* Art = Banana ? Cast<UTexture2D>(Banana->GetBrush().GetResourceObject()) : nullptr;
			if (Art && Art->GetSizeY() > 0)
			{
				Banana->SetDesiredSizeOverride(FVector2D(Height * 0.72f * Art->GetSizeX() / Art->GetSizeY(), Height));
			}
		}
	}

	// where the title's box starts, in the HUD's own units. the word is drawn from there (left aligned), TextSize wide
	const FVector2D TitleTopLeft = CanvasBox.AbsoluteToLocal(TitleBox.GetAbsolutePosition());
	const double TitleMiddle = TitleTopLeft.Y + TitleBox.GetLocalSize().Y * 0.5;
	const FVector2D Spot(TitleTopLeft.X + TextSize.X + Height * 0.6, TitleMiddle - Height * 0.33);   // 0.33: centered on the letters
	if (!BunchSlot->GetPosition().Equals(Spot, 0.5) || BunchSlot->GetAnchors().Minimum != FVector2D::ZeroVector)
	{
		BunchSlot->SetAnchors(FAnchors(0.f, 0.f));
		BunchSlot->SetAlignment(FVector2D(0.0, 0.0));
		BunchSlot->SetPosition(Spot);
	}
}

void ACombatPlayerController::UpdateHUD()
{
	if (!HUDWidget)
	{
		return;
	}

	// ripeness bar: starts full (RIPE, right end) and drains left toward SPOILED as the banana gets hurt.
	// between dying and respawning there's no banana, so the last value stays up
	if (const ACombatCharacter* Banana = Cast<ACombatCharacter>(GetPawn()))
	{
		const float Ripeness = Banana->GetHealthPercent();   // 1 = ripe, 0 = spoiled
		if (Ripeness <= 0.0f && !bSpoiledCounted)
		{
			bSpoiledCounted = true;
			HandleSpoiled();
		}
		if (!FMath::IsNearlyEqual(Ripeness, LastShownRipeness, 0.001f))
		{
			LastShownRipeness = Ripeness;
			if (!CallWidgetFunction(HUDWidget, TEXT("updateRipeness"), Ripeness))
			{
				UE_LOG(Logfruit_fly_game, Warning, TEXT("HUD has no updateRipeness function"));
			}
		}
	}

	// swarm hunger and generation come from the level's fly spawner
	if (!FlySpawner.IsValid() && !bLookedForSpawner)
	{
		bLookedForSpawner = true;
		TActorIterator<AFlySpawner> It(GetWorld());   // first spawner in the level
		if (It)
		{
			FlySpawner = *It;

			// its events become the big center messages
			FlySpawner->OnEggsLaid.AddUObject(this, &ACombatPlayerController::HandleEggsLaid);
			FlySpawner->OnAllGenerationsCleared.AddUObject(this, &ACombatPlayerController::HandleAllGenerationsCleared);
			FlySpawner->OnBossArrived.AddUObject(this, &ACombatPlayerController::HandleBossArrived);
		}
	}
	if (FlySpawner.IsValid())
	{
		// hunger bar shows how FULL the swarm is: each generation arrives starving (empty, left end),
		// and every bite fills it right toward FULL
		const float Fullness = 1.0f - FlySpawner->GetSwarmHunger();   // swarm hunger: 1 = starving, 0 = stuffed
		if (!FMath::IsNearlyEqual(Fullness, LastShownHunger, 0.001f))
		{
			LastShownHunger = Fullness;
			CallWidgetFunction(HUDWidget, TEXT("updateHunger"), Fullness);
		}

		const int32 Generation = FlySpawner->GetGeneration();
		if (Generation != LastShownGeneration)
		{
			LastShownGeneration = Generation;
			CallWidgetFunction(HUDWidget, TEXT("updateGeneration"), Generation);
			if (Generation > 0)
			{
				GenerationShownFor = 0.0f;   // new generation just spawned: pop GEN up
			}
		}
	}
}

void ACombatPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// add the input mapping context
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}

	// only spawn touch controls on local player controllers
	if (IsLocalPlayerController() && ShouldUseTouchControls())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(Logfruit_fly_game, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void ACombatPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	bSpoiledCounted = false;   // a fresh banana

	// subscribe to the pawn's OnDestroyed delegate
	InPawn->OnDestroyed.AddDynamic(this, &ACombatPlayerController::OnPawnDestroyed);

	// no checkpoint yet: respawn where the banana first started (the kitchen has no checkpoints)
	if (!bRespawnTransformSet)
	{
		SetRespawnTransform(InPawn->GetActorTransform());
	}

	// hide the template's floating life bar over the banana, the HUD's ripeness bar shows health now.
	// hidden, not deleted: the character code crashes if that widget is missing.
	// done from here so the player's own files stay untouched
	TArray<UWidgetComponent*> Widgets;
	InPawn->GetComponents<UWidgetComponent>(Widgets);
	for (UWidgetComponent* Widget : Widgets)
	{
		if (Widget->GetFName() == TEXT("LifeBar"))
		{
			Widget->SetHiddenInGame(true);
		}
	}
}

void ACombatPlayerController::SetRespawnTransform(const FTransform& NewRespawn)
{
	// save the new respawn transform
	RespawnTransform = NewRespawn;
	bRespawnTransformSet = true;
}

void ACombatPlayerController::OnPawnDestroyed(AActor* DestroyedActor)
{
	// the last banana in the bunch is gone: game over instead of a new banana
	if (bGameOver)
	{
		ShowGameOver();
		return;
	}

	// spawn a new character at the respawn transform
	if (ACombatCharacter* RespawnedCharacter = GetWorld()->SpawnActor<ACombatCharacter>(CharacterClass, RespawnTransform))
	{
		// possess the character
		Possess(RespawnedCharacter);
	}
}

bool ACombatPlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

void ACombatPlayerController::Announce(FlyGameHUDStyle::EAnnouncement Kind, const FString& Title, const FString& Subtitle, float Seconds)
{
	if (!Announcement)
	{
		return;
	}

	FlyGameHUDStyle::SetAnnouncement(Announcement, Kind, Title, Subtitle);
	AnnouncementAge = 0.0f;
	AnnouncementLength = FMath::Max(Seconds, 0.5f);
	Announcement->SetRenderOpacity(0.0f);
	Announcement->SetVisibility(ESlateVisibility::HitTestInvisible);   // shows, but never blocks clicks
}

void ACombatPlayerController::UpdateAnnouncement(float DeltaTime)
{
	if (!Announcement || AnnouncementLength <= 0.0f)
	{
		return;
	}

	AnnouncementAge += DeltaTime;
	if (AnnouncementAge >= AnnouncementLength)
	{
		AnnouncementLength = 0.0f;
		Announcement->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	// pops in over 0.2 s (starts a bit big and settles), fades out over the last 0.6 s
	const float PopIn = FMath::Clamp(AnnouncementAge / 0.2f, 0.0f, 1.0f);
	const float FadeOut = FMath::Clamp((AnnouncementLength - AnnouncementAge) / 0.6f, 0.0f, 1.0f);
	Announcement->SetRenderOpacity(FMath::Min(PopIn, FadeOut));
	const float Scale = FMath::Lerp(1.3f, 1.0f, PopIn);
	Announcement->SetRenderScale(FVector2D(Scale, Scale));
}

void ACombatPlayerController::HandleEggsLaid(int32 ExtraFlies)
{
	Announce(FlyGameHUDStyle::EAnnouncement::EggsLaid, TEXT("THEY LAID EGGS IN YOU!"),
		FString::Printf(TEXT("+%d FLIES NEXT GENERATION"), ExtraFlies), MessageSeconds);
}

void ACombatPlayerController::HandleAllGenerationsCleared()
{
	Announce(FlyGameHUDStyle::EAnnouncement::Win, TEXT("YOU WIN"), TEXT("ALL GENERATIONS CLEARED"), MessageSeconds * 2.0f);

	// the kitchen is theirs: run around as long as they like, the menu (play again / quit) is one key away
	bWon = true;
	if (MenuHint)
	{
		MenuHint->SetText(FText::FromString(TEXT("P / OPTIONS:  PLAY AGAIN OR QUIT")));
		MenuHint->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void ACombatPlayerController::HandleSpoiled()
{
	if (bWon || bGameOver)
	{
		return;
	}

	// the front banana drops off the bunch
	BananasLeft = FMath::Max(BananasLeft - 1, 0);
	if (BunchBananas.IsValidIndex(BananasLeft) && BunchBananas[BananasLeft])
	{
		DroppingBanana = BananasLeft;
		DropTime = 0.0f;
	}

	if (BananasLeft > 0)
	{
		Announce(FlyGameHUDStyle::EAnnouncement::Spoiled, TEXT("SPOILED!"),
			BananasLeft == 1 ? FString(TEXT("LAST BANANA IN THE BUNCH")) : FString::Printf(TEXT("%d BANANAS LEFT IN THE BUNCH"), BananasLeft),
			MessageSeconds);
	}
	else
	{
		bGameOver = true;   // the game over screen comes up when the banana's body goes (OnPawnDestroyed)
		Announce(FlyGameHUDStyle::EAnnouncement::Spoiled, TEXT("SPOILED!"), TEXT("THAT WAS THE LAST ONE"), MessageSeconds);
	}
}

void ACombatPlayerController::ShowHouseMessage(FlyGameHUDStyle::EAnnouncement Kind, const FString& Title, const FString& Subtitle, float Seconds)
{
	if (bGameOver)
	{
		return;
	}
	Announce(Kind, Title, Subtitle, Seconds > 0.0f ? Seconds : MessageSeconds);
}

void ACombatPlayerController::SpoilBananaNow()
{
	if (ACombatCharacter* Banana = Cast<ACombatCharacter>(GetPawn()))
	{
		Banana->ApplyDamage(1000.0f, nullptr, Banana->GetActorLocation(), FVector::ZeroVector);
	}
}

void ACombatPlayerController::WinNow()
{
	if (!bWon)
	{
		HandleAllGenerationsCleared();
	}
}

void ACombatPlayerController::UpdateBananaDrop(float DeltaTime)
{
	if (DropTime < 0.0f || !BunchBananas.IsValidIndex(DroppingBanana) || !BunchBananas[DroppingBanana])
	{
		return;
	}

	// it falls off the stem: drops, tips over, fades (0.9 s)
	DropTime += DeltaTime;
	const float T = FMath::Clamp(DropTime / 0.9f, 0.0f, 1.0f);
	UImage* Banana = BunchBananas[DroppingBanana];
	Banana->SetRenderTranslation(FVector2D(0.0, BananaBunchSize * 1.4 * T * T));
	Banana->SetRenderTransformAngle(Banana->GetRenderTransformAngle() + 120.0f * DeltaTime);
	Banana->SetRenderOpacity(1.0f - T);
	if (T >= 1.0f)
	{
		Banana->SetVisibility(ESlateVisibility::Collapsed);
		DropTime = -1.0f;
		DroppingBanana = -1;
	}
}

void ACombatPlayerController::CheckMenuKey()
{
	if (OpenMenu && OpenMenu->IsInViewport())
	{
		return;   // the menu has the keys now (it closes itself)
	}
	OpenMenu = nullptr;
	if (bGameOver || !IsLocalPlayerController())
	{
		return;
	}

	// Esc stops the game in the editor, so P is the key to use there
	if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
	{
		OpenMenu = CreateWidget<UFlyEndMenu>(this, UFlyEndMenu::StaticClass());
		if (OpenMenu)
		{
			if (bWon)
			{
				OpenMenu->Open(EFlyEndMenu::Won, TEXT("YOU WIN"), TEXT("ALL GENERATIONS CLEARED"));
			}
			else
			{
				OpenMenu->Open(EFlyEndMenu::Paused, TEXT("PAUSED"), FString());
			}
		}
	}
}

void ACombatPlayerController::ShowGameOver()
{
	if (OpenMenu && OpenMenu->IsInViewport())
	{
		OpenMenu->RemoveFromParent();
	}
	if (MenuHint)
	{
		MenuHint->SetVisibility(ESlateVisibility::Collapsed);
	}

	// how far they got
	FString HowFar;
	if (FlySpawner.IsValid() && FlySpawner->GetGeneration() > 0)
	{
		HowFar = FString::Printf(TEXT("THE FLIES WON IN GENERATION %d OF %d"), FlySpawner->GetGeneration(), FlySpawner->GetNumGenerations());
	}
	OpenMenu = CreateWidget<UFlyEndMenu>(this, UFlyEndMenu::StaticClass());
	if (OpenMenu)
	{
		OpenMenu->Open(EFlyEndMenu::GameOver, TEXT("THE BUNCH IS GONE"), HowFar);
	}
}

void ACombatPlayerController::HandleBossArrived(AFlyBase* Boss)
{
	const ADodgerFly* BrainBoss = Cast<ADodgerFly>(Boss);
	const int32 Neurons = BrainBoss ? BrainBoss->GetNeuronCount() : 0;
	Announce(FlyGameHUDStyle::EAnnouncement::Boss, TEXT("THE BOSS IS HERE"),
		Neurons > 0 ? FString::Printf(TEXT("A WHOLE FLY BRAIN: %s NEURONS"), *FText::AsNumber(Neurons).ToString()) : FString(),
		MessageSeconds);
}

void ACombatPlayerController::UpdateGenerationPopup(float DeltaTime)
{
	if (GenerationShownFor < 0.0f)
	{
		return;
	}

	GenerationShownFor += DeltaTime;

	// fades in over 0.3 s, stays, fades out over the last second
	const float FadeIn = FMath::Clamp(GenerationShownFor / 0.3f, 0.0f, 1.0f);
	const float FadeOut = FMath::Clamp((GenerationShowSeconds - GenerationShownFor) / 1.0f, 0.0f, 1.0f);
	const float Opacity = FMath::Min(FadeIn, FadeOut);
	for (UWidget* Widget : GenerationWidgets)
	{
		if (Widget)
		{
			Widget->SetRenderOpacity(Opacity);
		}
	}

	if (GenerationShownFor >= GenerationShowSeconds)
	{
		GenerationShownFor = -1.0f;   // done, stays hidden until the next generation
	}
}

void ACombatPlayerController::UpdateBrainView()
{
	if (!BrainView)
	{
		return;
	}

	// which fly: the one you swung at most recently (if it was within Brain View Swing Memory),
	// else keep the one already shown, else the nearest one. so the picture doesn't jump between flies
	const double Now = GetWorld()->GetTimeSeconds();

	// a fly you just killed stays up for a moment (SPLAT), then the picture moves on
	ADodgerFly* Shown = BrainViewFly.Get();
	if (Shown && Shown->IsDead() && Now - Shown->GetDeathTime() > BrainViewDeathHold)
	{
		Shown = nullptr;
	}

	const APawn* Banana = GetPawn();
	ADodgerFly* SwungAt = nullptr;
	ADodgerFly* Nearest = nullptr;
	ADodgerFly* Boss = nullptr;
	double NearestDistance = TNumericLimits<double>::Max();
	for (TActorIterator<ADodgerFly> It(GetWorld()); It; ++It)
	{
		ADodgerFly* Fly = *It;
		if (Fly->IsDead())
		{
			continue;
		}
		if (Fly->IsBoss())
		{
			Boss = Fly;
		}
		if (Now - Fly->GetLastSwingTime() < BrainViewSwingMemory && (!SwungAt || Fly->GetLastSwingTime() > SwungAt->GetLastSwingTime()))
		{
			SwungAt = Fly;
		}
		if (Banana)
		{
			const double Distance = FVector::DistSquared(Fly->GetActorLocation(), Banana->GetActorLocation());
			if (Distance < NearestDistance)
			{
				NearestDistance = Distance;
				Nearest = Fly;
			}
		}
	}
	if (SwungAt && (!Shown || !Shown->IsDead() || SwungAt->GetLastSwingTime() > Shown->GetDeathTime()))
	{
		Shown = SwungAt;   // (a SPLAT stays up unless you swing at another fly after it died)
	}
	else if (Boss && (!Shown || !Shown->IsDead()))
	{
		Shown = Boss;      // while the boss is out, its brain is the one to watch
	}
	else if (!Shown)
	{
		Shown = Nearest;
	}
	BrainViewFly = Shown;

	// ---- the boss's live picture: every neuron, lit when it fires, brain damage drawn as lesions ----
	UTexture2D* LivePicture = Shown ? Shown->GetLiveBrainPicture() : nullptr;
	if (BrainLive && LivePicture != LastShownLivePicture)
	{
		if (LivePicture)
		{
			BrainLive->SetBrushResourceObject(LivePicture);
			BrainLive->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			BrainLive->SetVisibility(ESlateVisibility::Collapsed);
		}
		LastShownLivePicture = LivePicture;
	}

	// ---- the brain picture: ONLY real spikes from that fly's brain (all dark if there's no dodger fly) ----
	SetBrainLayer(BrainView, TEXT("DangerActivity"), TEXT("IMG_BrainDanger"), Shown ? Shown->GetDangerGlow() : 0.0f);
	SetBrainLayer(BrainView, TEXT("MoveActivity"), TEXT("IMG_BrainMove"), Shown ? Shown->GetMoveGlow() : 0.0f);
	SetBrainLayer(BrainView, TEXT("SmellActivity"), TEXT("IMG_BrainSmell"), Shown ? Shown->GetSmellGlow() : 0.0f);   // sniffers only, dodgers have no smell neurons

	// ---- game effects, kept off the brain: the frame around it flashes and pops when the fly gets hit ----
	const float HitFlash = Shown ? Shown->GetHitFlash() : 0.0f;
	if (BrainFrame && HitFlash != LastShownHitFlash)
	{
		FLinearColor FrameColor = BrainViewHitColor;
		FrameColor.A = 0.6f * HitFlash;
		BrainFrame->SetBrushColor(FrameColor);
		BrainFrame->SetRenderScale(FVector2D(1.0 + 0.06 * HitFlash));
		LastShownHitFlash = HitFlash;
	}

	// ---- the specimen tag: what kind of fly, and how many neurons its brain has (alive / all, once it's brain damaged) ----
	const FString Kind = Shown ? Shown->GetKindName() : FString();
	const int32 Alive = Shown ? Shown->GetAliveNeuronCount() : 0;
	if (Kind != LastShownKind || Alive != LastShownAlive)
	{
		const int32 NeuronCount = Shown ? Shown->GetNeuronCount() : 0;
		if (BrainKind)
		{
			BrainKind->SetText(FText::FromString(Kind));
		}
		if (BrainNeurons)
		{
			FText Count = FText::GetEmpty();
			if (NeuronCount > 0 && Alive < NeuronCount)
			{
				Count = FText::Format(FText::FromString(TEXT("{0} / {1} neurons")), FText::AsNumber(Alive), FText::AsNumber(NeuronCount));
			}
			else if (NeuronCount > 0)
			{
				Count = FText::Format(FText::FromString(TEXT("{0} neurons")), FText::AsNumber(NeuronCount));
			}
			BrainNeurons->SetText(Count);
		}
		LastShownKind = Kind;
		LastShownAlive = Alive;
	}

	// ---- the word under it: game events (HIT!, SPLAT) in red, otherwise what the brain is doing ----
	const FString GameWord = Shown ? Shown->GetGameWord() : FString();
	const FString Word = !GameWord.IsEmpty() ? GameWord : (Shown ? Shown->GetBrainWord() : FString());
	if (BrainMood && Word != LastShownMood)
	{
		BrainMood->SetText(FText::FromString(Word));
		BrainMood->SetColorAndOpacity(GameWord.IsEmpty() ? BrainWordColor : FSlateColor(BrainViewHitColor));
		LastShownMood = Word;
	}
}

void ACombatPlayerController::UpdateKillCounter()
{
	if (!KillCounter || !FlySpawner.IsValid())
	{
		return;
	}
	const int32 Swarm = FlySpawner->GetGenerationSize();
	const int32 Kills = FlySpawner->GetKilledThisGeneration();
	if (Kills != LastShownKills || Swarm != LastShownSwarm)
	{
		KillCounter->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Kills, Swarm)));
		LastShownKills = Kills;
		LastShownSwarm = Swarm;
	}
}

void ACombatPlayerController::UpdateSaltGun()
{
	ACombatCharacter* Banana = Cast<ACombatCharacter>(GetPawn());
	const bool bGunOut = Banana && !bGameOver && Banana->IsPistolEquipped();
	if (Crosshair)
	{
		Crosshair->SetVisibility(bGunOut ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// the salt gun model in this banana's hand (a new banana after a respawn has its own)
	UStaticMeshComponent* Gun = SaltGun.Get();
	if (Banana && (!Gun || Gun->GetOwner() != Banana))
	{
		Gun = nullptr;
		bAimingSaltGun = false;
		TInlineComponentArray<UStaticMeshComponent*> Meshes(Banana);
		for (UStaticMeshComponent* Mesh : Meshes)
		{
			if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == TEXT("SM_SaltGun"))
			{
				Gun = Mesh;
				break;
			}
		}
		SaltGun = Gun;
	}
	if (!Gun)
	{
		return;
	}

	if (!bGunOut)
	{
		// put away: back the way it sits in the hand
		if (bAimingSaltGun)
		{
			Gun->SetUsingAbsoluteRotation(false);
			Gun->SetRelativeRotation(SaltGunHandRotation);
			bAimingSaltGun = false;
		}
		return;
	}
	if (!bAimingSaltGun)
	{
		SaltGunHandRotation = Gun->GetRelativeRotation();
		Gun->SetUsingAbsoluteRotation(true);   // it stays in the hand, but its aim is ours, not the hand's
		bAimingSaltGun = true;
	}

	// point the barrel (the model's +X) at whatever is under the crosshair, the same spot the shot goes
	FVector Target = Gun->GetComponentLocation() + GetControlRotation().Vector() * 5000.0;
	if (PlayerCameraManager)
	{
		const FVector From = PlayerCameraManager->GetCameraLocation();
		const FVector To = From + PlayerCameraManager->GetCameraRotation().Vector() * 20000.0;
		FCollisionQueryParams AimParams(SCENE_QUERY_STAT(SaltGunAim), false, Banana);
		FHitResult AimHit;
		Target = GetWorld()->LineTraceSingleByChannel(AimHit, From, To, ECC_Visibility, AimParams) ? AimHit.ImpactPoint : To;
	}
	const FVector Barrel = Target - Gun->GetComponentLocation();
	if (!Barrel.IsNearlyZero())
	{
		Gun->SetWorldRotation(Barrel.Rotation());
	}
}

void ACombatPlayerController::HandleActorSpawned(AActor* Actor)
{
	// Will's salt gun fires BP_ShooterProjectile_Bullet
	if (Actor && Actor->GetClass()->GetName().Contains(TEXT("ShooterProjectile")))
	{
		NewSaltShots.Add(Actor);
	}
}

void ACombatPlayerController::MakeSaltSpray(AActor* Shot)
{
	USceneComponent* ShotRoot = Shot ? Shot->GetRootComponent() : nullptr;
	UStaticMesh* Grain = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!ShotRoot || !Grain)
	{
		return;
	}
	if (!SaltMaterial)
	{
		if (UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
		{
			SaltMaterial = UMaterialInstanceDynamic::Create(Plain, this);
			SaltMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.95f, 0.91f));
		}
	}

	// no ball: the shot is a cloud of grains now
	TInlineComponentArray<UStaticMeshComponent*> Meshes(Shot);
	for (UStaticMeshComponent* Mesh : Meshes)
	{
		Mesh->SetVisibility(false);
	}

	FFlySaltSpray Spray;
	Spray.Shot = Shot;
	for (int32 i = 0; i < SaltGrains; ++i)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Shot);
		Piece->SetStaticMesh(Grain);
		if (SaltMaterial)
		{
			Piece->SetMaterial(0, SaltMaterial);
		}
		Piece->SetMobility(EComponentMobility::Movable);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCastShadow(false);
		Piece->SetupAttachment(ShotRoot);
		Piece->RegisterComponent();
		Piece->SetWorldScale3D(FVector(SaltGrainSize * FMath::FRandRange(0.6f, 1.3f) / 100.0f));   // the cube is 100 cm
		Piece->SetWorldRotation(FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f)));
		Piece->SetWorldLocation(ShotRoot->GetComponentLocation());
		Spray.Grains.Add(Piece);

		// a cone: some grains lead, most trail behind, all fan out to the sides
		const FVector2D Side = FMath::RandPointInCircle(1.0f);
		Spray.Drift.Add(FVector(-FMath::Square(FMath::FRand()), Side.X, Side.Y));
	}
	SaltSprays.Add(MoveTemp(Spray));
}

void ACombatPlayerController::UpdateSaltSprays(float DeltaTime)
{
	// bullets fired since the last update
	for (const TWeakObjectPtr<AActor>& NewShot : NewSaltShots)
	{
		if (AActor* Shot = NewShot.Get())
		{
			MakeSaltSpray(Shot);
		}
	}
	NewSaltShots.Reset();

	for (int32 Index = SaltSprays.Num() - 1; Index >= 0; --Index)
	{
		FFlySaltSpray& Spray = SaltSprays[Index];
		AActor* Shot = Spray.Shot.Get();
		if (!Shot || Shot->IsActorBeingDestroyed())
		{
			SaltSprays.RemoveAtSwap(Index);   // its grains went with it
			continue;
		}
		Spray.Age += DeltaTime;

		// it hit something and stopped (or it's been flying for ages): the salt's spent
		const FVector Velocity = Shot->GetVelocity();
		if ((Spray.Age > 0.1f && Velocity.SizeSquared() < FMath::Square(100.0)) || Spray.Age > 4.0f)
		{
			for (const TWeakObjectPtr<UStaticMeshComponent>& Piece : Spray.Grains)
			{
				if (Piece.IsValid())
				{
					Piece->SetVisibility(false);
				}
			}
			SaltSprays.RemoveAtSwap(Index);
			continue;
		}

		// the cloud opens up as it flies, lined up with where it's going
		const float Open = FMath::Min(Spray.Age / SaltOpenSeconds, 1.0f);
		const float Width = SaltSpread * (0.15f + 0.85f * Open);
		const FRotator Heading = Velocity.IsNearlyZero() ? Shot->GetActorRotation() : Velocity.Rotation();
		const FTransform Frame(Heading, Shot->GetActorLocation());
		for (int32 GrainIndex = 0; GrainIndex < Spray.Grains.Num(); ++GrainIndex)
		{
			UStaticMeshComponent* Piece = Spray.Grains[GrainIndex].Get();
			if (!Piece)
			{
				continue;
			}
			const FVector& Drift = Spray.Drift[GrainIndex];
			Piece->SetWorldLocation(Frame.TransformPosition(FVector(Drift.X * SaltTrail * Open, Drift.Y * Width, Drift.Z * Width)));
		}
	}
}


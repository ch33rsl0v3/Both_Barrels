// Both Barrels

#include "RecoilCharacter.h"
#include "PelletTracers.h"
#include "BlastBalls.h"
#include "DoubleBarrelShotgun.h"
#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "BloodSubsystem.h"
#include "Components/AudioComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "UpgradeScreen.h"
#include "BloodThermometer.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "BBGameUserSettings.h"
#include "PauseMenu.h"
#include "AudioDevice.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "DeathScreen.h"
#include "FlamePickup.h"
#include "Camera/CameraShakeBase.h"
#include "Engine/DamageEvents.h"
#include "SwingingChandelier.h"

ARecoilCharacter::ARecoilCharacter()
{
	// no body: hide the arms and the full body mesh, the player only sees the shotgun
	GetFirstPersonMesh()->SetVisibility(false);
	GetMesh()->SetVisibility(false);

	// the template camera sits on the arms' head bone; with no arms it goes on the capsule
	GetFirstPersonCameraComponent()->SetupAttachment(GetCapsuleComponent());
}

void ARecoilCharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyMovementSettings();

	GetFirstPersonCameraComponent()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, EyeHeight), FRotator::ZeroRotator);

	// the whole picture goes through the style filter on our camera, so every level gets it
	if (StyleMaterial)
	{
		StyleInstance = UMaterialInstanceDynamic::Create(StyleMaterial, this);
		StyleInstance->SetScalarParameterValue(TEXT("Otherworld"), 0.0f);
		GetFirstPersonCameraComponent()->PostProcessSettings.AddBlendable(StyleInstance, 1.0f);
	}

	if (StartingWeapon)
	{
		AddWeaponClass(StartingWeapon);
	}

	// rust paint: a top-down mask of the level around where we start, the style filter reads it by world position
	RustOrigin = FVector2D(GetActorLocation());
	RustMask = UKismetRenderingLibrary::CreateRenderTarget2D(this, RustMaskSize, RustMaskSize, RTF_RGBA8, FLinearColor::Black);

	if (StyleInstance && RustMask)
	{
		StyleInstance->SetTextureParameterValue(TEXT("RustMask"), RustMask);
		StyleInstance->SetVectorParameterValue(TEXT("RustOrigin"), FLinearColor(RustOrigin.X, RustOrigin.Y, 0.0f));
		StyleInstance->SetScalarParameterValue(TEXT("RustExtent"), RustMaskExtent);
	}

	if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
	{
		KillHandle = Blood->OnKill.AddUObject(this, &ARecoilCharacter::OnGoreKill);
		BloodHandle = Blood->OnBloodEarned.AddUObject(this, &ARecoilCharacter::EarnBlood);
	}

	TakenTimes.Init(0, UpgradePool.Num());

	// a fresh run: every candle burns, the clock and the height start here
	Candles = MaxCandles;
	RunStartTime = GetWorld()->GetTimeSeconds();
	StartHeight = GetActorLocation().Z;
	BestHeight = StartHeight;

	if (bStartUpgrade)
	{
		bFreeOffer = true;
		OfferAt = GetWorld()->GetRealTimeSeconds() + StartUpgradeDelay;
	}

	SetRustPaint(bRustPaint);

	// wind loops quietly from the start and only gets louder with speed
	if (WindSound)
	{
		Wind = UGameplayStatics::CreateSound2D(this, WindSound, 1.0f, 1.0f, 0.0f, nullptr, false, false);

		if (Wind)
		{
			Wind->SetVolumeMultiplier(0.0f);
			Wind->Play();
		}
	}

	if (MusicTrack)
	{
		Music = UGameplayStatics::CreateSound2D(this, MusicTrack, MusicVolume, 1.0f, 0.0f, nullptr, false, false);

		if (Music)
		{
			// the music has its own volume slider, and keeps playing under the pause menu so you hear it change
			Music->SoundClassOverride = MusicClass;
			Music->bIsUISound = true;
			Music->Play();
		}
	}

	// the volume mix stays on for the whole level, the sliders only change its numbers
	if (SettingsMix)
	{
		UGameplayStatics::PushSoundMixModifier(this, SettingsMix);
	}

	ApplyPlayerSettings();
}

void ARecoilCharacter::ApplyPlayerSettings()
{
	const UBBGameUserSettings* Settings = UBBGameUserSettings::Get();

	if (!Settings)
	{
		return;
	}

	// master: the whole audio device of this world
	if (FAudioDeviceHandle AudioDevice = GetWorld()->GetAudioDevice())
	{
		AudioDevice->SetTransientPrimaryVolume(Settings->MasterVolume);
	}

	// music and effects: our mix overrides the volume of each class
	if (SettingsMix && MusicClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(this, SettingsMix, MusicClass, Settings->MusicVolume, 1.0f, 0.0f, false);
	}

	if (SettingsMix && EffectsClass)
	{
		UGameplayStatics::SetSoundMixClassOverride(this, SettingsMix, EffectsClass, Settings->EffectsVolume, 1.0f, 0.0f, false);
	}

	// the world camera only: the gun is drawn with its own first person field of view and doesn't stretch
	GetFirstPersonCameraComponent()->SetFieldOfView(Settings->FieldOfView);
}

void ARecoilCharacter::DoAim(float Yaw, float Pitch)
{
	float Scale = 1.0f;
	float PitchSign = 1.0f;

	if (const UBBGameUserSettings* Settings = UBBGameUserSettings::Get())
	{
		Scale = Settings->MouseSensitivity;
		PitchSign = Settings->bInvertMouseY ? -1.0f : 1.0f;
	}

	Super::DoAim(Yaw * Scale, Pitch * Scale * PitchSign);
}

void ARecoilCharacter::OpenPauseMenu()
{
	APlayerController* PlayerController = Cast<APlayerController>(GetController());

	// the level up windows are a pause of their own
	if (!PlayerController || PauseMenu || bChoosing)
	{
		return;
	}

	PauseMenu = CreateWidget<UPauseMenu>(PlayerController, UPauseMenu::StaticClass());
	PauseMenu->Open(this, MenuArt);
	PauseMenu->AddToViewport(20);

	PlayerController->SetPause(true);

	// keys go to the menu (Esc / P back), the mouse is free in the middle of the screen
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(PauseMenu->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	PlayerController->SetInputMode(InputMode);
	PlayerController->SetShowMouseCursor(true);

	int32 Width = 0;
	int32 Height = 0;
	PlayerController->GetViewportSize(Width, Height);
	PlayerController->SetMouseLocation(Width / 2, Height / 2);
}

void ARecoilCharacter::ClosePauseMenu()
{
	if (PauseMenu)
	{
		PauseMenu->RemoveFromParent();
		PauseMenu = nullptr;
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->SetPause(false);
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->SetShowMouseCursor(false);
	}
}

void ARecoilCharacter::MusicVol(float Volume)
{
	MusicVolume = FMath::Max(Volume, 0.0f);

	if (Music)
	{
		Music->SetVolumeMultiplier(MusicVolume);
	}
}

void ARecoilCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
	{
		Blood->OnKill.Remove(KillHandle);
		Blood->OnBloodEarned.Remove(BloodHandle);
	}

	if (SettingsMix)
	{
		UGameplayStatics::PopSoundMixModifier(this, SettingsMix);
	}

	Super::EndPlay(EndPlayReason);
}

void ARecoilCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// speed feel: 0 below SpeedEffectFrom, 1 at SpeedEffectFull. Rises fast, fades a bit slower
	const float Target = FMath::GetMappedRangeValueClamped(FVector2D(SpeedEffectFrom, SpeedEffectFull), FVector2D(0.0f, 1.0f), GetVelocity().Size());
	SpeedAlpha = FMath::FInterpTo(SpeedAlpha, Target, DeltaSeconds, Target > SpeedAlpha ? 10.0f : 4.0f);

	if (StyleInstance)
	{
		StyleInstance->SetScalarParameterValue(TEXT("SpeedLines"), SpeedAlpha);
	}

	if (Wind)
	{
		Wind->SetVolumeMultiplier(SpeedAlpha * 0.9f);
		Wind->SetPitchMultiplier(0.8f + 0.5f * SpeedAlpha);
	}

	// the thermometer goes on screen once a player controls us
	if (!Thermometer && ThermometerMaterial)
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
		{
			Thermometer = CreateWidget<UBloodThermometer>(PlayerController, UBloodThermometer::StaticClass());
			Thermometer->BarMaterial = ThermometerMaterial;
			Thermometer->AddToViewport();
		}
	}

	// the candles too
	if (!CandleHUD)
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
		{
			ShowCandles(PlayerController);
		}
	}

	// and the arrows that warn about attacks from off screen
	if (!ThreatHUD)
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
		{
			ThreatHUD = CreateWidget<UThreatHUD>(PlayerController, UThreatHUD::StaticClass());
			ThreatHUD->Setup(ThreatArt);
			ThreatHUD->AddToViewport(2);
		}
	}

	BestHeight = FMath::Max(BestHeight, GetActorLocation().Z);

	// the death screen waits for the slow motion to show the fall
	if (DeathScreenAt >= 0.0f && GetWorld()->GetRealTimeSeconds() >= DeathScreenAt)
	{
		OpenDeathScreen();
	}

	// real time, so the hit stop slow-mo after the kill doesn't stretch the wait
	if (OfferAt >= 0.0f && GetWorld()->GetRealTimeSeconds() >= OfferAt)
	{
		OfferAt = -1.0f;
		OfferUpgrades();
	}

	if (bStuck)
	{
		UpdateWallStick(DeltaSeconds);
	}

	if (GetCharacterMovement()->IsFalling())
	{
		AirVelocity = GetVelocity();
	}
}

void ARecoilCharacter::BaseChange()
{
	Super::BaseChange();

	if (const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(GetMovementBaseObject()))
	{
		if (ASwingingChandelier* Chandelier = ASwingingChandelier::FindOwning(Base->GetOwner()))
		{
			Chandelier->PlayerLanded(AirVelocity);
		}
	}
}

void ARecoilCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// look, move, jump and the single barrel FireAction are bound by the parents
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EnhancedInputComponent->BindAction(FireBothAction, ETriggerEvent::Started, this, &ARecoilCharacter::DoFireBoth);
		EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &ARecoilCharacter::DoReload);

		if (PauseAction)
		{
			EnhancedInputComponent->BindAction(PauseAction, ETriggerEvent::Started, this, &ARecoilCharacter::OpenPauseMenu);
		}
	}
}

void ARecoilCharacter::ApplyMovementSettings()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();

	Movement->BrakingDecelerationFalling = AirBraking;
	Movement->GravityScale = FlyGravityScale;
	Movement->MaxWalkSpeed = LightStepSpeed;

	// no steering in the air, only recoil
	Movement->AirControl = 0.0f;
}

void ARecoilCharacter::DoMove(float Right, float Forward)
{
	if (bLightStep)
	{
		Super::DoMove(Right, Forward);
	}
}

void ARecoilCharacter::DoJumpStart()
{
	if (bLightStep)
	{
		Super::DoJumpStart();
	}
}

void ARecoilCharacter::DoFireBoth()
{
	if (Shotgun && !IsDead())
	{
		// right mouse empties every loaded barrel at once
		Shotgun->FireBarrels(Shotgun->GetBarrelCount());
	}
}

void ARecoilCharacter::DoReload()
{
	if (Shotgun && !IsDead())
	{
		Shotgun->StartReload();
	}
}

void ARecoilCharacter::AttachWeaponMeshes(AShooterWeapon* Weapon)
{
	Weapon->AttachToComponent(GetFirstPersonCameraComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
}

void ARecoilCharacter::AddWeaponRecoil(float Recoil)
{
	ApplyRecoil(Recoil);
}

void ARecoilCharacter::ApplyRecoil(float Strength)
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();


	// gecko: a shot off the wall throws harder, and lets go of it
	if (bStuck)
	{
		Strength *= GeckoKick;
		LetGoOfWall();
	}

	// push opposite to where we look
	const FVector Push = -GetControlRotation().Vector() * Strength;

	FVector Velocity = Movement->Velocity;

	// shooting down while falling: cancel part of the fall first, so the shot always feels like a jump
	if (Push.Z > 0.0f && Velocity.Z < 0.0f)
	{
		Velocity.Z *= 1.0f - FallCancel;
	}

	Velocity += Push;

	// on the ground, always lift off a bit, or friction stops a sideways shot right away
	if (Movement->IsMovingOnGround())
	{
		Velocity.Z = FMath::Max(Velocity.Z, GroundPop);
	}

	Velocity = Velocity.GetClampedToMaxSize(MaxFlySpeed);

	// override both: we already added the old velocity ourselves
	LaunchCharacter(Velocity, true, true);
}

void ARecoilCharacter::OnWeaponActivated(AShooterWeapon* Weapon)
{
	Super::OnWeaponActivated(Weapon);

	Shotgun = Cast<ADoubleBarrelShotgun>(Weapon);

	// the shotgun keeps its hand-painted look: the style filter skips pixels with this stencil
	if (Shotgun)
	{
		TArray<UPrimitiveComponent*> Parts;
		Shotgun->GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* Part : Parts)
		{
			// tracers, bolts and fireballs fly in the world with their own stencils, they are not part of the gun's look
			if (Part->IsA<UPelletTracers>() || Part->IsA<UBlastBalls>())
			{
				continue;
			}

			Part->SetRenderCustomDepth(true);
			Part->SetCustomDepthStencilValue(UnfilteredStencil);
		}
	}
}

void ARecoilCharacter::OnWeaponDeactivated(AShooterWeapon* Weapon)
{
	Super::OnWeaponDeactivated(Weapon);

	if (Weapon == Shotgun)
	{
		Shotgun = nullptr;
	}
}

void ARecoilCharacter::LightStep(bool bEnabled)
{
	bLightStep = bEnabled;
}

void ARecoilCharacter::Skin(int32 Index)
{
	if (Shotgun)
	{
		Shotgun->SetSkin(Index);
	}
}

void ARecoilCharacter::ReloadTime(float Seconds)
{
	if (Shotgun)
	{
		Shotgun->SetReloadTime(Seconds);
	}
}

void ARecoilCharacter::Barrels(int32 Count)
{
	if (Shotgun)
	{
		Shotgun->SetBarrelCount(Count);
	}
}

void ARecoilCharacter::BarrelLength(float Length)
{
	if (Shotgun)
	{
		Shotgun->SetBarrelLength(Length);
	}
}

void ARecoilCharacter::SetOtherworld(float Alpha, float BlendTime)
{
	if (!StyleInstance)
	{
		return;
	}

	// at once: just set it (a zone does this every frame while you are inside)
	if (BlendTime <= 0.0f)
	{
		GetWorldTimerManager().ClearTimer(OtherworldTimer);
		StyleInstance->SetScalarParameterValue(TEXT("Otherworld"), FMath::Clamp(Alpha, 0.0f, 1.0f));
		return;
	}

	OtherworldFrom = StyleInstance->K2_GetScalarParameterValue(TEXT("Otherworld"));
	OtherworldTo = FMath::Clamp(Alpha, 0.0f, 1.0f);
	OtherworldStartTime = GetWorld()->GetTimeSeconds();
	OtherworldBlendTime = FMath::Max(BlendTime, 0.0f);

	GetWorldTimerManager().SetTimer(OtherworldTimer, this, &ARecoilCharacter::UpdateOtherworld, 0.02f, true);
	UpdateOtherworld();
}

void ARecoilCharacter::UpdateOtherworld()
{
	const float Progress = OtherworldBlendTime > 0.0f ? FMath::Clamp((GetWorld()->GetTimeSeconds() - OtherworldStartTime) / OtherworldBlendTime, 0.0f, 1.0f) : 1.0f;

	StyleInstance->SetScalarParameterValue(TEXT("Otherworld"), FMath::Lerp(OtherworldFrom, OtherworldTo, FMath::SmoothStep(0.0f, 1.0f, Progress)));

	if (Progress >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(OtherworldTimer);
	}
}

void ARecoilCharacter::Otherworld(float Alpha)
{
	SetOtherworld(Alpha);
}

void ARecoilCharacter::SetRustPaint(bool bEnabled)
{
	bRustPaint = bEnabled;

	if (StyleInstance)
	{
		StyleInstance->SetScalarParameterValue(TEXT("RustPaint"), bRustPaint ? 1.0f : 0.0f);
	}

	// switching off washes the world clean
	if (!bRustPaint && RustMask)
	{
		UKismetRenderingLibrary::ClearRenderTarget2D(this, RustMask, FLinearColor::Black);
		RustSpots.Reset();
		GetWorldTimerManager().ClearTimer(RustTimer);
	}
}

void ARecoilCharacter::RustPaint(bool bEnabled)
{
	SetRustPaint(bEnabled);
}

void ARecoilCharacter::OnGoreKill(const FVector& Location, float Size)
{
	++Kills;

	// now and then a kill leaves a loose flame behind, more often when only one candle burns
	if (FlameClass && !bRunOver)
	{
		const float Chance = (FlameDropChance + FlameDropGrowth * DryKills) * (Candles == 1 ? LastCandleDropScale : 1.0f);
		DryKills = Candles < MaxCandles ? DryKills + 1 : 0;

		if (FMath::FRand() < Chance)
		{
			DryKills = 0;

			FActorSpawnParameters SpawnParams;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<AFlamePickup>(FlameClass, Location, FRotator::ZeroRotator, SpawnParams);
		}
	}

	if (!bRustPaint || !RustMask || !RustBrush)
	{
		return;
	}

	RustSpots.Add({ FVector2D(Location), RustRadius * FMath::FRandRange(0.8f, 1.2f), FMath::FRandRange(0.0f, 360.0f), static_cast<float>(GetWorld()->GetTimeSeconds()) });

	if (!GetWorldTimerManager().IsTimerActive(RustTimer))
	{
		GetWorldTimerManager().SetTimer(RustTimer, this, &ARecoilCharacter::UpdateRustPaint, 0.02f, true);
	}

	UpdateRustPaint();
}

void ARecoilCharacter::UpdateRustPaint()
{
	const float Now = GetWorld()->GetTimeSeconds();

	UCanvas* Canvas = nullptr;
	FVector2D CanvasSize;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, RustMask, Canvas, CanvasSize, Context);

	for (const FRustSpot& Spot : RustSpots)
	{
		// spreads fast at first, then creeps to full size
		const float Grow = FMath::InterpEaseOut(0.15f, 1.0f, FMath::Clamp((Now - Spot.StartTime) / RustGrowTime, 0.0f, 1.0f), 2.5f);

		// world XY to mask pixels: the mask is RustMaskExtent wide, centred on RustOrigin
		const FVector2D Pixel = ((Spot.Center - RustOrigin) / RustMaskExtent + 0.5f) * CanvasSize;
		const float Fraction = Spot.Radius * 2.0f * Grow / RustMaskExtent;
		const FVector2D Diameter = FVector2D(Fraction, Fraction) * CanvasSize;

		// white over what is there: drawing the same stain again only makes it whiter
		Canvas->K2_DrawTexture(RustBrush, Pixel - Diameter * 0.5f, Diameter, FVector2D::ZeroVector, FVector2D::UnitVector,
			FLinearColor::White, BLEND_Translucent, Spot.Rotation, FVector2D(0.5f, 0.5f));
	}

	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);

	// grown stains are done
	RustSpots.RemoveAll([this, Now](const FRustSpot& Spot) { return Now - Spot.StartTime > RustGrowTime; });

	if (RustSpots.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(RustTimer);
	}
}

// ---------- blood level ----------

void ARecoilCharacter::EarnBlood(float Amount)
{
	// a skull that burns out after you died gives nothing
	if (bRunOver)
	{
		return;
	}

	BloodAmount += Amount;

	// blood loads: a kill while flying puts a shell back
	if (bBloodLoads && Shotgun && GetCharacterMovement()->IsFalling())
	{
		Shotgun->AddShells(1);
	}

	// not right away: first let the enemy burst and the blood run into the thermometer
	if (!bChoosing && OfferAt < 0.0f && BloodAmount >= BloodForLevel())
	{
		OfferAt = GetWorld()->GetRealTimeSeconds() + OfferDelay;
	}
}

void ARecoilCharacter::Bleed(float Amount)
{
	EarnBlood(Amount);
}

TArray<int32> ARecoilCharacter::BuildOffer(const TArray<int32>& Skip) const
{
	// what can still be taken, sorted four ways: gun or body, something new or one more level of what you have
	TArray<int32> NewGun;
	TArray<int32> MoreGun;
	TArray<int32> NewMutations;
	TArray<int32> MoreMutations;

	for (int32 Index = 0; Index < UpgradePool.Num(); ++Index)
	{
		const FUpgradeCard& Card = UpgradePool[Index];

		if (!TakenTimes.IsValidIndex(Index) || TakenTimes[Index] >= Card.MaxTimes)
		{
			continue;
		}

		if (Card.Kind == EUpgradeKind::ExtraBarrel && Shotgun && Shotgun->GetBarrelCount() >= Shotgun->GetMaxBarrels())
		{
			continue;
		}

		// no more candles than the HUD has pictures for
		if (Card.Kind == EUpgradeKind::Tallow && MaxCandles >= CandleArt.Candles.Num())
		{
			continue;
		}

		// the windows the lizard tail just dropped don't come right back
		if (Skip.Contains(Index))
		{
			continue;
		}

		const bool bOwned = TakenTimes[Index] > 0;

		if (Card.bMutation)
		{
			(bOwned ? MoreMutations : NewMutations).Add(Index);
		}
		else
		{
			(bOwned ? MoreGun : NewGun).Add(Index);
		}
	}

	// takes a random card out of the first list that has any, INDEX_NONE if all of them are empty
	auto TakeFrom = [](std::initializer_list<TArray<int32>*> Lists) -> int32
	{
		for (TArray<int32>* List : Lists)
		{
			if (List->Num() > 0)
			{
				const int32 At = FMath::RandRange(0, List->Num() - 1);
				const int32 Card = (*List)[At];
				List->RemoveAtSwap(At);
				return Card;
			}
		}

		return INDEX_NONE;
	};

	// three windows: one grows something you already have, the others bring new things.
	// Whatever list runs dry, the other one fills in
	TArray<int32> Offer;
	Offer.Add(TakeFrom({ &MoreGun, &NewGun }));
	Offer.Add(TakeFrom({ &NewGun, &MoreGun }));
	Offer.Add(TakeFrom({ &NewGun, &MoreGun }));
	Offer.Remove(INDEX_NONE);

	// every few levels the middle window is flesh: a mutation. It also fills in when the gun has nothing left to give
	const bool bMutationLevel = Level % MutationEveryLevel == 0 || bForceMutation;
	const int32 Mutation = bMutationLevel || Offer.Num() < 3 ? TakeFrom({ &NewMutations, &MoreMutations }) : INDEX_NONE;

	if (Mutation != INDEX_NONE && Offer.Num() == 3)
	{
		// it pushes out the last window: the first one, the growing one, stays
		Offer.Pop();
	}

	// the growing window should not always hang on the left
	for (int32 Index = Offer.Num() - 1; Index > 0; --Index)
	{
		Offer.Swap(Index, FMath::RandRange(0, Index));
	}

	if (Mutation != INDEX_NONE)
	{
		Offer.Insert(Mutation, FMath::Min(1, Offer.Num()));
	}

	// the gun has nothing left: the body fills the empty windows
	while (Offer.Num() < 3)
	{
		const int32 More = TakeFrom({ &NewMutations, &MoreMutations });

		if (More == INDEX_NONE)
		{
			break;
		}

		Offer.Add(More);
	}

	return Offer;
}

TArray<FCardLook> ARecoilCharacter::GetWindowLooks(const TArray<int32>& Offer) const
{
	TArray<FCardLook> Looks;

	for (const int32 CardIndex : Offer)
	{
		const FUpgradeCard& Card = UpgradePool[CardIndex];

		FCardLook Look;
		Look.Frame = Card.bMutation ? FleshFrame : GunFrame;
		Look.Icon = bShowIcons && Card.Icon ? Card.Icon.Get() : UnknownIcon.Get();
		Look.Name = Card.Name;
		Look.Plus = Card.Plus;
		Look.Cost = Card.Cost;
		Look.bMutation = Card.bMutation;

		// a window that grows what you have wears a medallion with the level it brings: taken once, it offers II
		const int32 RankIndex = TakenTimes[CardIndex] - 1;
		Look.Rank = RankPictures.IsValidIndex(RankIndex) ? RankPictures[RankIndex].Get() : nullptr;

		Looks.Add(Look);
	}

	return Looks;
}

void ARecoilCharacter::OfferUpgrades()
{
	if (bRunOver)
	{
		return;
	}

	const TArray<int32> Offer = BuildOffer({});

	if (Offer.Num() == 0)
	{
		// nothing left to give: the level still goes up, and the next one is checked right away
		PayForLevel();

		if (BloodAmount >= BloodForLevel())
		{
			OfferAt = GetWorld()->GetRealTimeSeconds();
		}

		return;
	}

	// without the window material the screen would be empty and the game paused for good: give the first card instead
	if (!ensureMsgf(CardMaterial, TEXT("BP_RecoilCharacter has no CardMaterial: the level-up windows can't be drawn")))
	{
		Take(Offer[0]);
		PayForLevel();
		return;
	}

	APlayerController* PlayerController = Cast<APlayerController>(GetController());

	if (!PlayerController)
	{
		// no one to show it to yet: try again next frame
		OfferAt = GetWorld()->GetRealTimeSeconds();
		return;
	}

	bChoosing = true;
	CurrentOffer = Offer;
	RerollsLeft = RerollsPerChoice;

	FCardStyle Style;
	Style.Material = CardMaterial;
	Style.BreakSound = WindowBreakSound;
	Style.TitleFont = MenuArt.TitleFont;
	Style.TextFont = MenuArt.TextFont;
	Style.CostStrip = CostStrip;

	UpgradeScreen = CreateWidget<UUpgradeScreen>(PlayerController, UUpgradeScreen::StaticClass());
	UpgradeScreen->Open(this, Style, GetWindowLooks(Offer), Offer);
	UpgradeScreen->SetRerolls(RerollsLeft, GetRerollPicture(RerollsLeft));
	UpgradeScreen->AddToViewport(10);

	// everything stops; the mouse is free and starts in the middle, between the windows
	PlayerController->SetPause(true);

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(UpgradeScreen->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	PlayerController->SetInputMode(InputMode);
	PlayerController->SetShowMouseCursor(true);

	int32 Width = 0;
	int32 Height = 0;
	PlayerController->GetViewportSize(Width, Height);
	PlayerController->SetMouseLocation(Width / 2, Height * 3 / 4);
}

void ARecoilCharacter::RerollOffer()
{
	if (!bChoosing || !UpgradeScreen || RerollsLeft <= 0)
	{
		return;
	}

	// new windows, none of the ones hanging now
	const TArray<int32> Offer = BuildOffer(CurrentOffer);

	if (Offer.Num() == 0)
	{
		return;
	}

	--RerollsLeft;
	CurrentOffer = Offer;

	UpgradeScreen->Reroll(GetWindowLooks(Offer), Offer);
	UpgradeScreen->SetRerolls(RerollsLeft, GetRerollPicture(RerollsLeft));
}

void ARecoilCharacter::PickCard(int32 CardIndex)
{
	if (!bChoosing || !UpgradePool.IsValidIndex(CardIndex))
	{
		return;
	}

	++TakenTimes[CardIndex];
	ApplyUpgrade(UpgradePool[CardIndex]);
	bForceMutation = false;

	PayForLevel();
}

void ARecoilCharacter::PayForLevel()
{
	if (bFreeOffer)
	{
		bFreeOffer = false;
		return;
	}

	BloodAmount -= BloodForLevel();
	++Level;
}

void ARecoilCharacter::FinishChoice()
{
	bChoosing = false;

	if (UpgradeScreen)
	{
		UpgradeScreen->RemoveFromParent();
		UpgradeScreen = nullptr;
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->SetPause(false);
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->SetShowMouseCursor(false);
	}

	// enough blood for one more level already
	if (BloodAmount >= BloodForLevel())
	{
		OfferUpgrades();
	}
}

void ARecoilCharacter::Pick(int32 Window)
{
	if (UpgradeScreen)
	{
		UpgradeScreen->PickSlot(Window);
	}
}

void ARecoilCharacter::Reroll()
{
	RerollOffer();
}

void ARecoilCharacter::Take(int32 CardIndex)
{
	if (UpgradePool.IsValidIndex(CardIndex))
	{
		++TakenTimes[CardIndex];
		ApplyUpgrade(UpgradePool[CardIndex]);
	}
}

void ARecoilCharacter::ApplyUpgrade(const FUpgradeCard& Card)
{
	switch (Card.Kind)
	{
	case EUpgradeKind::ExtraBarrel:
		// one more shell
		if (Shotgun)
		{
			Shotgun->SetBarrelCount(Shotgun->GetBarrelCount() + 1);
		}
		break;

	case EUpgradeKind::LongBarrels:
		// tighter spread
		if (Shotgun)
		{
			Shotgun->SetBarrelLength(Shotgun->GetBarrelLength() + 0.3f);
		}
		break;

	case EUpgradeKind::QuickHands:
		// faster reload
		if (Shotgun)
		{
			Shotgun->SetReloadTime(Shotgun->GetReloadTime() * 0.8f);
		}
		break;

	case EUpgradeKind::BloodLoads:
		// a midair kill gives a shell back
		bBloodLoads = true;
		break;

	case EUpgradeKind::Gecko:
		bGecko = true;
		break;

	case EUpgradeKind::BatWings:
		// lighter: weaker gravity, always on
		bBatWings = true;
		FlyGravityScale *= BatWingsGravity;
		break;

	case EUpgradeKind::Ricochet:
		// one more bounce off the walls
		if (Shotgun)
		{
			Shotgun->SetRicochets(Shotgun->GetRicochets() + 1);
		}
		break;

	case EUpgradeKind::LizardTail:
		// a Reroll button under the windows from the next choice on, one more each level of it
		++RerollsPerChoice;
		break;

	case EUpgradeKind::ChainLightning:
		// the first bolt jumps twice, every next one once more
		if (Shotgun)
		{
			Shotgun->SetChainJumps(Shotgun->GetChainJumps() > 0 ? Shotgun->GetChainJumps() + 1 : 2);
		}
		break;

	case EUpgradeKind::Buckshot:
		// more pellets
		if (Shotgun)
		{
			Shotgun->SetPelletsPerBarrel(Shotgun->GetPelletsPerBarrel() + 3);
		}
		break;

	case EUpgradeKind::LeadShot:
		// heavier pellets hit harder
		if (Shotgun)
		{
			Shotgun->SetDamagePerPellet(Shotgun->GetDamagePerPellet() + 3.0f);
		}
		break;

	case EUpgradeKind::DragonsBreath:
		// the skulls you hit burn; each level burns hotter
		if (Shotgun)
		{
			Shotgun->SetBurnDamage(Shotgun->GetBurnDamage() > 0.0f ? Shotgun->GetBurnDamage() + 4.0f : 6.0f);
		}
		break;

	case EUpgradeKind::FrostShells:
		// a hit skull may freeze and drop; each level freezes more often and for longer
		if (Shotgun)
		{
			const bool bHad = Shotgun->GetFreezeChance() > 0.0f;
			Shotgun->SetFreeze(bHad ? Shotgun->GetFreezeChance() + 0.15f : 0.3f, bHad ? Shotgun->GetFreezeTime() + 0.75f : 2.5f);
		}
		break;

	case EUpgradeKind::Tallow:
		// one more candle, burning at once
		MaxCandles = FMath::Min(MaxCandles + 1, FMath::Max(CandleArt.Candles.Num(), 1));
		Candles = FMath::Min(Candles + 1, MaxCandles);

		if (CandleHUD)
		{
			CandleHUD->SetShown(MaxCandles);
			CandleHUD->SetLit(Candles);
		}
		break;

	case EUpgradeKind::ExplosiveShot:
		// pellets burst where they land, bigger every level
		if (Shotgun)
		{
			Shotgun->SetBlastRadius(Shotgun->GetBlastRadius() > 0.0f ? Shotgun->GetBlastRadius() + ExplosiveShotGrowth : ExplosiveShotRadius);
		}
		break;
	}

	ApplyMovementSettings();
}

// ---------- gecko ----------

void ARecoilCharacter::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	const FVector Normal = Hit.ImpactNormal;

	if (bStuck)
	{
		// slid down to the floor
		if (Normal.Z > 0.7f)
		{
			LetGoOfWall();
		}
		return;
	}

	// only walls, only in flight, not glass (tagged Slippery), not enemies, and not right after jumping off
	const bool bWall = FMath::Abs(Normal.Z) < 0.5f;
	const bool bCanStick = bGecko && bWall && GetCharacterMovement()->IsFalling() && Other && !Other->ActorHasTag(TEXT("Slippery")) && !Cast<APawn>(Other)
		&& GetWorld()->GetTimeSeconds() - UnstuckTime > GeckoRestick;

	if (bCanStick)
	{
		StickToWall(Normal);
	}
}

void ARecoilCharacter::StickToWall(const FVector& Normal)
{
	bStuck = true;
	WallNormal = Normal.GetSafeNormal2D();

	// flying mode has no gravity: we set the slide speed ourselves every frame
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->SetMovementMode(MOVE_Flying);
	Movement->Velocity = FVector(0.0f, 0.0f, -GeckoSlideSpeed);
}

void ARecoilCharacter::LetGoOfWall()
{
	if (!bStuck)
	{
		return;
	}

	bStuck = false;
	UnstuckTime = GetWorld()->GetTimeSeconds();
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

void ARecoilCharacter::UpdateWallStick(float DeltaSeconds)
{
	// slide down, pressed a little into the wall so we keep touching it
	GetCharacterMovement()->Velocity = FVector(0.0f, 0.0f, -GeckoSlideSpeed) - WallNormal * 30.0f;

	// the wall ended (slid past its edge): fall
	const FVector Start = GetActorLocation();
	const FVector End = Start - WallNormal * (GetCapsuleComponent()->GetScaledCapsuleRadius() + 30.0f);
	FHitResult Hit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GeckoWall), false, this);

	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams))
	{
		LetGoOfWall();
	}
}

// ---------- life ----------

void ARecoilCharacter::ShowCandles(APlayerController* PlayerController)
{
	if (CandleArt.Candles.Num() == 0)
	{
		return;
	}

	CandleHUD = CreateWidget<UCandleHUD>(PlayerController, UCandleHUD::StaticClass());
	CandleHUD->Setup(CandleArt, Candles, MaxCandles);
	CandleHUD->AddToViewport(1);
}

float ARecoilCharacter::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// our own pellets, blasts and bolts never hurt us; nothing does while the windows hang or after the end
	const bool bOwnDamage = (EventInstigator && EventInstigator == GetController()) || DamageCauser == this || (DamageCauser && DamageCauser->GetOwner() == this);

	if (Damage <= 0.0f || bRunOver || bChoosing || bOwnDamage)
	{
		return 0.0f;
	}

	// a moment of safety after every hit, so two skulls can't take two candles at once
	const float Now = GetWorld()->GetTimeSeconds();

	if (Now < InvulnerableUntil)
	{
		return 0.0f;
	}

	InvulnerableUntil = Now + HitInvulnerability;

	Candles = FMath::Max(Candles - 1, 0);

	// knocked away from what hit us: whatever flight we had is broken
	const FVector From = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation() + GetControlRotation().Vector() * 100.0f;

	if (bStuck)
	{
		LetGoOfWall();
	}

	LaunchCharacter((GetActorLocation() - From).GetSafeNormal() * HitKnockback + FVector(0.0f, 0.0f, HitLift), true, true);

	if (CandleHUD)
	{
		CandleHUD->SetLit(Candles);

		// the glass cracks from the side of the screen the hit came from: 0 bottom left, 1 top right, 2 top left, 3 bottom right
		const FVector Local = GetControlRotation().UnrotateVector(From - GetActorLocation());
		const bool bRight = Local.Y > 0.0f;
		const bool bTop = Local.Z > 0.0f;
		CandleHUD->Crack(bTop ? (bRight ? 1 : 2) : (bRight ? 3 : 0));
	}

	if (HurtSound)
	{
		UGameplayStatics::PlaySound2D(this, HurtSound);
	}

	if (CandleOutSound)
	{
		UGameplayStatics::PlaySound2D(this, CandleOutSound);
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (HurtShake)
		{
			PlayerController->ClientStartCameraShake(HurtShake, 1.5f);
		}
	}

	if (Candles <= 0)
	{
		EndRun();
		return Damage;
	}

	// hit stop: the world almost freezes so you feel it. Timers run on game time, so the wait is scaled too
	if (HurtStopTime > 0.0f)
	{
		constexpr float StopSpeed = 0.05f;
		UGameplayStatics::SetGlobalTimeDilation(this, StopSpeed);

		FTimerHandle Handle;
		UWorld* World = GetWorld();
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (!bRunOver)
			{
				UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
			}
		}), HurtStopTime * StopSpeed, false);
	}

	return Damage;
}

void ARecoilCharacter::EndRun()
{
	bRunOver = true;
	OfferAt = -1.0f;
	RunSeconds = GetWorld()->GetTimeSeconds() - RunStartTime;

	// no more shooting or looking: you watch yourself fall in slow motion
	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		DisableInput(PlayerController);
	}

	UGameplayStatics::SetGlobalTimeDilation(this, DeathSlowMo);

	if (RunOverSound)
	{
		UGameplayStatics::PlaySound2D(this, RunOverSound);
	}

	DeathScreenAt = GetWorld()->GetRealTimeSeconds() + DeathScreenDelay;
}

void ARecoilCharacter::OpenDeathScreen()
{
	DeathScreenAt = -1.0f;

	APlayerController* PlayerController = Cast<APlayerController>(GetController());

	if (!PlayerController || DeathScreen)
	{
		return;
	}

	const int32 Height = FMath::Max(FMath::RoundToInt((BestHeight - StartHeight) / 100.0f), 0);
	const int32 Seconds = FMath::FloorToInt(RunSeconds);

	TArray<FText> Lines;
	Lines.Add(FText::Format(NSLOCTEXT("DeathScreen", "Height", "Height   {0} m"), FText::AsNumber(Height)));
	Lines.Add(FText::Format(NSLOCTEXT("DeathScreen", "Time", "Time   {0}"), FText::FromString(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60))));
	Lines.Add(FText::Format(NSLOCTEXT("DeathScreen", "Kills", "Kills   {0}"), FText::AsNumber(Kills)));
	Lines.Add(FText::Format(NSLOCTEXT("DeathScreen", "Level", "Blood level   {0}"), FText::AsNumber(Level)));

	DeathScreen = CreateWidget<UDeathScreen>(PlayerController, UDeathScreen::StaticClass());
	DeathScreen->Open(this, MenuArt, Lines);
	DeathScreen->AddToViewport(30);

	// the whole HUD (candles, thermometer, crosshair, shells) would show through the veil and cross the lines;
	// the run restarts by reloading the level, so nothing has to be shown again
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UUserWidget::StaticClass(), true);

	for (UUserWidget* Hud : Widgets)
	{
		if (Hud && Hud != DeathScreen)
		{
			Hud->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(DeathScreen->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
	PlayerController->SetInputMode(InputMode);
	PlayerController->SetShowMouseCursor(true);
}

void ARecoilCharacter::RestartRun()
{
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		PlayerController->SetInputMode(FInputModeGameOnly());
		PlayerController->SetShowMouseCursor(false);
	}

	// the same level from the start: the bottom of the tower, no blood, no upgrades
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void ARecoilCharacter::GrantBossReward(int32 Flames)
{
	if (bRunOver)
	{
		return;
	}

	bForceMutation = true;
	EarnBlood(FMath::Max(BloodForLevel() - BloodAmount, 0.0f) + 1.0f);

	// the flames hang around you in a ring: fly through them
	for (int32 Index = 0; Index < Flames && FlameClass; ++Index)
	{
		const float Angle = 2.0f * PI * Index / FMath::Max(Flames, 1) + FMath::FRandRange(0.0f, 1.0f);
		const FVector Where = GetActorLocation() + FVector(FMath::Cos(Angle) * 350.0f, FMath::Sin(Angle) * 350.0f, 150.0f);

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<AFlamePickup>(FlameClass, Where, FRotator::ZeroRotator, SpawnParams);
	}
}

void ARecoilCharacter::PickUpFlame()
{
	if (bRunOver)
	{
		return;
	}

	if (Candles < MaxCandles)
	{
		++Candles;

		if (CandleHUD)
		{
			CandleHUD->SetLit(Candles);
		}

		if (RelightSound)
		{
			UGameplayStatics::PlaySound2D(this, RelightSound);
		}
	}
	else
	{
		// every candle burns already: the flame is turned into blood
		EarnBlood(FlameBloodWhenFull);
	}
}

void ARecoilCharacter::Hurt()
{
	InvulnerableUntil = -100.0f;
	TakeDamage(1.0f, FDamageEvent(), nullptr, nullptr);
}

void ARecoilCharacter::Mend()
{
	PickUpFlame();
}

void ARecoilCharacter::Snuff()
{
	Candles = 1;
	Hurt();
}

void ARecoilCharacter::Flame()
{
	if (!FlameClass)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	const FVector Where = GetFirstPersonCameraComponent()->GetComponentLocation() + GetControlRotation().Vector() * 400.0f;
	GetWorld()->SpawnActor<AFlamePickup>(FlameClass, Where, FRotator::ZeroRotator, SpawnParams);
}

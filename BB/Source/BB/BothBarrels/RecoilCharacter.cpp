// Both Barrels

#include "RecoilCharacter.h"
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
#include "UpgradeWindow.h"
#include "BloodThermometer.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"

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
			Music->Play();
		}
	}

	Cubes(TestEnemyCount);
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

	// leaving the level in the middle of a choice must not leave the world slowed down
	if (bChoosing)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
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

	UpdateSlosh(DeltaSeconds);

	if (bChoosing)
	{
		UpdateWindows();
	}

	if (bStuck)
	{
		UpdateWallStick(DeltaSeconds);
	}

	// bat wings: holding jump caps the fall speed
	UCharacterMovementComponent* Movement = GetCharacterMovement();

	if (bBatWings && bGliding && Movement->IsFalling() && Movement->Velocity.Z < -GlideFallSpeed)
	{
		Movement->Velocity.Z = FMath::FInterpTo(Movement->Velocity.Z, -GlideFallSpeed, DeltaSeconds, 8.0f);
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
	bGliding = true;

	if (bLightStep)
	{
		Super::DoJumpStart();
	}
}

void ARecoilCharacter::DoJumpEnd()
{
	bGliding = false;

	if (bLightStep)
	{
		Super::DoJumpEnd();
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

	Strength *= RecoilScale;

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

void ARecoilCharacter::Cubes(int32 Count)
{
	TestEnemyCount = FMath::Max(Count, 0);

	// fewer wanted: the extra ones just vanish
	TestEnemies.RemoveAll([](const TWeakObjectPtr<AActor>& Enemy) { return !Enemy.IsValid(); });

	while (TestEnemies.Num() > TestEnemyCount)
	{
		TestEnemies.Pop()->Destroy();
	}

	if (TestEnemyCount > 0 && TestEnemyClass)
	{
		GetWorldTimerManager().SetTimer(TestEnemyTimer, this, &ARecoilCharacter::TopUpTestEnemies, 0.6f, true, 0.2f);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(TestEnemyTimer);
	}
}

void ARecoilCharacter::TopUpTestEnemies()
{
	TestEnemies.RemoveAll([](const TWeakObjectPtr<AActor>& Enemy) { return !Enemy.IsValid(); });

	if (TestEnemies.Num() >= TestEnemyCount)
	{
		return;
	}

	// somewhere around and above the player, in free space
	const FVector Around = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * FMath::FRandRange(900.0f, 1800.0f);
	const FVector Start = GetActorLocation();
	FVector Location = Start + Around + FVector(0.0f, 0.0f, FMath::FRandRange(200.0f, 600.0f));

	// never behind a wall or the arena barrier: if something is in the way, the cube appears in front of it
	FCollisionObjectQueryParams Blockers;
	Blockers.AddObjectTypesToQuery(ECC_WorldStatic);
	Blockers.AddObjectTypesToQuery(ECC_WorldDynamic);
	Blockers.AddObjectTypesToQuery(ECC_Destructible);

	FHitResult Hit;

	if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, Location, Blockers, FCollisionQueryParams(SCENE_QUERY_STAT(TestEnemySpawn), false, this)))
	{
		// too close to us once pulled in front of the wall: try another spot next time
		if (Hit.Distance < 600.0f)
		{
			return;
		}

		Location = Hit.Location - (Location - Start).GetSafeNormal() * 150.0f;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	// now and then the rare one, but only a few of them alive at a time
	TSubclassOf<AActor> Class = TestEnemyClass;

	if (RareEnemyClass && FMath::FRand() < RareEnemyChance)
	{
		const int32 RareAlive = TestEnemies.FilterByPredicate([this](const TWeakObjectPtr<AActor>& Enemy) { return Enemy->IsA(RareEnemyClass); }).Num();

		if (RareAlive < MaxRareEnemies)
		{
			Class = RareEnemyClass;
		}
	}

	if (AActor* Enemy = GetWorld()->SpawnActor<AActor>(Class, Location, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Params))
	{
		TestEnemies.Add(Enemy);
	}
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
	BloodAmount += Amount;

	// blood loads: a kill while flying puts a shell back
	if (bBloodLoads && Shotgun && GetCharacterMovement()->IsFalling())
	{
		Shotgun->AddShells(1);
	}

	if (!bChoosing && BloodAmount >= BloodForLevel())
	{
		OfferUpgrades();
	}
}

void ARecoilCharacter::Bleed(float Amount)
{
	EarnBlood(Amount);
}

void ARecoilCharacter::OfferUpgrades()
{
	// what can still be taken, gun upgrades and mutations apart
	TArray<int32> GunCards;
	TArray<int32> Mutations;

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

		(Card.bMutation ? Mutations : GunCards).Add(Index);
	}

	auto TakeRandom = [](TArray<int32>& From) { return From.Num() > 0 ? From[FMath::RandRange(0, From.Num() - 1)] : INDEX_NONE; };

	// three windows; every few levels the middle one is a mutation
	TArray<int32> Offer;
	const bool bMutationLevel = Level % MutationEveryLevel == 0 && Mutations.Num() > 0;

	while (Offer.Num() < 3 && (GunCards.Num() > 0 || Mutations.Num() > 0))
	{
		const bool bWantMutation = (bMutationLevel && Offer.Num() == 1) || GunCards.Num() == 0;
		TArray<int32>& From = bWantMutation && Mutations.Num() > 0 ? Mutations : GunCards;
		const int32 Picked = TakeRandom(From);
		From.Remove(Picked);
		Offer.Add(Picked);
	}

	if (Offer.Num() == 0)
	{
		// nothing left to give: the level still goes up
		BloodAmount -= BloodForLevel();
		++Level;
		return;
	}

	bChoosing = true;
	ChoiceYaw = GetControlRotation().Yaw;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (const int32 CardIndex : Offer)
	{
		AUpgradeWindow* Window = GetWorld()->SpawnActor<AUpgradeWindow>(AUpgradeWindow::StaticClass(), GetActorTransform(), SpawnParams);

		if (Window)
		{
			Window->Setup(WindowMaterial, UpgradePool[CardIndex].Picture, WindowSize, CardIndex);
			Window->SetBreakLook(WindowBreakSound, WindowShardMesh);
			Windows.Add(Window);
		}
	}

	// the world crawls, we don't. The gun comes loaded so one shot is always there
	UGameplayStatics::SetGlobalTimeDilation(this, ChoiceTimeDilation);
	CustomTimeDilation = 1.0f / ChoiceTimeDilation;

	if (Shotgun)
	{
		Shotgun->CustomTimeDilation = CustomTimeDilation;
		Shotgun->AddShells(Shotgun->GetBarrelCount());
	}

	UpdateWindows();
}

void ARecoilCharacter::UpdateWindows()
{
	const FVector Eye = GetFirstPersonCameraComponent()->GetComponentLocation();

	// what the crosshair is on
	FHitResult Hit;
	FCollisionObjectQueryParams ObjectTypes(ECC_WorldDynamic);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(UpgradeWindowAim), false, this);
	GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Eye + GetControlRotation().Vector() * WindowDistance * 3.0f, ObjectTypes, QueryParams);

	// the windows hang around the player in fixed directions and follow wherever the recoil throws us
	const float Middle = (Windows.Num() - 1) * 0.5f;

	for (int32 Index = 0; Index < Windows.Num(); ++Index)
	{
		AUpgradeWindow* Window = Windows[Index];

		if (!Window)
		{
			continue;
		}

		// a bit above the eyes, so standing on the floor the windows don't sink into it
		const FVector Location = Eye + FRotator(0.0f, ChoiceYaw + (Index - Middle) * WindowSpread, 0.0f).Vector() * WindowDistance + FVector(0.0f, 0.0f, WindowSize.Y * 0.3f);
		Window->SetActorLocationAndRotation(Location, (Eye - Location).Rotation());
		Window->SetHighlight(Hit.GetActor() == Window ? 1.0f : 0.0f);
	}
}

void ARecoilCharacter::PickWindow(AUpgradeWindow* Window, const FVector& ShotDirection)
{
	if (!bChoosing || !Window || !UpgradePool.IsValidIndex(Window->CardIndex))
	{
		return;
	}

	bChoosing = false;

	++TakenTimes[Window->CardIndex];
	ApplyUpgrade(UpgradePool[Window->CardIndex]);

	// time runs again before the glass flies, so the shards fall at full speed
	UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
	CustomTimeDilation = 1.0f;

	if (Shotgun)
	{
		Shotgun->CustomTimeDilation = 1.0f;
	}

	// the picked window bursts along the shot, the others just fall apart
	const FVector Eye = GetFirstPersonCameraComponent()->GetComponentLocation();

	for (AUpgradeWindow* Each : Windows)
	{
		if (Each)
		{
			Each->Break(Each == Window ? ShotDirection : (Each->GetActorLocation() - Eye).GetSafeNormal() * 0.3f);
			Each->SetLifeSpan(0.5f);
		}
	}

	Windows.Reset();

	BloodAmount -= BloodForLevel();
	++Level;

	// enough blood for one more level already
	if (BloodAmount >= BloodForLevel())
	{
		OfferUpgrades();
	}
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
		// one more shell, but the gun is heavier: you fall faster
		if (Shotgun)
		{
			Shotgun->SetBarrelCount(Shotgun->GetBarrelCount() + 1);
		}
		FlyGravityScale += 0.12f;
		break;

	case EUpgradeKind::LongBarrels:
		// tighter spread, weaker kick
		if (Shotgun)
		{
			Shotgun->SetBarrelLength(Shotgun->GetBarrelLength() + 0.3f);
		}
		RecoilScale *= 0.9f;
		break;

	case EUpgradeKind::QuickHands:
		// faster reload, fewer pellets
		if (Shotgun)
		{
			Shotgun->SetReloadTime(Shotgun->GetReloadTime() * 0.8f);
			Shotgun->SetPelletsPerBarrel(Shotgun->GetPelletsPerBarrel() - 2);
		}
		break;

	case EUpgradeKind::BloodLoads:
		// a midair kill gives a shell back, the reload is slower
		bBloodLoads = true;
		if (Shotgun)
		{
			Shotgun->SetReloadTime(Shotgun->GetReloadTime() + 0.2f);
		}
		break;

	case EUpgradeKind::Gecko:
		bGecko = true;
		break;

	case EUpgradeKind::BatWings:
		// glide, but the air brakes you harder
		bBatWings = true;
		AirBraking *= 2.0f;
		break;
	}

	ApplyMovementSettings();
}

void ARecoilCharacter::UpdateSlosh(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.0f)
	{
		return;
	}

	// how much our speed jumped this frame. A shot is a big jump, a landing too
	const FVector Velocity = GetVelocity();
	const FVector Jolt = Velocity - LastVelocity;
	LastVelocity = Velocity;

	// thrown to the right, the blood stays behind: its front leans left. Then it swings back like a spring
	const FVector Right = FRotationMatrix(FRotator(0.0f, GetControlRotation().Yaw, 0.0f)).GetScaledAxis(EAxis::Y);
	SloshLagSpeed -= FVector::DotProduct(Jolt, Right) * SloshSwing;
	SloshLagSpeed += (-SloshLag * 60.0f - SloshLagSpeed * 3.2f) * DeltaSeconds;
	SloshLag = FMath::Clamp(SloshLag + SloshLagSpeed * DeltaSeconds, -1.2f, 1.2f);

	// every jolt makes waves, they calm down by themselves
	SloshWave = FMath::Min(SloshWave + Jolt.Size() * SloshWaves, 0.45f) * FMath::Exp(-DeltaSeconds * 1.8f);
	SloshPhase += DeltaSeconds * (6.0f + SloshWave * 20.0f);

	// the shown level runs after the real one; full while choosing, then it drains
	const float Target = bChoosing ? 1.0f : FMath::Clamp(BloodAmount / BloodForLevel(), 0.0f, 1.0f);
	ShownBlood = FMath::FInterpTo(ShownBlood, Target, DeltaSeconds, 5.0f);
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

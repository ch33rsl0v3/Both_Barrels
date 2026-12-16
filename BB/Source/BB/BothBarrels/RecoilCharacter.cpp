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

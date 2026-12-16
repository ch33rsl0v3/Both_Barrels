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

	Cubes(TestEnemyCount);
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
	const FVector Location = GetActorLocation() + Around + FVector(0.0f, 0.0f, FMath::FRandRange(200.0f, 600.0f));

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	if (AActor* Enemy = GetWorld()->SpawnActor<AActor>(TestEnemyClass, Location, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Params))
	{
		TestEnemies.Add(Enemy);
	}
}

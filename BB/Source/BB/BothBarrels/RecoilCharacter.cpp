// Both Barrels

#include "RecoilCharacter.h"
#include "DoubleBarrelShotgun.h"
#include "EnhancedInputComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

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

	if (StartingWeapon)
	{
		AddWeaponClass(StartingWeapon);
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

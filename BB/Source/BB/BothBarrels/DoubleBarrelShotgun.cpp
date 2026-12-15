// Both Barrels

#include "DoubleBarrelShotgun.h"
#include "BBCharacter.h"
#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Components/PrimitiveComponent.h"
#include "Kismet/GameplayStatics.h"

ADoubleBarrelShotgun::ADoubleBarrelShotgun()
{
	// two barrels, short pause between shots
	MagazineSize = 2;
	RefireRate = 0.15f;
	bFullAuto = false;
}

void ADoubleBarrelShotgun::Fire()
{
	// the player may have let go of the trigger already
	if (!bIsFiring)
	{
		return;
	}

	FireBarrels(1);
}

int32 ADoubleBarrelShotgun::FireBarrels(int32 Barrels)
{
	UWorld* World = GetWorld();
	AController* Controller = PawnOwner ? PawnOwner->GetController() : nullptr;

	if (!World || !Controller || Barrels <= 0)
	{
		return 0;
	}

	// too soon after the last shot
	const float Now = World->GetTimeSeconds();

	if (Now - TimeOfLastShot < RefireRate)
	{
		return 0;
	}

	// can't fire more shells than we have
	const int32 Fired = FMath::Min(Barrels, CurrentBullets);

	if (Fired <= 0)
	{
		BP_OnDryFire();
		return 0;
	}

	CurrentBullets -= Fired;
	TimeOfLastShot = Now;

	// shoot from the camera, not from the gun mesh, so pellets go where the crosshair is
	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector AimDirection = ViewRotation.Vector();
	const float ConeHalfAngle = FMath::DegreesToRadians(SpreadAngle / BarrelLength);

	// pellets hit level geometry, characters and physics props
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectTypes.AddObjectTypesToQuery(ECC_Pawn);
	ObjectTypes.AddObjectTypesToQuery(ECC_PhysicsBody);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ShotgunPellet));
	QueryParams.AddIgnoredActor(this);
	QueryParams.AddIgnoredActor(GetOwner());

	TArray<FHitResult> Hits;
	TArray<FVector> PelletEnds;

	// pellets per character: we push each character once, with all its pellets together
	TMap<TWeakObjectPtr<ACharacter>, int32> PelletsPerCharacter;

	for (int32 Pellet = 0; Pellet < Fired * PelletsPerBarrel; ++Pellet)
	{
		const FVector Direction = FMath::VRandCone(AimDirection, ConeHalfAngle);
		const FVector End = ViewLocation + Direction * Range;

		FHitResult Hit;

		if (!World->LineTraceSingleByObjectType(Hit, ViewLocation, End, ObjectTypes, QueryParams))
		{
			PelletEnds.Add(End);

			if (bDrawPellets)
			{
				DrawDebugLine(World, ViewLocation, End, FColor::Silver, false, 1.0f);
			}

			continue;
		}

		if (bDrawPellets)
		{
			DrawDebugLine(World, ViewLocation, Hit.ImpactPoint, FColor::Orange, false, 1.0f);
		}

		Hits.Add(Hit);
		PelletEnds.Add(Hit.ImpactPoint);

		AActor* HitActor = Hit.GetActor();

		if (!HitActor)
		{
			continue;
		}

		UGameplayStatics::ApplyPointDamage(HitActor, DamagePerPellet, Direction, Hit, Controller, this, nullptr);

		if (ACharacter* HitCharacter = Cast<ACharacter>(HitActor))
		{
			PelletsPerCharacter.FindOrAdd(HitCharacter)++;
		}
		else if (UPrimitiveComponent* HitComponent = Hit.GetComponent(); HitComponent && HitComponent->IsSimulatingPhysics())
		{
			HitComponent->AddImpulseAtLocation(Direction * PhysicsImpulsePerPellet, Hit.ImpactPoint);
		}
	}

	// knock hit characters away from us
	for (const TPair<TWeakObjectPtr<ACharacter>, int32>& Entry : PelletsPerCharacter)
	{
		if (ACharacter* HitCharacter = Entry.Key.Get())
		{
			const FVector Away = (HitCharacter->GetActorLocation() - ViewLocation).GetSafeNormal2D();
			const FVector Knockback = Away * KnockbackPerPellet * Entry.Value + FVector::UpVector * KnockbackLift;
			HitCharacter->LaunchCharacter(Knockback, false, true);
		}
	}

	// the holder turns this into movement
	WeaponOwner->AddWeaponRecoil(RecoilPerBarrel * Fired);

	// AI can hear the shot
	MakeNoise(ShotLoudness, PawnOwner, PawnOwner->GetActorLocation(), ShotNoiseRange, NoiseOwnerTag);

	WeaponOwner->PlayFiringMontage(FiringMontage);
	WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);

	BP_OnShotFired(Fired, Hits, PelletEnds);

	return Fired;
}

int32 ADoubleBarrelShotgun::AddShells(int32 Count)
{
	const int32 Added = FMath::Clamp(Count, 0, MagazineSize - CurrentBullets);

	if (Added > 0)
	{
		CurrentBullets += Added;
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
		BP_OnShellsLoaded(Added);
	}

	return Added;
}

FVector ADoubleBarrelShotgun::GetDrawnLocation(const FVector& WorldLocation) const
{
	const ABBCharacter* Character = Cast<ABBCharacter>(GetOwner());

	if (!Character)
	{
		return WorldLocation;
	}

	FMinimalViewInfo View;
	Character->GetFirstPersonCameraComponent()->GetCameraView(0.0f, View);

	return UGameplayStatics::TransformWorldToFirstPerson(View, WorldLocation, false);
}

float ADoubleBarrelShotgun::GetDrawnScale() const
{
	const ABBCharacter* Character = Cast<ABBCharacter>(GetOwner());
	const UCameraComponent* Camera = Character ? Character->GetFirstPersonCameraComponent() : nullptr;

	return Camera && Camera->bEnableFirstPersonScale ? Camera->FirstPersonScale : 1.0f;
}

void ADoubleBarrelShotgun::SetBarrelCount(int32 Count)
{
	MagazineSize = FMath::Clamp(Count, 1, MaxBarrels);
	CurrentBullets = MagazineSize;

	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}

	BP_OnUpgradesChanged();
}

void ADoubleBarrelShotgun::SetBarrelLength(float Length)
{
	BarrelLength = FMath::Clamp(Length, 0.5f, 3.0f);

	BP_OnUpgradesChanged();
}

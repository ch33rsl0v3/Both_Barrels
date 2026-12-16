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
#include "Components/DecalComponent.h"
#include "CubeChunk.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "NiagaraFunctionLibrary.h"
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

	// no shooting with open barrels
	if (!World || !Controller || Barrels <= 0 || bReloading)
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

		SpawnImpact(Hit, Hits.Num() <= MaxImpactEffects);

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

	// last shell is gone: reload by itself after a short pause
	if (CurrentBullets <= 0)
	{
		GetWorldTimerManager().SetTimer(ReloadTimer, this, &ADoubleBarrelShotgun::StartReload, FMath::Max(AutoReloadDelay, 0.01f), false);
	}

	return Fired;
}

void ADoubleBarrelShotgun::SpawnImpact(const FHitResult& Hit, bool bWithEffect)
{
	// flesh bleeds by itself: no sparks and no holes in pawns, meat chunks or anything tagged Flesh
	if (Cast<APawn>(Hit.GetActor()) || Cast<ACubeChunk>(Hit.GetActor()) || (Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("Flesh"))))
	{
		return;
	}

	// sparks thrown off the surface
	if (ImpactEffect && bWithEffect)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ImpactEffect, Hit.ImpactPoint, Hit.ImpactNormal.Rotation());
	}

	// a hole
	UPrimitiveComponent* Surface = Hit.GetComponent();

	// no hole in something that bends or swings (a hole would float off it)
	if (!BulletHoleMaterial || !Surface || Surface->IsA<USkinnedMeshComponent>())
	{
		return;
	}

	const float Size = FMath::FRandRange(BulletHoleSize.X, BulletHoleSize.Y);

	// a decal projects along its X: into the surface, turned at random so no two holes look the same
	FRotator Rotation = (-Hit.ImpactNormal).Rotation();
	Rotation.Roll = FMath::FRandRange(0.0f, 360.0f);

	// attached, so holes ride on things that move: dummies, physics props
	UDecalComponent* Hole = UGameplayStatics::SpawnDecalAttached(BulletHoleMaterial, FVector(4.0f, Size, Size), Surface, NAME_None,
		Hit.ImpactPoint, Rotation, EAttachLocation::KeepWorldPosition);

	if (Hole)
	{
		// stays visible however far away it is
		Hole->SetFadeScreenSize(0.0f);

		// after BulletHoleLife the opacity goes from 1 to 0 over BulletHoleFade, then the decal is removed.
		// The material uses that opacity to shrink the hole from the edge
		Hole->SetFadeOut(BulletHoleLife, BulletHoleFade, false);
	}
}

void ADoubleBarrelShotgun::StartReload()
{
	if (bReloading || IsFull())
	{
		return;
	}

	bReloading = true;

	// shells only go in at the end, so every reload takes exactly ReloadTime
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &ADoubleBarrelShotgun::FinishReload, ReloadTime, false);

	BP_OnReloadStarted(ReloadTime);
}

float ADoubleBarrelShotgun::GetReloadProgress() const
{
	if (!bReloading)
	{
		return 0.0f;
	}

	return FMath::Clamp(GetWorldTimerManager().GetTimerElapsed(ReloadTimer) / ReloadTime, 0.0f, 1.0f);
}

void ADoubleBarrelShotgun::FinishReload()
{
	bReloading = false;
	CurrentBullets = MagazineSize;

	WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
}

void ADoubleBarrelShotgun::SetSkin(int32 Index)
{
	if (!Skins.IsValidIndex(Index))
	{
		return;
	}

	SkinIndex = Index;

	// the model may be swapped on upgrades too, so the blueprint puts the skin on whenever it rebuilds the gun
	BP_OnUpgradesChanged();
}

void ADoubleBarrelShotgun::SetReloadTime(float Seconds)
{
	ReloadTime = FMath::Clamp(Seconds, 0.1f, 5.0f);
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

	// the new gun comes loaded, a reload in progress is no longer needed
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	bReloading = false;

	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}

	BP_OnUpgradesChanged();
}

void ADoubleBarrelShotgun::AddShells(int32 Count)
{
	CurrentBullets = FMath::Min(CurrentBullets + Count, MagazineSize);

	if (IsFull() && bReloading)
	{
		GetWorldTimerManager().ClearTimer(ReloadTimer);
		bReloading = false;
	}

	if (WeaponOwner)
	{
		WeaponOwner->UpdateWeaponHUD(CurrentBullets, MagazineSize);
	}
}

void ADoubleBarrelShotgun::SetPelletsPerBarrel(int32 Count)
{
	PelletsPerBarrel = FMath::Clamp(Count, 1, 64);
}

void ADoubleBarrelShotgun::SetBarrelLength(float Length)
{
	BarrelLength = FMath::Clamp(Length, 0.5f, 3.0f);

	BP_OnUpgradesChanged();
}

void ADoubleBarrelShotgun::BeginPlay()
{
	Super::BeginPlay();

	WarmUpSkins();
}

void ADoubleBarrelShotgun::WarmUpSkins()
{
	TArray<UTexture*> Textures;

	for (UMaterialInterface* Skin : Skins)
	{
		if (Skin)
		{
			TArray<UTexture*> Used;
			Skin->GetUsedTextures(Used);
			Textures.Append(Used);
		}
	}

	if (Textures.Num() == 0)
	{
		return;
	}

#if WITH_EDITOR
	// the editor prepares a texture in the background the first time it is shown and draws grey until then:
	// finish that now, while the level starts
	FTextureCompilingManager::Get().FinishCompilation(Textures);
#endif

	// the game streams sharp mips only for what is on screen: keep the other skins sharp for a while too
	for (UTexture* Texture : Textures)
	{
		Texture->SetForceMipLevelsToBeResident(60.0f);
	}
}

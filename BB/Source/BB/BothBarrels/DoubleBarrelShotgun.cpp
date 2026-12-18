// Both Barrels

#include "DoubleBarrelShotgun.h"
#include "BBCharacter.h"
#include "Camera/CameraComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Components/PrimitiveComponent.h"
#include "Components/DecalComponent.h"
#include "CubeChunk.h"
#include "PelletTracers.h"
#include "LightningBolts.h"
#include "CreatureEffects.h"
#include "BlastBalls.h"
#include "CubeEnemy.h"
#include "BloodSubsystem.h"
#include "EngineUtils.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#endif
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	/** A widow, hanged body or giant that fire, ice and bolts can reach right now */
	bool IsChainCreature(const AActor* Actor)
	{
		const UCreatureEffects* Creature = Actor ? Actor->FindComponentByClass<UCreatureEffects>() : nullptr;
		return Creature && Creature->IsReachable();
	}

	/** Where a bolt lands: a skull's middle, a creature's body */
	FVector StrikePoint(const AActor* Actor)
	{
		if (const UCreatureEffects* Creature = Actor->FindComponentByClass<UCreatureEffects>())
		{
			return Creature->GetStrikePoint();
		}

		return Actor->GetActorLocation();
	}
}

ADoubleBarrelShotgun::ADoubleBarrelShotgun()
{
	// two barrels, short pause between shots
	MagazineSize = 2;
	RefireRate = 0.15f;
	bFullAuto = false;

	Tracers = CreateDefaultSubobject<UPelletTracers>(TEXT("Tracers"));
	Tracers->SetupAttachment(RootComponent);

	Bolts = CreateDefaultSubobject<ULightningBolts>(TEXT("Bolts"));
	Bolts->SetupAttachment(RootComponent);

	BlastBalls = CreateDefaultSubobject<UBlastBalls>(TEXT("BlastBalls"));
	BlastBalls->SetupAttachment(RootComponent);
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

	// a bounced pellet can come back and hit us, so after a bounce we stop ignoring the owner
	FCollisionQueryParams BouncedParams(SCENE_QUERY_STAT(ShotgunPellet));
	BouncedParams.AddIgnoredActor(this);

	// explosive shot: every place a pellet came to rest
	TArray<FVector> BlastPoints;

	// the tracers start at the muzzle the player sees; the pellets themselves fly from the eye, where the crosshair is
	const FVector Muzzle = GetMuzzleLocation(ViewLocation);

	for (int32 Pellet = 0; Pellet < Fired * PelletsPerBarrel; ++Pellet)
	{
		TArray<FVector> Trail = { Muzzle };

		FVector Start = ViewLocation;
		FVector Direction = FMath::VRandCone(AimDirection, ConeHalfAngle);
		float RangeLeft = Range;
		float Damage = DamagePerPellet;

		// one pellet: a straight line, and with ricochet a few more after each wall it bounces off
		for (int32 Bounce = 0; Bounce <= Ricochets; ++Bounce)
		{
			const FVector End = Start + Direction * RangeLeft;

			FHitResult Hit;

			if (!World->LineTraceSingleByObjectType(Hit, Start, End, ObjectTypes, Bounce == 0 ? QueryParams : BouncedParams))
			{
				PelletEnds.Add(End);
				Trail.Add(End);

				if (bDrawPellets)
				{
					DrawDebugLine(World, Start, End, FColor::Silver, false, 1.0f);
				}

				break;
			}

			if (bDrawPellets)
			{
				DrawDebugLine(World, Start, Hit.ImpactPoint, Bounce == 0 ? FColor::Orange : FColor::Cyan, false, 1.0f);
			}

			AActor* HitActor = Hit.GetActor();
			Trail.Add(Hit.ImpactPoint);

			// our own pellet came back: it doesn't hurt
			if (HitActor && HitActor == GetOwner())
			{
				break;
			}

			Hits.Add(Hit);
			PelletEnds.Add(Hit.ImpactPoint);

			SpawnImpact(Hit, Hits.Num() <= MaxImpactEffects);

			if (HitActor)
			{
				UGameplayStatics::ApplyPointDamage(HitActor, Damage, Direction, Hit, Controller, this, nullptr);

				if (ACharacter* HitCharacter = Cast<ACharacter>(HitActor))
				{
					PelletsPerCharacter.FindOrAdd(HitCharacter)++;
				}
				else if (UPrimitiveComponent* HitComponent = Hit.GetComponent(); HitComponent && HitComponent->IsSimulatingPhysics())
				{
					HitComponent->AddImpulseAtLocation(Direction * PhysicsImpulsePerPellet, Hit.ImpactPoint);
				}
			}

			// only walls and floors bounce: a pellet stays in flesh and in anything that moves
			const UPrimitiveComponent* Surface = Hit.GetComponent();
			const bool bBounces = Bounce < Ricochets && Surface && Surface->GetCollisionObjectType() == ECC_WorldStatic && !Surface->ComponentHasTag(TEXT("Flesh"));

			if (!bBounces)
			{
				// explosive shot bursts once, where the pellet stops: not on every wall it bounced off
				if (BlastRadius > 0.0f)
				{
					BlastPoints.Add(Hit.ImpactPoint + Hit.ImpactNormal * 20.0f);
				}

				break;
			}

			// mirror off the wall and fly on with what is left of the range, a bit weaker
			Direction = Direction.MirrorByVector(Hit.ImpactNormal);
			Start = Hit.ImpactPoint + Hit.ImpactNormal * 2.0f;
			RangeLeft -= Hit.Distance;
			Damage *= RicochetDamage;
		}

		if (Tracers)
		{
			Tracers->Launch(Trail);
		}
	}

	const FVector BlastPush = Blast(BlastPoints, Controller);

	// fire and ice: once per skull or creature per shot, however many pellets it took
	if (BurnDamage > 0.0f || FreezeChance > 0.0f)
	{
		TSet<ACubeEnemy*> Touched;
		TSet<UCreatureEffects*> TouchedCreatures;

		for (const FHitResult& Hit : Hits)
		{
			if (ACubeEnemy* Enemy = Cast<ACubeEnemy>(Hit.GetActor()); Enemy && !Enemy->IsDead())
			{
				Touched.Add(Enemy);
			}
			else if (UCreatureEffects* Creature = Hit.GetActor() ? Hit.GetActor()->FindComponentByClass<UCreatureEffects>() : nullptr; Creature && Creature->IsReachable())
			{
				TouchedCreatures.Add(Creature);
			}
		}

		for (UCreatureEffects* Creature : TouchedCreatures)
		{
			if (FreezeChance > 0.0f && FMath::FRand() < FreezeChance)
			{
				Creature->Freeze(FreezeTime);
			}

			Creature->Ignite(BurnDamage, BurnTime, Controller);
		}

		for (ACubeEnemy* Enemy : Touched)
		{
			// ice first: a frozen skull won't catch fire
			if (FreezeChance > 0.0f && FMath::FRand() < FreezeChance)
			{
				Enemy->Freeze(FreezeTime);
			}

			Enemy->Ignite(BurnDamage, BurnTime, Controller);
		}
	}

	if (ChainJumps > 0)
	{
		TArray<AActor*> Struck;

		for (const FHitResult& Hit : Hits)
		{
			if (Cast<ACubeEnemy>(Hit.GetActor()) || IsChainCreature(Hit.GetActor()))
			{
				Struck.AddUnique(Hit.GetActor());
			}
		}

		ChainLightning(Struck, Controller);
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

	// rocket jump on top of the recoil. The recoil is a launch waiting for the next move: a second launch would
	// replace it, so the push is added to the waiting one
	if (ACharacter* Shooter = Cast<ACharacter>(GetOwner()); Shooter && !BlastPush.IsNearlyZero())
	{
		UCharacterMovementComponent* Movement = Shooter->GetCharacterMovement();

		if (Movement && !Movement->PendingLaunchVelocity.IsZero())
		{
			Movement->PendingLaunchVelocity += BlastPush;
		}
		else
		{
			Shooter->LaunchCharacter(BlastPush, false, false);
		}
	}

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
		// far and tiny holes are not drawn
		Hole->SetFadeScreenSize(0.001f);

		// after BulletHoleLife the opacity goes from 1 to 0 over BulletHoleFade, then the decal is removed.
		// The material uses that opacity to shrink the hole from the edge
		Hole->SetFadeOut(BulletHoleLife, BulletHoleFade, false);

		// six barrels of buckshot make hundreds of holes: the oldest go first
		if (UBloodSubsystem* Gore = GetWorld()->GetSubsystem<UBloodSubsystem>())
		{
			Gore->AddHole(Hole);
		}
	}
}

FVector ADoubleBarrelShotgun::GetMuzzleLocation(const FVector& Fallback) const
{
	TInlineComponentArray<USceneComponent*> Components(this);

	for (const USceneComponent* Component : Components)
	{
		if (Component->GetFName() == MuzzleComponentName)
		{
			return GetDrawnLocation(Component->GetComponentLocation());
		}
	}

	return Fallback;
}

void ADoubleBarrelShotgun::ChainLightning(TArray<AActor*> Struck, AController* Controller)
{
	UWorld* World = GetWorld();

	if (!World || Struck.Num() == 0)
	{
		return;
	}

	// bolts go around pillars, not through them
	FCollisionQueryParams WallParams(SCENE_QUERY_STAT(ChainLightning));
	WallParams.AddIgnoredActor(this);
	WallParams.AddIgnoredActor(GetOwner());

	// every skull alive and every creature that takes effects, gathered once for the whole shot.
	// Enemies (skulls, the widow) come first; bodies and the giant only carry a bolt when no enemy is in reach
	TArray<AActor*> Enemies;
	TArray<AActor*> Others;

	for (TActorIterator<ACubeEnemy> It(World); It; ++It)
	{
		if (!It->IsDead())
		{
			Enemies.Add(*It);
		}
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (const UCreatureEffects* Creature = It->FindComponentByClass<UCreatureEffects>(); Creature && Creature->IsReachable())
		{
			(Creature->bEnemy ? Enemies : Others).Add(*It);
		}
	}

	auto IsAlive = [](const AActor* Actor)
	{
		if (const ACubeEnemy* Enemy = Cast<ACubeEnemy>(Actor))
		{
			return !Enemy->IsDead();
		}

		const UCreatureEffects* Creature = Actor->FindComponentByClass<UCreatureEffects>();
		return Creature && Creature->IsReachable();
	};

	// the skulls the shot hit start the chains; a skull is struck once per shot, so chains don't loop between two
	const int32 Seeds = Struck.Num();
	bool bAnyBolt = false;

	for (int32 Seed = 0; Seed < Seeds; ++Seed)
	{
		AActor* Current = Struck[Seed];

		for (int32 Jump = 0; Jump < ChainJumps && Current; ++Jump)
		{
			AActor* Next = nullptr;
			const FVector From = StrikePoint(Current);

			for (const TArray<AActor*>* Pool : { &Enemies, &Others })
			{
				float NextDistance = FMath::Square(ChainRange);

				for (AActor* Candidate : *Pool)
				{
					if (!IsValid(Candidate) || Struck.Contains(Candidate) || !IsAlive(Candidate))
					{
						continue;
					}

					const FVector To = StrikePoint(Candidate);
					const float Distance = FVector::DistSquared(From, To);

					if (Distance >= NextDistance)
					{
						continue;
					}

					// the bodies and the giant are static meshes themselves: the bolt must not stop on its own ends
					FCollisionQueryParams Params = WallParams;
					Params.AddIgnoredActor(Current);
					Params.AddIgnoredActor(Candidate);
					FHitResult Wall;

					if (World->LineTraceSingleByObjectType(Wall, From, To, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
					{
						continue;
					}

					Next = Candidate;
					NextDistance = Distance;
				}

				if (Next)
				{
					break;
				}
			}

			if (!Next)
			{
				break;
			}

			Struck.Add(Next);

			if (Bolts)
			{
				Bolts->Strike(From, StrikePoint(Next));
			}

			UGameplayStatics::ApplyDamage(Next, ChainDamage, Controller, this, nullptr);
			bAnyBolt = true;
			Current = Next;
		}
	}

	// one crackle for the whole shot, however many bolts
	if (bAnyBolt && ChainSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ChainSound, Struck[0]->GetActorLocation());
	}
}

FVector ADoubleBarrelShotgun::Blast(const TArray<FVector>& Points, AController* Controller)
{
	if (Points.Num() == 0 || BlastRadius <= 0.0f)
	{
		return FVector::ZeroVector;
	}

	// the eye gets every pellet's own little fireball...
	if (BlastBalls)
	{
		for (const FVector& Point : Points)
		{
			BlastBalls->Pop(Point, BlastRadius * BlastBallSize);
		}
	}

	// ...the damage is counted in merged bursts: a whole shot into one wall is one big bang, not forty small ones
	struct FBurst
	{
		FVector Center;
		int32 Count;
	};

	TArray<FBurst> Bursts;

	for (const FVector& Point : Points)
	{
		FBurst* Near = Bursts.FindByPredicate([&](const FBurst& Burst) { return FVector::Dist(Burst.Center, Point) < BlastMergeDistance; });

		if (Near)
		{
			Near->Center = (Near->Center * Near->Count + Point) / (Near->Count + 1);
			++Near->Count;
		}
		else
		{
			Bursts.Add({ Point, 1 });
		}
	}

	ACharacter* Shooter = Cast<ACharacter>(GetOwner());
	const float SelfReach = BlastRadius * BlastSelfReach;
	FVector Push = FVector::ZeroVector;

	for (const FBurst& Burst : Bursts)
	{
		// a merged burst hurts as much as its pellets would apart, and reaches a little further
		const float Radius = BlastRadius * FMath::Pow(Burst.Count, 0.25f);

		UGameplayStatics::ApplyRadialDamage(this, BlastDamage * Burst.Count, Burst.Center, Radius, nullptr, { this, GetOwner() }, this, Controller, false, ECC_Visibility);

		if (BlastEffect)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, BlastEffect, Burst.Center, FRotator::ZeroRotator, FVector(Radius / 100.0f));
		}

		if (BlastSmokeClass)
		{
			GetWorld()->SpawnActor<AActor>(BlastSmokeClass, Burst.Center, FRotator::ZeroRotator);
		}

		// rocket jump: it throws us too, hard up close, nothing at the edge of the reach. Big bursts a bit harder
		if (Shooter && BlastSelfPush > 0.0f)
		{
			const FVector Away = Shooter->GetActorLocation() - Burst.Center;
			const float Distance = Away.Size();

			if (Distance < SelfReach)
			{
				Push += Away.GetSafeNormal() * BlastSelfPush * (1.0f - Distance / SelfReach) * FMath::Min(FMath::Sqrt(static_cast<float>(Burst.Count)), 2.0f);
			}
		}
	}

	// one bang per shot is enough for the ear
	if (BlastSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BlastSound, Bursts[0].Center, FMath::Min(0.5f + 0.1f * Bursts.Num(), 1.2f), FMath::FRandRange(0.9f, 1.1f));
	}

	// a shot into a corner makes several bursts: together they still throw no harder than one big one
	return Push.GetClampedToMaxSize(BlastSelfPush * 2.0f);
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

	// a full gun needs no reload; a gun that only waited to start one can fire the new shell right away
	if (CurrentBullets > 0 && (IsFull() || !bReloading))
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

	if (BlastBalls && BlastBallMaterial)
	{
		BlastBalls->SetMaterial(0, BlastBallMaterial);
	}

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

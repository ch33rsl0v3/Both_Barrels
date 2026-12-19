// Both Barrels

#include "TowerZone.h"
#include "BloodSubsystem.h"
#include "CubeEnemy.h"
#include "Components/BoxComponent.h"
#include "Kismet/GameplayStatics.h"

ATowerZone::ATowerZone()
{
	PrimaryActorTick.bCanEverTick = true;

	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	RootComponent = Zone;
	Zone->SetBoxExtent(FVector(2400.0f, 2400.0f, 1500.0f));
	Zone->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Zone->SetHiddenInGame(true);
}

void ATowerZone::SetHeld(bool bInHeld)
{
	bHeld = bInHeld;

	if (bHeld)
	{
		for (const TWeakObjectPtr<AActor>& Enemy : Alive)
		{
			if (Enemy.IsValid())
			{
				Enemy->Destroy();
			}
		}

		Alive.Reset();
	}
}

void ATowerZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);

	// the zone only works while the player is in it; its enemies give up on him once he leaves (ACubeEnemy::SetHome)
	if (bHeld || !Player || !IsInside(Player->GetActorLocation()))
	{
		return;
	}

	if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
	{
		Blood->MaxAttackers = MaxAttackers;
		Blood->AttackPause = AttackPause;
	}

	// killed ones free their place
	Alive.RemoveAll([](const TWeakObjectPtr<AActor>& Enemy) { return !Enemy.IsValid(); });

	SpawnCooldown -= DeltaSeconds;

	if (SpawnCooldown <= 0.0f && Alive.Num() < MaxAlive)
	{
		SpawnCooldown = SpawnInterval;
		SpawnOne(Player->GetActorLocation());
	}
}

void ATowerZone::SpawnOne(const FVector& PlayerLocation)
{
	const FZoneEnemy* Kind = PickEnemy();

	if (!Kind)
	{
		return;
	}

	FVector Location;

	if (!FindSpawnPoint(PlayerLocation, Location))
	{
		// no good spot this time, the next tick tries again
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

	if (AActor* Enemy = GetWorld()->SpawnActor<AActor>(Kind->Class, Location, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), Params))
	{
		Alive.Add(Enemy);

		if (ACubeEnemy* Cube = Cast<ACubeEnemy>(Enemy))
		{
			Cube->SetHome(this, Enemy->GetActorLocation());
		}
	}
}

const FZoneEnemy* ATowerZone::PickEnemy() const
{
	// a lottery: every kind that still has room gets tickets by its chance
	TArray<const FZoneEnemy*> Candidates;
	float TotalChance = 0.0f;

	for (const FZoneEnemy& Kind : Enemies)
	{
		if (!Kind.Class || Kind.Chance <= 0.0f)
		{
			continue;
		}

		if (Kind.MaxAlive > 0)
		{
			// exact class: a red skull made from the plain skull does not count as a plain one
			const int32 Count = Alive.FilterByPredicate([&Kind](const TWeakObjectPtr<AActor>& Enemy) { return Enemy.IsValid() && Enemy->GetClass() == Kind.Class; }).Num();

			if (Count >= Kind.MaxAlive)
			{
				continue;
			}
		}

		Candidates.Add(&Kind);
		TotalChance += Kind.Chance;
	}

	float Ticket = FMath::FRandRange(0.0f, TotalChance);

	for (const FZoneEnemy* Kind : Candidates)
	{
		Ticket -= Kind->Chance;

		if (Ticket <= 0.0f)
		{
			return Kind;
		}
	}

	return Candidates.Num() > 0 ? Candidates.Last() : nullptr;
}

bool ATowerZone::FindSpawnPoint(const FVector& PlayerLocation, FVector& OutLocation) const
{
	const FVector Extent = Zone->GetUnscaledBoxExtent();

	FCollisionObjectQueryParams Blockers;
	Blockers.AddObjectTypesToQuery(ECC_WorldStatic);
	Blockers.AddObjectTypesToQuery(ECC_WorldDynamic);

	const FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(TowerZoneSpawn), false, this);

	// a few random tries, most of the box is good space so one of them almost always works
	for (int32 Try = 0; Try < 10; ++Try)
	{
		const FVector Local(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), FMath::FRandRange(-Extent.Z, Extent.Z));
		FVector Location = Zone->GetComponentTransform().TransformPosition(Local);

		const float Distance = FVector::Dist(Location, PlayerLocation);

		if (Distance < SpawnDistance.X || Distance > SpawnDistance.Y)
		{
			continue;
		}

		// never behind a wall: the box is square and the tower is round, its corners are outside.
		// If something is in the way, the enemy appears in front of it, on the player's side
		FHitResult Hit;

		if (GetWorld()->LineTraceSingleByObjectType(Hit, PlayerLocation, Location, Blockers, TraceParams))
		{
			if (Hit.Distance < SpawnDistance.X)
			{
				continue;
			}

			Location = Hit.Location - (Location - PlayerLocation).GetSafeNormal() * 150.0f;
		}

		if (IsInside(Location))
		{
			OutLocation = Location;
			return true;
		}
	}

	return false;
}

bool ATowerZone::IsInside(const FVector& WorldLocation) const
{
	// a plain point-in-box test, the zone needs no collision
	const FVector Local = Zone->GetComponentTransform().InverseTransformPosition(WorldLocation);
	return FBox(-Zone->GetUnscaledBoxExtent(), Zone->GetUnscaledBoxExtent()).IsInside(Local);
}

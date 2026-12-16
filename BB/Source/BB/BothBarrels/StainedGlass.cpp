// Copyright Epic Games, Inc. All Rights Reserved.

#include "StainedGlass.h"
#include "CubeChunk.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AStainedGlass::AStainedGlass()
{
	Glass = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Glass"));
	RootComponent = Glass;
	Glass->SetMobility(EComponentMobility::Static);
	Glass->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	ShardMesh = Cube.Object;

	ShardClass = ACubeChunk::StaticClass();
}

float AStainedGlass::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bBroken)
	{
		return 0.0f;
	}

	FVector ShotDirection = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal() : GetActorForwardVector();

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		ShotDirection = static_cast<const FPointDamageEvent&>(DamageEvent).ShotDirection.GetSafeNormal();
	}

	// every pellet of a shot counts as one hit
	if (++Hits >= HitsToBreak)
	{
		Break(ShotDirection);
	}

	return DamageAmount;
}

void AStainedGlass::Break(const FVector& ShotDirection)
{
	if (bBroken)
	{
		return;
	}

	bBroken = true;

	const FBox Box = Glass->Bounds.GetBox();
	UMaterialInterface* Material = Glass->GetMaterial(0);

	// the window turns into nothing: no collision, no picture
	Glass->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glass->SetVisibility(false);

	if (BreakSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, BreakSound, Box.GetCenter(), FMath::FRandRange(0.9f, 1.1f), FMath::FRandRange(0.9f, 1.1f));
	}

	if (!ShardMesh || !ShardClass)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// thin glowing slivers from all over the window, mostly along the shot, falling like rain
	const float MeshSize = ShardMesh->GetBounds().BoxExtent.GetMax() * 2.0f;

	for (int32 Index = 0; Index < ShardCount; ++Index)
	{
		const FVector Location(FMath::FRandRange(Box.Min.X, Box.Max.X), FMath::FRandRange(Box.Min.Y, Box.Max.Y), FMath::FRandRange(Box.Min.Z, Box.Max.Z));
		const FRotator Rotation = FRotator(FMath::FRandRange(-180.0f, 180.0f), FMath::FRandRange(-180.0f, 180.0f), FMath::FRandRange(-180.0f, 180.0f));
		ACubeChunk* Shard = GetWorld()->SpawnActor<ACubeChunk>(ShardClass, Location, Rotation, SpawnParams);

		if (!Shard)
		{
			continue;
		}

		const float Size = FMath::FRandRange(ShardSize.X, ShardSize.Y) / FMath::Max(MeshSize, 1.0f);
		Shard->InitPiece(ShardMesh, FVector(Size, Size * FMath::FRandRange(0.4f, 1.0f), Size * 0.06f), Material, nullptr, 0.0f, 0, {}, {});

		UStaticMeshComponent* Mesh = Shard->GetMesh();
		Mesh->SetPhysicsLinearVelocity(ShotDirection * ShardSpeed * FMath::FRandRange(0.3f, 1.2f) + FMath::VRand() * 250.0f);
		Mesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(300.0f, 1200.0f));
	}
}

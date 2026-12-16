// Both Barrels

#include "BloodSubsystem.h"
#include "CubeChunk.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

UDecalComponent* UBloodSubsystem::SplatOnSurface(UMaterialInterface* Material, const FHitResult& Hit, float Size)
{
	UPrimitiveComponent* Surface = Hit.GetComponent();

	if (!Material || !Surface)
	{
		return nullptr;
	}

	// a decal projects along its X: into the surface, turned at random so no two splats look the same
	FRotator Rotation = (-Hit.ImpactNormal).Rotation();
	Rotation.Roll = FMath::FRandRange(0.0f, 360.0f);

	// decal size is half the box. A deeper box lets the splat wrap over small bumps and edges
	const FVector Extent(FMath::Max(Size * 0.25f, 6.0f), Size * 0.5f, Size * 0.5f);

	UDecalComponent* Splat = UGameplayStatics::SpawnDecalAttached(Material, Extent, Surface, NAME_None,
		Hit.ImpactPoint, Rotation, EAttachLocation::KeepWorldPosition);

	if (!Splat)
	{
		return nullptr;
	}

	Splat->SetFadeScreenSize(0.0f);

	// newer splats draw over older ones
	Splat->SetSortOrder(++SplatCount % 1000);

	Splats.Add(Splat);

	// over the limit: the oldest live splat fades out quickly and removes itself
	while (Splats.Num() > MaxSplats)
	{
		if (UDecalComponent* Oldest = Splats[0].Get())
		{
			Oldest->SetFadeOut(0.0f, 0.5f, false);
		}

		Splats.RemoveAt(0);
	}

	return Splat;
}

bool UBloodSubsystem::SplatAlong(UMaterialInterface* Material, const FVector& Start, const FVector& Direction, float Reach, float Size, const AActor* Ignore)
{
	UWorld* World = GetWorld();

	if (!World || !Material)
	{
		return false;
	}

	// blood only lands on the level and props, never on pawns (the player, other enemies)
	FCollisionObjectQueryParams ObjectTypes;
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectTypes.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BloodSplat));
	QueryParams.AddIgnoredActor(Ignore);

	FHitResult Hit;

	if (!World->LineTraceSingleByObjectType(Hit, Start, Start + Direction.GetSafeNormal() * Reach, ObjectTypes, QueryParams))
	{
		return false;
	}

	// blood that flew further spreads wider
	const float Spread = 1.0f + 0.6f * Hit.Time;

	return SplatOnSurface(Material, Hit, Size * Spread) != nullptr;
}

void UBloodSubsystem::AddChunk(AActor* Chunk)
{
	Chunks.Add(Chunk);

	while (Chunks.Num() > MaxChunks)
	{
		if (ACubeChunk* Oldest = Cast<ACubeChunk>(Chunks[0].Get()))
		{
			Oldest->Retire();
		}

		Chunks.RemoveAt(0);
	}
}

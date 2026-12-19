// Both Barrels

#include "BloodSubsystem.h"
#include "CubeChunk.h"
#include "Components/DecalComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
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

	// far and tiny splats are not drawn
	Splat->SetFadeScreenSize(0.001f);

	// newer splats draw over older ones
	Splat->SetSortOrder(++SplatCount % 1000);

	// wounds on enemies go with their body a moment later: only the level's splats count toward the limit
	if (!Cast<APawn>(Surface->GetOwner()))
	{
		Splats.Add(Splat);
		Evict(Splats, MaxSplats);
	}

	return Splat;
}

void UBloodSubsystem::AddHole(UDecalComponent* Hole)
{
	Holes.Add(Hole);
	Evict(Holes, MaxHoles);
}

void UBloodSubsystem::Evict(TArray<TWeakObjectPtr<UDecalComponent>>& List, int32 Max)
{
	if (List.Num() <= Max)
	{
		return;
	}

	// decals that are already gone don't hold a place
	List.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& Decal) { return !Decal.IsValid(); });

	// over the limit: the oldest live decal fades out quickly and removes itself
	while (List.Num() > Max)
	{
		if (UDecalComponent* Oldest = List[0].Get())
		{
			Oldest->SetFadeOut(0.0f, 0.5f, false);
		}

		List.RemoveAt(0);
	}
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

void UBloodSubsystem::Threaten(const AActor* Source, float Charge)
{
	Threats.RemoveAll([](const FThreat& Threat) { return !Threat.Source.IsValid() || !Threat.IsFresh(); });

	FThreat* Threat = Threats.FindByPredicate([Source](const FThreat& Other) { return Other.Source == Source; });

	if (!Threat)
	{
		Threat = &Threats.AddDefaulted_GetRef();
		Threat->Source = Source;
	}

	Threat->Charge = FMath::Clamp(Charge, 0.0f, 1.0f);
	Threat->Frame = GFrameCounter;
}

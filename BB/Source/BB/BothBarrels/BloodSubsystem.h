// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BloodSubsystem.generated.h"

class UDecalComponent;
class UMaterialInterface;

/** Something died at Location; Size is its edge in cm */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnGoreKill, const FVector& /*Location*/, float /*Size*/);

/** The player earned blood (experience): Amount from a kill */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBloodEarned, float /*Amount*/);

/** Someone is about to hit the player */
struct FThreat
{
	TWeakObjectPtr<const AActor> Source;

	/** How close the strike is: 0 = the wind-up starts, 1 = it strikes */
	float Charge = 0.0f;

	/** The frame it was last reported */
	uint64 Frame = 0;

	/** Attackers report every frame: an old report means the attack is over */
	bool IsFresh() const { return GFrameCounter - Frame <= 2; }
};

/**
 *  Keeps the gore of one level under a limit: blood splats on surfaces and meat chunks on the floor.
 *  When a new one comes over the limit, the oldest goes away.
 */
UCLASS()
class BB_API UBloodSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	/** Fires on every kill, for anything that reacts to deaths (the rust paint mode) */
	FOnGoreKill OnKill;

	/** Fires when a kill gives blood, the experience that fills the thermometer */
	FOnBloodEarned OnBloodEarned;

	/** Most blood splats in the level at once */
	int32 MaxSplats = 600;

	/** Most meat chunks in the level at once */
	int32 MaxChunks = 300;

	/** Puts a splat of the given diameter on the surface the hit landed on. It rides along if that surface moves */
	UDecalComponent* SplatOnSurface(UMaterialInterface* Material, const FHitResult& Hit, float Size);

	/** Throws blood from Start along Direction. If it reaches a surface within Reach, a splat lands there. Returns true if it landed */
	bool SplatAlong(UMaterialInterface* Material, const FVector& Start, const FVector& Direction, float Reach, float Size, const AActor* Ignore);

	/** Most bullet holes in the level at once */
	int32 MaxHoles = 150;

	/** Counts a new bullet hole. If there are too many, the oldest one fades out */
	void AddHole(UDecalComponent* Hole);

	/** Counts a new chunk. If there are too many, the oldest one is asked to go */
	void AddChunk(AActor* Chunk);

	/** Most enemies winding up or striking at the same moment, so attacks come one or two at a time */
	int32 MaxAttackers = 2;

	/** After an attack ends, nobody starts the next one for this long */
	float AttackPause = 0.0f;

	/** An enemy wants to attack: true if there is room, and then it counts as attacking until EndAttack */
	bool TryStartAttack()
	{
		if (Attackers >= MaxAttackers || GetWorld()->GetTimeSeconds() < NextAttackTime)
		{
			return false;
		}

		++Attackers;
		return true;
	}

	void EndAttack()
	{
		Attackers = FMath::Max(Attackers - 1, 0);
		NextAttackTime = GetWorld()->GetTimeSeconds() + AttackPause;
	}

	/** An attack on the player is coming from Source. Call every frame of the wind-up, the strike, the shot's flight */
	void Threaten(const AActor* Source, float Charge);

	/** For the arrows at the screen edge. Some may be over, see IsFresh */
	const TArray<FThreat>& GetThreats() const { return Threats; }

private:

	TArray<TWeakObjectPtr<UDecalComponent>> Splats;

	TArray<TWeakObjectPtr<UDecalComponent>> Holes;

	/** Keeps List under Max: the oldest live decals fade out quickly */
	static void Evict(TArray<TWeakObjectPtr<UDecalComponent>>& List, int32 Max);

	/** Splats made so far, for the draw order */
	int32 SplatCount = 0;

	TArray<TWeakObjectPtr<AActor>> Chunks;

	int32 Attackers = 0;

	float NextAttackTime = 0.0f;

	TArray<FThreat> Threats;
};

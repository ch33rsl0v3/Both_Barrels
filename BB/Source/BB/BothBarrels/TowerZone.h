// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TowerZone.generated.h"

class UBoxComponent;

/** One kind of enemy a zone can send, and how likely it is */
USTRUCT(BlueprintType)
struct FZoneEnemy
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category="Enemy")
	TSubclassOf<AActor> Class;

	/** Share of the spawns: 3 and 1 mean 75% and 25% */
	UPROPERTY(EditAnywhere, Category="Enemy", meta = (ClampMin = 0))
	float Chance = 1.0f;

	/** Never more of this kind alive at once. 0 = only the zone's limit counts */
	UPROPERTY(EditAnywhere, Category="Enemy", meta = (ClampMin = 0))
	int32 MaxAlive = 0;
};

/**
 *  A part of the tower with its own enemies. While the player is inside the box,
 *  the zone keeps its enemies topped up, picking each new one by chance.
 *  The tower is a stack of these: the higher the zone, the nastier the list.
 */
UCLASS()
class ATowerZone : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Zone;

protected:

	/** Who lives here */
	UPROPERTY(EditAnywhere, Category="Zone")
	TArray<FZoneEnemy> Enemies;

	/** How many of the zone's enemies can be alive at once */
	UPROPERTY(EditAnywhere, Category="Zone", meta = (ClampMin = 0))
	int32 MaxAlive = 6;

	/** A new enemy comes this often while there is room for it */
	UPROPERTY(EditAnywhere, Category="Zone", meta = (ClampMin = 0.05, Units = "Seconds"))
	float SpawnInterval = 1.0f;

	/** New enemies appear this far from the player, min and max: not in the face, not lost in the fog */
	UPROPERTY(EditAnywhere, Category="Zone", meta = (Units = "cm"))
	FVector2D SpawnDistance = FVector2D(900.0f, 2500.0f);

	/** Skulls sent from this floor have this much more health: higher up they take more lead */
	UPROPERTY(EditAnywhere, Category="Zone", meta = (ClampMin = 0.1))
	float HealthScale = 1.0f;

	/** How many may attack the player at the same moment while he is on this floor */
	UPROPERTY(EditAnywhere, Category="Zone", meta = (ClampMin = 1))
	int32 MaxAttackers = 2;

	/** After an attack on this floor ends, nobody starts the next one for this long: a moment to breathe */
	UPROPERTY(EditAnywhere, Category="Zone", meta = (ClampMin = 0, Units = "Seconds"))
	float AttackPause = 0.0f;

public:

	float GetHealthScale() const { return HealthScale; }

	ATowerZone();

	virtual void Tick(float DeltaSeconds) override;

	/** Is this point on the zone's floor */
	bool IsInside(const FVector& WorldLocation) const;

	/** A boss fight: no new enemies, and the ones about go away. Released, it fills up again */
	void SetHeld(bool bInHeld);

protected:

	/** Brings one more enemy in, if the zone has room for it */
	void SpawnOne(const FVector& PlayerLocation);

	/** Picks the kind by chance, skipping the kinds that are at their limit */
	const FZoneEnemy* PickEnemy() const;

	/** A free spot in the zone at the right distance from the player, false if none was found */
	bool FindSpawnPoint(const FVector& PlayerLocation, FVector& OutLocation) const;

	TArray<TWeakObjectPtr<AActor>> Alive;

	float SpawnCooldown = 0.0f;

	bool bHeld = false;
};

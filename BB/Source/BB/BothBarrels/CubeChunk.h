// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CubeChunk.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class USoundBase;

/**
 *  A piece of a killed cube. Flies on physics and leaves blood where it slams into something.
 *  Once it settles it stops simulating and just lies there, like spent shells.
 */
UCLASS()
class BB_API ACubeChunk : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

protected:

	/** Splats it can leave on hard landings */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInterface>> BloodDecals;

	/** Sounds of a wet landing */
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> LandSounds;

	/** Splats left before it runs dry */
	int32 SplatsLeft = 3;

	/** Edge of the chunk, cm */
	float ChunkSize = 25.0f;

	float SpawnTime = 0.0f;

	float LastSplatTime = -1.0f;

	/** Shrinking away: when it started, -1 = not yet */
	float RetireStart = -1.0f;

	FVector StartScale = FVector::OneVector;

	FTimerHandle SettleTimer;

	FTimerHandle ShrinkTimer;

public:

	ACubeChunk();

	/** Gives the chunk its size, look and blood. Call right after spawning, before the push */
	void Init(float Size, UMaterialInterface* Material, float Flesh, int32 Stencil, const TArray<TObjectPtr<UMaterialInterface>>& Decals, const TArray<TObjectPtr<USoundBase>>& Sounds);

	UStaticMeshComponent* GetMesh() const { return Mesh; }

	/** Shrinks away and removes itself (too many chunks in the level) */
	void Retire();

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	/** Stops the physics once the chunk lies still */
	void SettleCheck();

	void ShrinkStep();
};

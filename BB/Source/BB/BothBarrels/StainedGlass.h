// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StainedGlass.generated.h"

class ACubeChunk;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  A stained-glass window that a shot breaks: the panes burst into glowing shards and the opening is free to fly through.
 *  Give it the window's glass mesh and material in the level.
 */
UCLASS()
class BB_API AStainedGlass : public AActor
{
	GENERATED_BODY()

protected:

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Glass;

	/** Hits it takes before it breaks */
	UPROPERTY(EditAnywhere, Category="Glass", meta = (ClampMin = 1))
	int32 HitsToBreak = 1;

	/** Shards it bursts into */
	UPROPERTY(EditAnywhere, Category="Glass", meta = (ClampMin = 0, ClampMax = 200))
	int32 ShardCount = 40;

	/** Shard size range */
	UPROPERTY(EditAnywhere, Category="Glass", meta = (Units = "cm"))
	FVector2D ShardSize = FVector2D(12.0f, 35.0f);

	/** How fast the shards fly along the shot */
	UPROPERTY(EditAnywhere, Category="Glass", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float ShardSpeed = 900.0f;

	/** A thin piece of glass; empty = a flattened engine cube */
	UPROPERTY(EditAnywhere, Category="Glass")
	TObjectPtr<UStaticMesh> ShardMesh;

	UPROPERTY(EditAnywhere, Category="Glass")
	TObjectPtr<USoundBase> BreakSound;

	UPROPERTY(EditAnywhere, Category="Glass")
	TSubclassOf<ACubeChunk> ShardClass;

public:

	AStainedGlass();

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintCallable, Category="Glass")
	void Break(const FVector& ShotDirection);

	UFUNCTION(BlueprintPure, Category="Glass")
	bool IsBroken() const { return bBroken; }

protected:

	int32 Hits = 0;
	bool bBroken = false;
};

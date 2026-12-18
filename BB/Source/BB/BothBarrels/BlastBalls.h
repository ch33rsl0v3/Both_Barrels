// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "BlastBalls.generated.h"

/** One small fireball: where, how big, and how long it has been going */
struct FBlastBall
{
	FVector Center = FVector::ZeroVector;
	float Radius = 0.0f;
	float Age = 0.0f;
	FQuat Spin = FQuat::Identity;
};

/**
 *  Explosive shot's look: every pellet that lands pops a small fireball right there.
 *  They swell in a blink and shrink away, a few hundredths of a second apart, like a string of firecrackers.
 *  All are instances of one ball; the style filter finds them by their stencil and paints them fire.
 */
UCLASS(ClassGroup=(BB), meta=(BlueprintSpawnableComponent))
class BB_API UBlastBalls : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:

	/** How long it takes a ball to swell */
	UPROPERTY(EditAnywhere, Category="Blast", meta = (ClampMin = 0.01, Units = "s"))
	float GrowTime = 0.05f;

	/** How long a ball lives in all */
	UPROPERTY(EditAnywhere, Category="Blast", meta = (ClampMin = 0.02, Units = "s"))
	float Life = 0.3f;

	/** The latest a ball can pop after its pellet landed: spreads one shot's bangs out a little */
	UPROPERTY(EditAnywhere, Category="Blast", meta = (ClampMin = 0, Units = "s"))
	float MaxDelay = 0.07f;

	/** Balls float up this fast while they live: 0 for bursts, more for flames licking upward */
	UPROPERTY(EditAnywhere, Category="Blast", meta = (Units = "CentimetersPerSecond"))
	float RiseSpeed = 0.0f;

	/** The style filter paints pixels with this stencil as fire */
	UPROPERTY(EditAnywhere, Category="Blast")
	int32 BlastStencil = 7;

	UBlastBalls();

	/** Pops one ball */
	void Pop(const FVector& Center, float Radius);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

	TArray<FBlastBall> Balls;

	/** This frame's balls, kept so nothing is allocated every frame */
	TArray<FTransform> Pieces;
};

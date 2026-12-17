// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "PelletTracers.h"
#include "LightningBolts.generated.h"

/** One bolt between two points, alive for a moment */
struct FLightningBolt
{
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float TimeLeft = 0.0f;
};

/**
 *  Chain lightning bolts: a jagged line between two skulls that shakes every frame and is gone in a blink.
 *  Drawn the same way as the pellet tracers, but with its own stencil, so the style filter gives it its own colour.
 */
UCLASS(ClassGroup=(BB), meta=(BlueprintSpawnableComponent))
class BB_API ULightningBolts : public UPelletTracers
{
	GENERATED_BODY()

public:

	/** How long a bolt stays */
	UPROPERTY(EditAnywhere, Category="Lightning", meta = (ClampMin = 0.01, Units = "s"))
	float BoltLife = 0.18f;

	/** How far a bend of the zigzag goes off the straight line, as a share of the bolt's length */
	UPROPERTY(EditAnywhere, Category="Lightning", meta = (ClampMin = 0))
	float Jagged = 0.07f;

	/** One bend every this many cm */
	UPROPERTY(EditAnywhere, Category="Lightning", meta = (ClampMin = 10, Units = "cm"))
	float BendStep = 70.0f;

	ULightningBolts();

	/** A bolt from one point to another */
	void Strike(const FVector& From, const FVector& To);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	TArray<FLightningBolt> Bolts;
};

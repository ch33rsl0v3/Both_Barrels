// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BloodClot.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class USoundBase;
class UNiagaraSystem;
class UBlastBalls;

/**
 *  A clot of blood the red skull spits. Slow and big so you can see it coming and fly out of the way.
 *  Hitting the player blows out a candle; hitting a wall leaves a splat.
 */
UCLASS(abstract)
class BB_API ABloodClot : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Little balls left behind in flight: fire for a fireball, glints for glass. Off while TrailEvery is 0 */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBlastBalls> Trail;

protected:

	UPROPERTY(EditAnywhere, Category="Clot", meta = (ClampMin = 1, Units = "cm"))
	float Radius = 22.0f;

	/** How big it looks next to how big it hits: above 1 to be seen from across the shaft without being harder to dodge */
	UPROPERTY(EditAnywhere, Category="Clot", meta = (ClampMin = 0.1))
	float LookScale = 1.0f;

	/** It sags a little in flight */
	UPROPERTY(EditAnywhere, Category="Clot", meta = (ClampMin = 0, Units = "CentimetersPerSecondSquared"))
	float Gravity = 250.0f;

	UPROPERTY(EditAnywhere, Category="Clot", meta = (ClampMin = 0.1, Units = "Seconds"))
	float Life = 5.0f;

	/** The style filter paints this stencil as blood */
	UPROPERTY(EditAnywhere, Category="Clot")
	int32 BloodStencil = 3;

	UPROPERTY(EditAnywhere, Category="Clot")
	TArray<TObjectPtr<UMaterialInterface>> SplatDecals;

	UPROPERTY(EditAnywhere, Category="Clot")
	FVector2D SplatSize = FVector2D(90.0f, 150.0f);

	UPROPERTY(EditAnywhere, Category="Clot")
	TObjectPtr<USoundBase> SplatSound;

	UPROPERTY(EditAnywhere, Category="Clot")
	TObjectPtr<UNiagaraSystem> SplatBurst;

	/** How often it drops a trail ball; 0 for no trail */
	UPROPERTY(EditAnywhere, Category="Clot|Trail", meta = (ClampMin = 0, Units = "s"))
	float TrailEvery = 0.0f;

	/** A trail ball's size, as a share of the shot's */
	UPROPERTY(EditAnywhere, Category="Clot|Trail", meta = (ClampMin = 0))
	float TrailSize = 0.7f;

	/** Turns as it flies instead of stretching along its path, like a thrown star */
	UPROPERTY(EditAnywhere, Category="Clot")
	bool bTumble = false;

	FVector Velocity = FVector::ZeroVector;

	float TrailTime = 0.0f;

	float Age = 0.0f;

public:

	ABloodClot();

	/** Sends it off */
	void Launch(const FVector& InVelocity);

	/** How fast it sags, for aiming over a distance */
	float GetGravity() const { return Gravity; }

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	/** Bursts where it landed */
	void Burst(const FHitResult* Hit);
};

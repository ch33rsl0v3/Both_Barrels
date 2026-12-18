// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SwingingChandelier.generated.h"

class UStaticMeshComponent;
class UDamageType;

/** Something hanging off the chandelier that swings on its own: a cage on its chain */
USTRUCT()
struct FChandelierDangle
{
	GENERATED_BODY()

	TWeakObjectPtr<AActor> Actor;

	/** How it hangs when nothing moves, relative to the chandelier */
	FQuat RestRotation = FQuat::Identity;

	/** Tilt and tilt speed, a rotation vector in the world's XY plane (radians) */
	FVector2D Angle = FVector2D::ZeroVector;
	FVector2D Speed = FVector2D::ZeroVector;

	/** From where it hangs to the bottom of the cage */
	float Length = 500.0f;
};

/**
 *  The iron hoop hanging in the shaft. The actor sits on the point it hangs from and swings around it like a pendulum:
 *  shots push it, it leans under the player's weight, landing on it and jumping off it rock it.
 *  Everything attached to the actor in the level swings with it. Attached actors tagged Dangle
 *  (a cage's top chain) also sway on their own, lagging behind the hoop.
 */
UCLASS()
class ASwingingChandelier : public AActor
{
	GENERATED_BODY()

	/** The point it hangs from: the actor turns around this */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Pivot;

	/** The hoop itself, below the pivot */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Hoop;

protected:

	/** One full swing there and back, seconds: longer = heavier and slower */
	UPROPERTY(EditAnywhere, Category="Swing", meta = (ClampMin = 0.5, Units = "Seconds"))
	float SwingPeriod = 4.5f;

	/** How fast a swing dies down */
	UPROPERTY(EditAnywhere, Category="Swing", meta = (ClampMin = 0))
	float Damping = 0.2f;

	/** It never tilts further than this */
	UPROPERTY(EditAnywhere, Category="Swing", meta = (ClampMin = 1, ClampMax = 80, Units = "Degrees"))
	float MaxAngle = 30.0f;

	/** Swing speed one pellet of DamageReference adds, hitting square on at the hoop's depth */
	UPROPERTY(EditAnywhere, Category="Swing|Shots", meta = (ClampMin = 0, Units = "DegreesPerSecond"))
	float ShotKick = 1.5f;

	/** The pellet damage ShotKick is set for: stronger pellets push harder */
	UPROPERTY(EditAnywhere, Category="Swing|Shots", meta = (ClampMin = 1))
	float DamageReference = 10.0f;

	/** Explosions push this many times harder than a pellet of the same damage */
	UPROPERTY(EditAnywhere, Category="Swing|Shots", meta = (ClampMin = 0))
	float BlastScale = 2.0f;

	/** The player's weight against the hoop's: how far it leans when the player stands on its edge */
	UPROPERTY(EditAnywhere, Category="Swing|Player", meta = (ClampMin = 0))
	float PlayerWeight = 0.25f;

	/** How much landing on it rocks it */
	UPROPERTY(EditAnywhere, Category="Swing|Player", meta = (ClampMin = 0))
	float LandKick = 0.08f;

	/** How much jumping off it (a shot's recoil) rocks it back */
	UPROPERTY(EditAnywhere, Category="Swing|Player", meta = (ClampMin = 0))
	float LaunchKick = 0.08f;

	/** Attached actors with this tag sway on their own */
	UPROPERTY(EditAnywhere, Category="Swing|Dangles")
	FName DangleTag = TEXT("Dangle");

	UPROPERTY(EditAnywhere, Category="Swing|Dangles", meta = (ClampMin = 0.3, Units = "Seconds"))
	float DanglePeriod = 3.2f;

	UPROPERTY(EditAnywhere, Category="Swing|Dangles", meta = (ClampMin = 0))
	float DangleDamping = 0.35f;

	/** How hard the hoop's jerks pull the dangles along */
	UPROPERTY(EditAnywhere, Category="Swing|Dangles", meta = (ClampMin = 0))
	float DangleFollow = 1.0f;

	UPROPERTY(EditAnywhere, Category="Swing|Dangles", meta = (ClampMin = 1, ClampMax = 80, Units = "Degrees"))
	float DangleMaxAngle = 40.0f;

public:

	UStaticMeshComponent* GetHoop() const { return Hoop; }


	ASwingingChandelier();

	virtual void Tick(float DeltaSeconds) override;

	/** A push at a point of HitActor (the hoop or a part): Direction is where the push goes, Strength in pellets of DamageReference */
	void Push(const AActor* HitActor, const FVector& At, const FVector& Direction, float Strength);

	/** The player landed on it. A still chandelier sleeps (no tick): this wakes it, with the speed the player came in at */
	void PlayerLanded(const FVector& PlayerVelocity);

	/** The chandelier this actor hangs from or belongs to, if any */
	static ASwingingChandelier* FindOwning(AActor* Actor);

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnPointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation, UPrimitiveComponent* HitComponent,
		FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser);

	UFUNCTION()
	void OnRadialDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, FVector Origin, const FHitResult& HitInfo,
		AController* InstigatedBy, AActor* DamageCauser);

	/** The player's weight, landing and jumping off */
	void FeelPlayer(float DeltaSeconds, FVector2D& Accel);

	/** The cages: their own little pendulums, shaken by the hoop */
	void SwingDangles(float DeltaSeconds, const FVector2D& HoopAccel);

	/** Turns the cages to their current tilt */
	void PoseDangles();

	/** Is this actor one of ours: the chandelier or something hanging off it */
	bool IsPart(const AActor* Actor) const;

	/** Swing speed change for a push at a point around a pivot */
	FVector2D KickAround(const FVector& PivotLocation, float PendulumLength, const FVector& At, const FVector& Direction, float Strength) const;

	/** Distance from the pivot down to the hoop: the pendulum's length */
	float Length = 800.0f;

	FQuat RestRotation = FQuat::Identity;

	/** Tilt and tilt speed, a rotation vector in the world's XY plane (radians) */
	FVector2D Angle = FVector2D::ZeroVector;
	FVector2D Speed = FVector2D::ZeroVector;

	UPROPERTY()
	TArray<FChandelierDangle> Dangles;

	bool bPlayerOn = false;
	FVector LastPlayerVelocity = FVector::ZeroVector;

	/** Starts ticking again */
	void Wake();

	/** Everything has come to rest: stop ticking until the next push or landing */
	bool IsStill() const;

	/** One small step of the simulation */
	void Step(float DeltaSeconds);

	/** Held where it is, frozen in ice say: it doesn't swing on until let go */
	virtual bool IsHeldStill() const { return false; }
};

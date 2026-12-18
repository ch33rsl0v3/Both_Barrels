// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "SwingingChandelier.h"
#include "HangedBody.generated.h"

class UCreatureEffects;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;

/**
 *  A body hung upside down by the ankles on the chains floor. Swings like the chandelier (the body is its hoop)
 *  and bleeds like the crucified giant: a spray back out along the shot, wounds on the body, blood running down
 *  off the head to whatever is below.
 */
UCLASS()
class AHangedBody : public ASwingingChandelier
{
	GENERATED_BODY()

protected:

	/** Blood splat decals, one picked at random */
	UPROPERTY(EditAnywhere, Category="Blood")
	TArray<TObjectPtr<UMaterialInterface>> BloodDecals;

	/** Spray from the wound, once per shot */
	UPROPERTY(EditAnywhere, Category="Blood")
	TObjectPtr<UNiagaraSystem> HitSpray;

	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0))
	float SpraySize = 1.5f;

	/** Wound on the body where a pellet went in */
	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D WoundSize = FVector2D(15.0f, 35.0f);

	/** Chance a pellet leaves a wound */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, ClampMax = 1))
	float WoundChance = 0.6f;

	/** Chance a pellet's blood runs down off the body to whatever is below */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, ClampMax = 1))
	float DripChance = 0.5f;

	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D DripSize = FVector2D(70.0f, 200.0f);

	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, Units = "Centimeters"))
	float DripReach = 12000.0f;

	UPROPERTY(EditAnywhere, Category="Blood")
	TArray<TObjectPtr<USoundBase>> HitSounds;

	/** One spray and one sound per shot, not per pellet */
	uint64 LastBleedFrame = 0;

	/** Burns and freezes; frozen, it hangs still */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCreatureEffects> Effects;

	virtual void BeginPlay() override;

	virtual bool IsHeldStill() const override;

public:

	AHangedBody();

	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	void Bleed(const FHitResult& Hit, const FVector& ShotDirection);
};

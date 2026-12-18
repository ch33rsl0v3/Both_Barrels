// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CrucifiedGiant.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class UStaticMesh;
class USoundBase;
class UStaticMeshComponent;

/**
 *  The giant chained to the cross in the middle of the arena. Pure set dressing:
 *  shots into the body make it bleed (spray, wounds on the body, drips below), shots into the hanging chains swing them.
 */
UCLASS(abstract)
class ACrucifiedGiant : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	/** Bleeds when shot (tagged Flesh, so the shotgun leaves no holes or sparks on it) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Cross;

	/** Burns and freezes like the skulls */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UCreatureEffects> Effects;

	/** The chains wrapped round wrists, chest and ankles: fixed */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ChainWraps;

protected:

	/** Blood splat decals, one picked at random */
	UPROPERTY(EditAnywhere, Category="Blood")
	TArray<TObjectPtr<UMaterialInterface>> BloodDecals;

	/** Spray from the wound, once per shot */
	UPROPERTY(EditAnywhere, Category="Blood")
	TObjectPtr<UNiagaraSystem> HitSpray;

	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0))
	float SpraySize = 3.0f;

	/** Wound on the body where a pellet went in */
	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D WoundSize = FVector2D(40.0f, 110.0f);

	/** Chance a pellet leaves a wound */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, ClampMax = 1))
	float WoundChance = 0.5f;

	/** Chance a pellet's blood runs down to whatever is below (the cross, the floor) */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, ClampMax = 1))
	float DripChance = 0.35f;

	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D DripSize = FVector2D(90.0f, 260.0f);

	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, Units = "Centimeters"))
	float DripReach = 6000.0f;

	UPROPERTY(EditAnywhere, Category="Blood")
	TArray<TObjectPtr<USoundBase>> HitSounds;

	/** One chain link, centred, long side along Z */
	UPROPERTY(EditAnywhere, Category="Chains")
	TObjectPtr<UStaticMesh> ChainLinkMesh;

	/** Where each loose chain hangs from, in the actor's space (before its scale) */
	UPROPERTY(EditAnywhere, Category="Chains", meta = (MakeEditWidget))
	TArray<FVector> ChainAnchors;

	UPROPERTY(EditAnywhere, Category="Chains", meta = (ClampMin = 2))
	int32 LinksPerChain = 12;

	/** Distance between link centres, in the actor's space (before its scale) */
	UPROPERTY(EditAnywhere, Category="Chains", meta = (ClampMin = 0.1))
	float LinkStep = 7.9f;

	/** How far a link can swing against the one above it */
	UPROPERTY(EditAnywhere, Category="Chains", meta = (ClampMin = 0, ClampMax = 180, Units = "Degrees"))
	float ChainSwingLimit = 70.0f;

	/** Every link of every chain; the first link of each chain stays fixed */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> ChainLinks;

	/** Speed a pellet gives the chain link it hits */
	UPROPERTY(EditAnywhere, Category="Chains", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float ChainShotPush = 350.0f;

	/** One spray and one sound per shot, not per pellet */
	uint64 LastBleedFrame = 0;

public:

	ACrucifiedGiant();

	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	/** Lays the loose chains out link by link, so they show in the editor too */
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Joins the links with physics constraints and lets them hang */
	virtual void BeginPlay() override;

	void Bleed(const FHitResult& Hit, const FVector& ShotDirection);

	UMaterialInterface* PickSplat() const;
};

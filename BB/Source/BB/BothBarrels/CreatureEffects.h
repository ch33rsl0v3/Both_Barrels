// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CreatureEffects.generated.h"

class UBlastBalls;
class UMaterialInterface;
class UPrimitiveComponent;
class USoundBase;

/**
 *  Fire and ice for anything that isn't a skull: the widow, the hanged bodies, the giant.
 *  Burning: flames run over its parts and it takes damage twice a second. Frozen: its parts turn to ice (the style
 *  filter paints stencil 8 icy) and the owner asks IsFrozen() to stop moving. Ice puts fire out, a frozen thing won't burn.
 *  It also makes its owner a stop for chain lightning.
 */
UCLASS(ClassGroup=(BB), meta=(BlueprintSpawnableComponent))
class BB_API UCreatureEffects : public UActorComponent
{
	GENERATED_BODY()

public:

	/** Fire balls' look, the same as the skulls' flames */
	UPROPERTY(EditAnywhere, Category="Effects|Fire")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	/** Size of one flame, as a share of the burning part's size, clamped to the range below */
	UPROPERTY(EditAnywhere, Category="Effects|Fire", meta = (Units = "cm"))
	FVector2D FlameSize = FVector2D(14.0f, 60.0f);

	/** A new flame this often while it burns */
	UPROPERTY(EditAnywhere, Category="Effects|Fire", meta = (ClampMin = 0.005, Units = "s"))
	float FlameEvery = 0.03f;

	/** Burn damage is scaled by this (a boss can burn slower than a skull) */
	UPROPERTY(EditAnywhere, Category="Effects|Fire", meta = (ClampMin = 0))
	float BurnScale = 1.0f;

	UPROPERTY(EditAnywhere, Category="Effects|Fire")
	TObjectPtr<USoundBase> IgniteSound;

	/** Can it be frozen at all */
	UPROPERTY(EditAnywhere, Category="Effects|Ice")
	bool bFreezes = true;

	/** Freeze time is scaled by this */
	UPROPERTY(EditAnywhere, Category="Effects|Ice", meta = (ClampMin = 0))
	float FreezeScale = 1.0f;

	/** After a thaw it can't be frozen again for this long, so frost shells can't keep a boss on ice the whole fight */
	UPROPERTY(EditAnywhere, Category="Effects|Ice", meta = (ClampMin = 0, Units = "s"))
	float ThawImmunity = 0.0f;

	/** The style filter paints this stencil as ice */
	UPROPERTY(EditAnywhere, Category="Effects|Ice")
	int32 IceStencil = 8;

	UPROPERTY(EditAnywhere, Category="Effects|Ice")
	TObjectPtr<USoundBase> FreezeSound;

	UPROPERTY(EditAnywhere, Category="Effects|Ice")
	TObjectPtr<USoundBase> ThawSound;

	/** Chain lightning picks enemies first; things that aren't (bodies, the giant) only when no enemy is in reach */
	UPROPERTY(EditAnywhere, Category="Effects|Lightning")
	bool bEnemy = false;

	UCreatureEffects();

	/** Sets it on fire: DamagePerSecond for Duration seconds. A new fire only makes the old one longer or hotter */
	void Ignite(float DamagePerSecond, float Duration, AController* By);

	/** Freezes it for Duration seconds (times FreezeScale), putting any fire out */
	void Freeze(float Duration);

	bool IsFrozen() const { return FreezeLeft > 0.0f; }

	bool IsBurning() const { return BurnLeft > 0.0f; }

	/** The owner says if it can be hit by effects right now (a dead or hidden boss can't) */
	bool IsReachable() const { return bReachable; }

	void SetReachable(bool bInReachable);

	/** The meshes that burn and freeze, the first one the core a bolt lands on. Without this: all its visible meshes */
	void SetParts(const TArray<UPrimitiveComponent*>& InParts);

	/** Where a lightning bolt lands on it */
	FVector GetStrikePoint() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The owner's visible meshes: where flames go and what turns to ice */
	void GatherParts();

	void SetFrozenLook(bool bFrozen);

	UPROPERTY(Transient)
	TObjectPtr<UBlastBalls> Flames;

	TArray<TWeakObjectPtr<UPrimitiveComponent>> Parts;

	/** Parts were given by the owner, don't gather them */
	bool bOwnParts = false;

	/** Each part's custom depth before it froze, to give back on thaw */
	struct FPartLook
	{
		TWeakObjectPtr<UPrimitiveComponent> Part;
		bool bRenderCustomDepth = false;
		int32 Stencil = 0;
	};

	TArray<FPartLook> SavedLooks;

	float BurnLeft = 0.0f;
	float BurnDamage = 0.0f;
	float BurnClock = 0.0f;
	float FlameClock = 0.0f;
	TWeakObjectPtr<AController> BurnedBy;

	float FreezeLeft = 0.0f;
	float ImmuneUntil = -1.0f;

	bool bReachable = true;
};

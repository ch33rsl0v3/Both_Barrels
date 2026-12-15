// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "ShooterWeapon.h"
#include "DoubleBarrelShotgun.generated.h"

class UMaterialInterface;
class UNiagaraSystem;

/**
 *  Double barrel shotgun: two shells, hitscan pellets.
 *  It doesn't move the player itself. After a shot it calls AddWeaponRecoil on the owner
 *  (the weapon holder interface from the template) and the owner decides how to fly.
 */
UCLASS(abstract)
class BB_API ADoubleBarrelShotgun : public AShooterWeapon
{
	GENERATED_BODY()

protected:

	/** Pellets in one shell */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun", meta = (ClampMin = 1, ClampMax = 64))
	int32 PelletsPerBarrel = 10;

	/** Half angle of the pellet cone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun", meta = (ClampMin = 0, ClampMax = 45, Units = "Degrees"))
	float SpreadAngle = 6.0f;

	/** Barrel length upgrade. 1 = stock, 1.5 = half again as long. Longer barrel = tighter spread */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0.5, ClampMax = 3))
	float BarrelLength = 1.0f;

	/** Most barrels the gun can grow to. Models exist for 2..6 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 1, ClampMax = 6))
	int32 MaxBarrels = 6;

	/** How far a pellet flies */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun", meta = (ClampMin = 100, Units = "cm"))
	float Range = 6000.0f;

	/** Recoil speed one barrel gives the player. Two barrels = twice as much */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Recoil", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float RecoilPerBarrel = 950.0f;

	/** Damage of one pellet */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Hit", meta = (ClampMin = 0))
	float DamagePerPellet = 10.0f;

	/** Speed one pellet adds to a hit character, so enemies fly off the arena */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Hit", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float KnockbackPerPellet = 120.0f;

	/** Extra upward speed for a hit character, otherwise ground friction eats the knockback */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Hit", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float KnockbackLift = 300.0f;

	/** Impulse of one pellet on physics objects. Heavy objects move less */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Hit", meta = (ClampMin = 0))
	float PhysicsImpulsePerPellet = 8000.0f;

	/** Decal left where a pellet hits. When its time is up it shrinks away from the edge */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Impact")
	TObjectPtr<UMaterialInterface> BulletHoleMaterial;

	/** Smallest and largest hole, random in between */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Impact", meta = (Units = "cm"))
	FVector2D BulletHoleSize = FVector2D(3.5, 6.0);

	/** How long a hole stays before it starts to go */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Impact", meta = (ClampMin = 0, Units = "Seconds"))
	float BulletHoleLife = 6.0f;

	/** How long a hole takes to go */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Impact", meta = (ClampMin = 0.1, Units = "Seconds"))
	float BulletHoleFade = 2.0f;

	/** Sparks where a pellet hits. The effect's X points out of the surface */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Impact")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	/** Most spark effects one shot makes, so six barrels don't spawn sixty */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Impact", meta = (ClampMin = 0))
	int32 MaxImpactEffects = 12;

	/** Draw every pellet for a second */
	UPROPERTY(EditAnywhere, Category="Shotgun|Debug")
	bool bDrawPellets = false;

public:

	ADoubleBarrelShotgun();

	/** Fires up to Barrels shells at once. Returns how many really fired: 0 when empty or too soon */
	UFUNCTION(BlueprintCallable, Category="Shotgun")
	int32 FireBarrels(int32 Barrels);

	/** Puts shells back, never more than fit. Returns how many were added */
	UFUNCTION(BlueprintCallable, Category="Shotgun")
	int32 AddShells(int32 Count);

	/** Upgrade: how many barrels (= shells) the gun has. Refills all of them */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetBarrelCount(int32 Count);

	/** Upgrade: longer barrels, tighter spread */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetBarrelLength(float Length);

	/** How many barrels the gun has now */
	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	int32 GetBarrelCount() const { return MagazineSize; }

	/** True when both barrels are loaded */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	bool IsFull() const { return CurrentBullets >= MagazineSize; }

	/**
	 *  The viewmodel is drawn squeezed towards the camera (first person scale and FOV).
	 *  Takes a point on the viewmodel and returns where it really shows up in the world,
	 *  so world effects (shells, tracers) start exactly where the player sees the gun.
	 */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	FVector GetDrawnLocation(const FVector& WorldLocation) const;

	/** How much smaller the viewmodel is drawn than its real size */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	float GetDrawnScale() const;

protected:

	/** Hole and sparks where one pellet hit. bWithEffect = false leaves only the hole */
	void SpawnImpact(const FHitResult& Hit, bool bWithEffect);

	/** Template fire path (left mouse through FireAction). One click = one barrel */
	virtual void Fire() override;

	/** Hook for sound, muzzle flash and camera kick. Hits has every pellet that hit something, PelletEnds has where every pellet stopped */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Shot Fired"))
	void BP_OnShotFired(int32 Barrels, const TArray<FHitResult>& Hits, const TArray<FVector>& PelletEnds);

	/** Hook for the reload animation: Count spent shells out, Count fresh ones in */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Shells Loaded"))
	void BP_OnShellsLoaded(int32 Count);

	/** Hook for the upgrade visuals: barrel count or length changed */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Upgrades Changed"))
	void BP_OnUpgradesChanged();

	/** Hook for the empty click */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Dry Fire"))
	void BP_OnDryFire();
};

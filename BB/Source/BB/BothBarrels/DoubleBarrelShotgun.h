// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "ShooterWeapon.h"
#include "DoubleBarrelShotgun.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class UPelletTracers;
class ULightningBolts;
class UBlastBalls;
class USoundBase;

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

	/** Seconds from the start of a reload until every barrel is loaded. The same anywhere: ground, air, next to a wall */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0.1, ClampMax = 5, Units = "Seconds"))
	float ReloadTime = 0.9f;

	/** Paint jobs the gun can wear, the first one is the stock look */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Skins")
	TArray<TObjectPtr<UMaterialInterface>> Skins;

	/** Which of the Skins is on */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Skins", meta = (ClampMin = 0))
	int32 SkinIndex = 0;

	/** Pause after the last shell before the gun reloads by itself, so the kick has time to play */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun", meta = (ClampMin = 0, Units = "Seconds"))
	float AutoReloadDelay = 0.15f;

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

	/** Ricochet: a pellet that hits a wall bounces off it this many times. 0 = it stops in the wall */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0, ClampMax = 4))
	int32 Ricochets = 0;

	/** Each bounce keeps this share of the pellet's damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0, ClampMax = 1))
	float RicochetDamage = 0.75f;

	/** A bounced pellet can come back at you: each one that does pushes you along its way */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float RicochetSelfPush = 180.0f;

	/** Explosive shot: every pellet bursts where it lands, this big. 0 = no bursts */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "cm"))
	float BlastRadius = 0.0f;

	/** Damage of one pellet's burst in its middle, less toward the edge */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0))
	float BlastDamage = 6.0f;

	/** Bursts close to you throw you away from them, this hard at point blank */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float BlastSelfPush = 900.0f;

	/** How far bursts reach you, in blast radii: you feel them further than the enemies do */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 1))
	float BlastSelfReach = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades")
	TObjectPtr<UNiagaraSystem> BlastEffect;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades")
	TObjectPtr<USoundBase> BlastSound;

	/** Dragon's breath: a skull the shot hits burns, this much damage a second. 0 = no fire */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0))
	float BurnDamage = 0.0f;

	/** How long a skull burns */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "s"))
	float BurnTime = 3.0f;

	/** Frost shells: the chance a skull the shot hits freezes. 0 = no ice */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0, ClampMax = 1))
	float FreezeChance = 0.0f;

	/** How long it stays in the ice */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "s"))
	float FreezeTime = 2.5f;

	/** Every pellet that lands pops a fireball this big, as a share of the blast radius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0))
	float BlastBallSize = 0.45f;

	/** The fireballs' material: bright core, darker rim, the style filter does the colours */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades")
	TObjectPtr<UMaterialInterface> BlastBallMaterial;

	/** What is left after a burst: a puff of smoke */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades")
	TSubclassOf<AActor> BlastSmokeClass;

	/** The fireballs themselves */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades")
	TObjectPtr<UBlastBalls> BlastBalls;

	/** Every pellet's flight drawn as a streak from the muzzle */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shotgun|Tracers")
	TObjectPtr<UPelletTracers> Tracers;

	/** The streaks start at this component of the gun blueprint, where the player sees the muzzle */
	UPROPERTY(EditAnywhere, Category="Shotgun|Tracers")
	FName MuzzleComponentName = TEXT("MuzzleFlash");

	/** Chain lightning: every skull the shot hits sends a bolt on to the nearest skull, and that one on to the next, this many jumps. 0 = no lightning */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades", meta = (ClampMin = 0))
	int32 ChainJumps = 0;

	/** Damage of one bolt */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0))
	float ChainDamage = 12.0f;

	/** How far a bolt can jump */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "cm"))
	float ChainRange = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades")
	TObjectPtr<USoundBase> ChainSound;

	/** The bolts themselves */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Shotgun|Upgrades")
	TObjectPtr<ULightningBolts> Bolts;

	/** Bursts of one shot closer than this to each other become one bigger burst: fewer effects, same damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shotgun|Upgrades", meta = (ClampMin = 0, Units = "cm"))
	float BlastMergeDistance = 120.0f;

	/** Draw every pellet for a second */
	UPROPERTY(EditAnywhere, Category="Shotgun|Debug")
	bool bDrawPellets = false;

	/** Runs the auto reload delay, then the reload itself */
	FTimerHandle ReloadTimer;

	/** True from the start of a reload until the shells are in */
	bool bReloading = false;

public:

	ADoubleBarrelShotgun();

	/** Fires up to Barrels shells at once. Returns how many really fired: 0 when empty or too soon */
	UFUNCTION(BlueprintCallable, Category="Shotgun")
	int32 FireBarrels(int32 Barrels);

	/** Starts reloading the empty barrels. Does nothing when the gun is full or already reloading */
	UFUNCTION(BlueprintCallable, Category="Shotgun")
	void StartReload();

	/** True while the barrels are open and the shells aren't in yet */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	bool IsReloading() const { return bReloading; }

	/** How far the reload is, 0 to 1. 0 when not reloading */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	float GetReloadProgress() const;

	/** How many barrels are loaded right now */
	UFUNCTION(BlueprintPure, Category="Shotgun")
	int32 GetShellCount() const { return CurrentBullets; }

	/** Puts on one of the Skins */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Skins")
	void SetSkin(int32 Index);

	/** The skin material to wear, or nothing when no skins are set */
	UFUNCTION(BlueprintPure, Category="Shotgun|Skins")
	UMaterialInterface* GetSkin() const { return Skins.IsValidIndex(SkinIndex) ? Skins[SkinIndex].Get() : nullptr; }

	/** Upgrade: how long a reload takes */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetReloadTime(float Seconds);

	/** Upgrade: how many barrels (= shells) the gun has. Refills all of them */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetBarrelCount(int32 Count);

	/** Upgrade: longer barrels, tighter spread */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetBarrelLength(float Length);

	/** How many barrels the gun has now */
	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	int32 GetBarrelCount() const { return MagazineSize; }

	/** Puts Count shells in right away, a reward. A reload that fills the gun this way is no longer needed */
	UFUNCTION(BlueprintCallable, Category="Shotgun")
	void AddShells(int32 Count);

	/** Upgrade: pellets in one shell */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetPelletsPerBarrel(int32 Count);

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	int32 GetPelletsPerBarrel() const { return PelletsPerBarrel; }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	float GetBarrelLength() const { return BarrelLength; }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	float GetReloadTime() const { return ReloadTime; }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	int32 GetMaxBarrels() const { return MaxBarrels; }

	/** Ricochet upgrade: how many times a pellet bounces off walls */
	void SetRicochets(int32 Count) { Ricochets = FMath::Clamp(Count, 0, 4); }

	/** Chain lightning: how many jumps a bolt makes from each skull the shot hits */
	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetChainJumps(int32 Count) { ChainJumps = FMath::Max(Count, 0); }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	int32 GetChainJumps() const { return ChainJumps; }

	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetBurnDamage(float Damage) { BurnDamage = FMath::Max(Damage, 0.0f); }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	float GetBurnDamage() const { return BurnDamage; }

	UFUNCTION(BlueprintCallable, Category="Shotgun|Upgrades")
	void SetFreeze(float Chance, float Seconds) { FreezeChance = FMath::Clamp(Chance, 0.0f, 1.0f); FreezeTime = FMath::Max(Seconds, 0.0f); }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	float GetFreezeChance() const { return FreezeChance; }

	UFUNCTION(BlueprintPure, Category="Shotgun|Upgrades")
	float GetFreezeTime() const { return FreezeTime; }

	UFUNCTION(BlueprintCallable, Category="Shotgun")
	void SetDamagePerPellet(float Damage) { DamagePerPellet = FMath::Max(Damage, 0.0f); }

	UFUNCTION(BlueprintPure, Category="Shotgun")
	float GetDamagePerPellet() const { return DamagePerPellet; }

	UFUNCTION(BlueprintCallable, Category="Shotgun")
	void SetSpreadAngle(float Degrees) { SpreadAngle = FMath::Clamp(Degrees, 0.0f, 45.0f); }

	UFUNCTION(BlueprintPure, Category="Shotgun")
	float GetSpreadAngle() const { return SpreadAngle; }

	UFUNCTION(BlueprintCallable, Category="Shotgun")
	void SetRange(float Distance) { Range = FMath::Max(Distance, 100.0f); }

	UFUNCTION(BlueprintPure, Category="Shotgun")
	float GetRange() const { return Range; }

	int32 GetRicochets() const { return Ricochets; }

	/** Explosive shot upgrade: size of the burst where each pellet lands, 0 turns it off */
	void SetBlastRadius(float Radius) { BlastRadius = FMath::Max(Radius, 0.0f); }

	float GetBlastRadius() const { return BlastRadius; }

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

	virtual void BeginPlay() override;

	/** Gets every skin's textures ready now, so switching skins never shows a grey gun for a moment */
	void WarmUpSkins();

	/** Hole and sparks where one pellet hit. bWithEffect = false leaves only the hole */
	void SpawnImpact(const FHitResult& Hit, bool bWithEffect);

	/** Where the tracers start: the muzzle as the player sees it, or the eye if the gun has no muzzle */
	FVector GetMuzzleLocation(const FVector& Fallback) const;

	/** Explosive shot: bursts at the points where the pellets landed, close ones merged. Returns the push they give the shooter */
	FVector Blast(const TArray<FVector>& Points, AController* Controller);

	/** Chain lightning: from every skull in Struck a bolt jumps on to the nearest unhurt skull, ChainJumps times */
	void ChainLightning(TArray<AActor*> Struck, AController* Controller);

	/** Template fire path (left mouse through FireAction). One click = one barrel */
	virtual void Fire() override;

	/** Hook for sound, muzzle flash and camera kick. Hits has every pellet that hit something, PelletEnds has where every pellet stopped */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Shot Fired"))
	void BP_OnShotFired(int32 Barrels, const TArray<FHitResult>& Hits, const TArray<FVector>& PelletEnds);

	/** Called when the reload time is over: fills every barrel */
	void FinishReload();

	/** Hook for the reload animation. It has to fit into Duration seconds */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Reload Started"))
	void BP_OnReloadStarted(float Duration);

	/** Hook for the gun visuals: barrel count, length or skin changed */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Upgrades Changed"))
	void BP_OnUpgradesChanged();

	/** Hook for the empty click */
	UFUNCTION(BlueprintImplementableEvent, Category="Shotgun", meta = (DisplayName = "On Dry Fire"))
	void BP_OnDryFire();
};

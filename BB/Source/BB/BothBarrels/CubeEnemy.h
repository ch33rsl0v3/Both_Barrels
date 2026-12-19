// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "CubeEnemy.generated.h"

class ACubeChunk;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class UBlastBalls;
class ATowerZone;
class ABloodClot;

/** How an enemy hurts the player */
UENUM()
enum class ESkullAttack : uint8
{
	/** Only flies around */
	None,
	/** Winds up, then rams straight at you */
	Ram,
	/** Winds up with its jaw wide, then spits a clot of blood */
	Spit
};

/** Where an attack is */
enum class EAttackPhase : uint8
{
	Cruise,
	WindUp,
	Strike,
	Recover
};

/**
 *  Test enemy: a flying cube. It flits around the player at random, bleeds where pellets hit
 *  (blood lands on the surfaces behind it) and bursts into bloody chunks when it dies.
 */
UCLASS(abstract)
class BB_API ACubeEnemy : public APawn
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Body;

	/** Optional lower jaw on a hinge: give it a mesh whose origin is the hinge, and place it there */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Jaw;

	/** Optional wings: give them a mesh whose origin is the shoulder, the span along +Y. The left one is the right mirrored */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> WingRight;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> WingLeft;

	/** Flames running over it while it burns */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBlastBalls> Flames;

	/** The ice block it sits in while frozen */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> IceBlock;

protected:

	/** Edge of the cube */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cube", meta = (ClampMin = 10, Units = "cm"))
	float Size = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Cube", meta = (ClampMin = 1))
	float MaxHealth = 60.0f;

	/** Blood (experience) the player gets for this kill */
	UPROPERTY(EditAnywhere, Category="Health", meta = (ClampMin = 0))
	float BloodValue = 1.0f;

	/** Custom stencil: the style filter paints these pixels in the palette's enemy colour */
	UPROPERTY(EditAnywhere, Category="Cube")
	int32 EnemyStencil = 2;

	/** Cruise speed */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float FlySpeed = 520.0f;

	/** How quickly the wandering direction changes. Higher = more nervous */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float WanderRate = 0.45f;

	/** How fast it turns toward where it wants to go */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float Steering = 2.5f;

	/** Sudden jerks to a random side, like a fly */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float DartSpeed = 1300.0f;

	/** Time between jerks, min and max */
	UPROPERTY(EditAnywhere, Category="Flight")
	FVector2D DartInterval = FVector2D(0.7f, 2.2f);

	/** It keeps between these distances from the player */
	UPROPERTY(EditAnywhere, Category="Flight")
	FVector2D PlayerDistance = FVector2D(500.0f, 1800.0f);

	/** Preferred height above the player, min and max */
	UPROPERTY(EditAnywhere, Category="Flight")
	FVector2D HeightAbovePlayer = FVector2D(-100.0f, 500.0f);

	/** After the player leaves its floor it gives up this soon and flies back home */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0, Units = "Seconds"))
	float GiveUpDelay = 1.5f;

	/** Flying home it goes this much faster than usual */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0))
	float HomeSpeedScale = 1.4f;

	/** It pulls up if the ground is closer than this */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0, Units = "cm"))
	float MinGroundClearance = 150.0f;

	/** Turn to look at the player (a skull) instead of tumbling (a cube) */
	UPROPERTY(EditAnywhere, Category="Flight")
	bool bFacePlayer = false;

	/** How fast it turns back to the player after a hit knocks it around */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0, EditCondition = "bFacePlayer"))
	float TurnSpeed = 5.0f;

	/** Restless head wobble while it stares, degrees */
	UPROPERTY(EditAnywhere, Category="Flight", meta = (ClampMin = 0, EditCondition = "bFacePlayer"))
	float FaceWobble = 14.0f;

	/** How far the jaw drops when it chatters, degrees */
	UPROPERTY(EditAnywhere, Category="Jaw", meta = (ClampMin = 0))
	float JawOpenAngle = 28.0f;

	/** Chatters per second */
	UPROPERTY(EditAnywhere, Category="Jaw", meta = (ClampMin = 0))
	float JawChatterRate = 7.0f;

	/** The wing mesh; empty = no wings */
	UPROPERTY(EditAnywhere, Category="Wings")
	TObjectPtr<UStaticMesh> WingMesh;

	/** Where the right shoulder is on the body; the left one is mirrored */
	UPROPERTY(EditAnywhere, Category="Wings", meta = (MakeEditWidget))
	FVector WingShoulder = FVector(-10.0f, 30.0f, 10.0f);

	/** Wing size against the body */
	UPROPERTY(EditAnywhere, Category="Wings", meta = (ClampMin = 0.05))
	float WingScale = 1.0f;

	/** Wingbeats per second while it cruises; darting beats faster */
	UPROPERTY(EditAnywhere, Category="Wings", meta = (ClampMin = 0))
	float WingFlapRate = 4.0f;

	/** How far a wing swings up and down from the middle, degrees */
	UPROPERTY(EditAnywhere, Category="Wings", meta = (ClampMin = 0, ClampMax = 89))
	float WingFlapAngle = 38.0f;

	/** Middle of the beat: above zero the wings ride up in a V, degrees */
	UPROPERTY(EditAnywhere, Category="Wings", meta = (ClampMin = -60, ClampMax = 60))
	float WingDihedral = 12.0f;

	/** Swept back from straight out to the side, degrees */
	UPROPERTY(EditAnywhere, Category="Wings", meta = (ClampMin = -60, ClampMax = 60))
	float WingSweep = 15.0f;

	/** Push from one pellet */
	UPROPERTY(EditAnywhere, Category="Hit", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float KnockPerPellet = 90.0f;

	/** Splat materials, one is picked at random each time */
	UPROPERTY(EditAnywhere, Category="Blood")
	TArray<TObjectPtr<UMaterialInterface>> BloodDecals;

	/** Chance that a pellet throws blood onto a surface behind the cube */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, ClampMax = 1))
	float HitSplatChance = 0.6f;

	/** How far blood flies behind the cube on a hit */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, Units = "cm"))
	float HitSplatReach = 600.0f;

	/** Splat size on a hit, min and max diameter */
	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D HitSplatSize = FVector2D(35.0f, 85.0f);

	/** Splat size on the cube itself where a pellet went in */
	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D WoundSize = FVector2D(14.0f, 30.0f);

	/** Spray out of the wound, X = shot direction */
	UPROPERTY(EditAnywhere, Category="Blood")
	TObjectPtr<UNiagaraSystem> HitSpray;

	/** Burst on death, X = shot direction */
	UPROPERTY(EditAnywhere, Category="Blood")
	TObjectPtr<UNiagaraSystem> DeathBurst;

	/** Splats thrown around on death */
	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0))
	int32 DeathSplats = 18;

	UPROPERTY(EditAnywhere, Category="Blood", meta = (ClampMin = 0, Units = "cm"))
	float DeathSplatReach = 900.0f;

	UPROPERTY(EditAnywhere, Category="Blood")
	FVector2D DeathSplatSize = FVector2D(60.0f, 170.0f);

	/** Chunks per edge: 3 = 27 pieces */
	UPROPERTY(EditAnywhere, Category="Gibs", meta = (ClampMin = 1, ClampMax = 5))
	int32 ChunksPerSide = 3;

	/** Speed of chunks flying out from the middle */
	UPROPERTY(EditAnywhere, Category="Gibs", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float ChunkBurstSpeed = 650.0f;

	/** Extra speed of chunks along the killing shot */
	UPROPERTY(EditAnywhere, Category="Gibs", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float ChunkShotPush = 900.0f;

	UPROPERTY(EditAnywhere, Category="Gibs")
	TSubclassOf<ACubeChunk> ChunkClass;

	/** Ready-made shards. If set, death throws these instead of cutting the body into a grid of cubes.
	 *  Each shard's origin must be the body's origin, so it starts exactly where it was */
	UPROPERTY(EditAnywhere, Category="Gibs")
	TArray<TObjectPtr<UStaticMesh>> GibPieces;

	/** Material for the cut faces of shards (their second slot) */
	UPROPERTY(EditAnywhere, Category="Gibs")
	TObjectPtr<UMaterialInterface> GibCutMaterial;

	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> HitSounds;

	UPROPERTY(EditAnywhere, Category="Sound")
	TObjectPtr<USoundBase> DeathSound;

	/** Wet landing of a chunk */
	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TObjectPtr<USoundBase>> ChunkSounds;

	/** The world freezes for a moment on a kill */
	/** Fire and ice: the flames' material (the style filter colours it by stencil) */
	UPROPERTY(EditAnywhere, Category="Status")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	/** The ice block's material */
	UPROPERTY(EditAnywhere, Category="Status")
	TObjectPtr<UMaterialInterface> IceMaterial;

	UPROPERTY(EditAnywhere, Category="Status")
	TObjectPtr<USoundBase> IgniteSound;

	UPROPERTY(EditAnywhere, Category="Status")
	TObjectPtr<USoundBase> FreezeSound;

	UPROPERTY(EditAnywhere, Category="Status")
	TObjectPtr<USoundBase> ThawSound;

	/** A frozen skull can't fly: it drops this fast */
	UPROPERTY(EditAnywhere, Category="Status", meta = (ClampMin = 0, Units = "CentimetersPerSecondSquared"))
	float FrozenGravity = 1800.0f;

	/** The style filter paints pixels with this stencil as ice */
	UPROPERTY(EditAnywhere, Category="Status")
	int32 IceStencil = 8;

	/** How it hurts the player */
	UPROPERTY(EditAnywhere, Category="Attack")
	ESkullAttack Attack = ESkullAttack::None;

	/** Seconds between its attacks, min and max. The first one comes this long after it appears */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (EditCondition = "Attack != ESkullAttack::None"))
	FVector2D AttackInterval = FVector2D(4.0f, 8.0f);

	/** It only attacks a player this close, and only one it can see */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = 0, Units = "cm", EditCondition = "Attack != ESkullAttack::None"))
	float AttackRange = 2200.0f;

	/** It only starts an attack inside the player's view: the cosine of the angle from the look direction (0.5 = 60 degrees) */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = -1, ClampMax = 1, EditCondition = "Attack != ESkullAttack::None"))
	float AttackViewCone = 0.5f;

	/** The warning before the strike: it trembles, swells and screams. Long enough to get out of the way */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = 0.05, Units = "Seconds", EditCondition = "Attack != ESkullAttack::None"))
	float WindUpTime = 0.6f;

	/** It grows this much while winding up */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = 0, EditCondition = "Attack != ESkullAttack::None"))
	float WindUpSwell = 0.25f;

	/** While winding up it blinks in this stencil: 3 = blood red */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (EditCondition = "Attack != ESkullAttack::None"))
	int32 WarnStencil = 3;

	/** After a strike it keeps away this long before the next one can start */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = 0, Units = "Seconds", EditCondition = "Attack != ESkullAttack::None"))
	float RecoverTime = 0.8f;

	UPROPERTY(EditAnywhere, Category="Attack", meta = (EditCondition = "Attack != ESkullAttack::None"))
	TObjectPtr<USoundBase> WindUpSound;

	UPROPERTY(EditAnywhere, Category="Attack", meta = (EditCondition = "Attack != ESkullAttack::None"))
	TObjectPtr<USoundBase> StrikeSound;

	/** Ram: speed of the charge */
	UPROPERTY(EditAnywhere, Category="Attack|Ram", meta = (ClampMin = 0, Units = "CentimetersPerSecond", EditCondition = "Attack == ESkullAttack::Ram"))
	float RamSpeed = 2600.0f;

	/** Ram: the charge gives up after this long */
	UPROPERTY(EditAnywhere, Category="Attack|Ram", meta = (ClampMin = 0.05, Units = "Seconds", EditCondition = "Attack == ESkullAttack::Ram"))
	float RamTime = 0.9f;

	/** Ram: aims where the player will be this many seconds later. 0 = where the player is */
	UPROPERTY(EditAnywhere, Category="Attack|Ram", meta = (ClampMin = 0, Units = "Seconds", EditCondition = "Attack == ESkullAttack::Ram"))
	float RamLead = 0.15f;

	/** Ram: winding up it drifts back from the player, like pulling back a fist */
	UPROPERTY(EditAnywhere, Category="Attack|Ram", meta = (ClampMin = 0, Units = "CentimetersPerSecond", EditCondition = "Attack == ESkullAttack::Ram"))
	float RamPullBack = 250.0f;

	/** Spit: what it spits */
	UPROPERTY(EditAnywhere, Category="Attack|Spit", meta = (EditCondition = "Attack == ESkullAttack::Spit"))
	TSubclassOf<ABloodClot> ClotClass;

	/** Spit: clot speed */
	UPROPERTY(EditAnywhere, Category="Attack|Spit", meta = (ClampMin = 0, Units = "CentimetersPerSecond", EditCondition = "Attack == ESkullAttack::Spit"))
	float SpitSpeed = 1400.0f;

	/** Spit: aims where the player will be this many seconds later */
	UPROPERTY(EditAnywhere, Category="Attack|Spit", meta = (ClampMin = 0, Units = "Seconds", EditCondition = "Attack == ESkullAttack::Spit"))
	float SpitLead = 0.25f;

	UPROPERTY(EditAnywhere, Category="Feel", meta = (ClampMin = 0, Units = "Seconds"))
	float HitStopTime = 0.07f;

	/** Game speed during the freeze */
	UPROPERTY(EditAnywhere, Category="Feel", meta = (ClampMin = 0.001, ClampMax = 1))
	float HitStopSpeed = 0.03f;

	float Health = 0.0f;

	bool bDead = false;

	FVector Velocity = FVector::ZeroVector;

	FRotator Spin = FRotator::ZeroRotator;

	FRotator BaseSpin = FRotator::ZeroRotator;

	/** Offsets into the noise, so cubes don't fly in sync */
	FVector NoiseSeed = FVector::ZeroVector;

	float PreferredHeight = 0.0f;

	float NextDartTime = 0.0f;

	float SpawnTime = 0.0f;

	/** White flash on a hit, 1 = full */
	float Flash = 0.0f;

	/** Where the wings are in their beat, in beats */
	float WingPhase = 0.0f;

	/** Jaw thrown wide open by a hit, 1 = full, fades */
	float Scream = 0.0f;

	/** Frame of the last spray and sound, so a shotgun blast makes one, not ten */
	uint64 LastHitFrame = 0;

	/** Burning: seconds left, damage a second, who lit it, and the clocks for damage and new flames */
	float BurnLeft = 0.0f;
	float BurnDamage = 0.0f;
	float BurnClock = 0.0f;
	float FlameClock = 0.0f;
	TWeakObjectPtr<AController> BurnedBy;

	/** Frozen: seconds left */
	float FreezeLeft = 0.0f;

	/** The floor that sent it, and where it came in: it only hunts the player there */
	TWeakObjectPtr<ATowerZone> HomeZone;
	FVector HomePoint = FVector::ZeroVector;

	/** How long the player has been off its floor */
	float PlayerAwayTime = 0.0f;

	/** Upward push away from the ground under it, looked up every few frames */
	float GroundLift = 0.0f;

	EAttackPhase Phase = EAttackPhase::Cruise;
	float PhaseTime = 0.0f;
	float NextAttackTime = 0.0f;

	/** Holds one of the few attacker places in the blood subsystem */
	bool bHoldsAttackSlot = false;

	/** The charge's direction, fixed when the wind-up ends */
	FVector StrikeDirection = FVector::ForwardVector;

public:

	ACubeEnemy();

	virtual void Tick(float DeltaSeconds) override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category="Cube")
	bool IsDead() const { return bDead; }

	/** Sets it on fire: DamagePerSecond for Duration seconds. A new fire only makes the old one longer or hotter. Ice won't burn */
	void Ignite(float DamagePerSecond, float Duration, AController* By);

	/** Freezes it into an ice block for Duration seconds: it stops flying and falls. Puts out a fire */
	void Freeze(float Duration);

	bool IsFrozen() const { return FreezeLeft > 0.0f; }

	bool IsBurning() const { return BurnLeft > 0.0f; }

	/** Ties it to the floor that sent it: when the player leaves that floor it gives up and goes back */
	void SetHome(ATowerZone* Zone, const FVector& Point);

protected:

	/** Puts the wings on, so they show in the editor too */
	virtual void OnConstruction(const FTransform& Transform) override;

	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Random flight around the player */
	void Fly(float DeltaSeconds);

	/** The attack: starts one when it may, runs the wind-up and the strike. True while it steers the flight itself */
	bool UpdateAttack(float DeltaSeconds);

	/** Is the player close, visible and still playing */
	bool CanAttack(const class ARecoilCharacter* Player) const;

	/** Stops the attack where it is (shot during the wind-up, frozen, dead) and gives back the attacker place */
	void CancelAttack();

	/** Tells the arrows at the screen edge that this one is about to hit: 0 = just started, 1 = now */
	void WarnPlayer(float Charge) const;

	/** Into the next phase of the attack */
	void SetPhase(EAttackPhase NewPhase);

	/** Spit: the clot leaves the mouth */
	void SpitClot(const class ARecoilCharacter* Player);

	/** Turns to look along Direction */
	void FaceToward(const FVector& Direction, float DeltaSeconds, float Speed);

	/** The style filter's stencil on every visible part */
	void SetPartsStencil(int32 Stencil);

	/** Frozen: no wings, just gravity and a heavy bounce */
	void Fall(float DeltaSeconds);

	/** Burning: flames and damage over time */
	void Burn(float DeltaSeconds);

	/** Ice block on or off, and the stencil that paints it as ice or as an enemy */
	void SetFrozenLook(bool bFrozen);

	/** One pellet went in */
	void Bleed(const FHitResult& Hit, const FVector& ShotDirection);

	/** Bursts into chunks and blood */
	void Die(const FVector& ShotDirection);

	/** Throws the ready-made shards */
	void ThrowPieces(const FVector& ShotDirection);

	/** Cuts the body into a grid of cubes and throws them */
	void ThrowCubeGrid(const FVector& ShotDirection);

	/** Jaw chatter and screams */
	void MoveJaw(float DeltaSeconds);

	/** Wingbeats */
	void FlapWings(float DeltaSeconds);

	/** The wings come off and fall on their own */
	void ThrowWings(const FVector& ShotDirection);

	/** Picks a random splat material, or none */
	UMaterialInterface* PickSplat() const;
};

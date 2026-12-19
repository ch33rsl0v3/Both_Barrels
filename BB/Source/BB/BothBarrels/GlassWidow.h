// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GlassWidow.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UCreatureEffects;
class UMaterialInstanceDynamic;
class UNiagaraSystem;
class USoundBase;
class ABloodClot;
class ATowerZone;
class ARecoilCharacter;

UENUM()
enum class EWidowState : uint8
{
	Dormant,	// hidden behind its window, waiting for the player to come up
	Entrance,	// bursting out through the glass
	Crawl,		// walking the walls
	WindUp,		// gathering itself for an attack
	Leap,		// flying across the shaft
	Waiting,	// the player dropped below the floor: it sits at its window
	Dying,		// falling down the shaft
	Dead		// a heap of glass on the ring
};

UENUM()
enum class EWidowAttack : uint8
{
	Fan,
	Leap,
	Threads
};

/** A lead thread strung across the shaft. Touch it and it yanks you to a stop, then it snaps */
USTRUCT()
struct FWidowThread
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector A = FVector::ZeroVector;
	FVector B = FVector::ZeroVector;
	float Age = 0.0f;
};

/** A piece that came off and falls down the shaft */
USTRUCT()
struct FWidowFalling
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector Velocity = FVector::ZeroVector;
	FRotator Spin = FRotator::ZeroRotator;
	float Age = 0.0f;
};

/**
 *  Rosary Widow, the boss of the glass floor: a spider of iron and stained glass that walks the inside of the tower.
 *  It bursts out of a picture window when the player comes up, and a web of lead closes the way up until it dies.
 *  Every hit knocks glass off it: the rose on its back loses panes as it loses health, the eye in the middle is
 *  the weak spot. At two thirds the saint's face cracks, at one third a leg breaks off and it gets faster.
 *  It spits fans of glass and leaps across the shaft; at the end it also strings lead threads through the air.
 *  The legs are not animated: each foot is planted on the wall by a trace and steps when the body moves on,
 *  the knee is found by two-bone IK.
 */
UCLASS()
class BB_API AGlassWidow : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Center;

	/** Iron: thorax cage, rose rim, the mask's frame, mandibles, eyes */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Body;

	/** The rose window on its back: its glass drops out with the health */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Rose;

	/** The saint's face at the front */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mask;

	/** Fire and ice from the shotgun's mutations; frozen, it stops on the wall and its attack waits */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCreatureEffects> Effects;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Femurs;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Tibias;

	/** The web over the way up, in world space at the top of the floor */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Web;

	/** What really stops the player at the web: the strands alone have gaps */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> WebBlock;

	/** Spun over the hole it smashed, so nobody falls out of the tower; it stays after the fight */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> WindowWeb;

	/** The window web's real wall */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> WindowBlock;

protected:

	// ---------- the floor ----------

	/** The picture window it bursts out of */
	UPROPERTY(EditInstanceOnly, Category="Widow|Floor")
	TObjectPtr<AActor> EntranceWindow;

	/** How far above the window's bottom edge it sits, waiting */
	UPROPERTY(EditAnywhere, Category="Widow|Floor", meta = (Units = "cm"))
	float NestHeight = 1400.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Floor", meta = (Units = "cm"))
	float FloorBottom = 8000.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Floor", meta = (Units = "cm"))
	float FloorTop = 16000.0f;

	/** Tower centre to the inner face of a wall: the tower is an octagon round the world's Z axis */
	UPROPERTY(EditAnywhere, Category="Widow|Floor", meta = (Units = "cm"))
	float TowerApothem = 2400.0f;

	/** Radius of the hole in the ring above: the web covers it */
	UPROPERTY(EditAnywhere, Category="Widow|Floor", meta = (Units = "cm"))
	float WebRadius = 1400.0f;

	// ---------- body and legs ----------

	/** The thorax hangs this far off the wall */
	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "cm"))
	float BodyHover = 280.0f;

	/** Where the eight legs grow out of the thorax, local: left side first, front to back */
	UPROPERTY(EditAnywhere, Category="Widow|Legs")
	TArray<FVector> LegRoots;

	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "cm"))
	float FemurLength = 500.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "cm"))
	float TibiaLength = 620.0f;

	/** How far from its root a foot wants to stand, along the wall */
	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "cm"))
	float FootSpread = 820.0f;

	/** A foot steps when the place it wants is this far from where it stands */
	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "cm"))
	float StepDistance = 330.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "Seconds"))
	float StepTime = 0.2f;

	UPROPERTY(EditAnywhere, Category="Widow|Legs", meta = (Units = "cm"))
	float StepLift = 180.0f;

	/** The leg it loses at one third */
	UPROPERTY(EditAnywhere, Category="Widow|Legs")
	int32 LegToLose = 6;

	// ---------- health ----------

	UPROPERTY(EditAnywhere, Category="Widow|Health", meta = (ClampMin = 1))
	float MaxHealth = 2600.0f;

	/** The eye: within this share of the rose's radius from its middle */
	UPROPERTY(EditAnywhere, Category="Widow|Health", meta = (ClampMin = 0, ClampMax = 1))
	float EyeShare = 0.3f;

	UPROPERTY(EditAnywhere, Category="Widow|Health", meta = (Units = "cm"))
	float RoseRadius = 300.0f;

	/** Middle of the rose, local */
	UPROPERTY(EditAnywhere, Category="Widow|Health")
	FVector EyeLocal = FVector(-360.0f, 0.0f, 130.0f);

	UPROPERTY(EditAnywhere, Category="Widow|Health", meta = (ClampMin = 1))
	float EyeMultiplier = 3.0f;

	/** The rose's glass falls out up to this much while it lives; the eye stays till the end */
	UPROPERTY(EditAnywhere, Category="Widow|Health", meta = (ClampMin = 0, ClampMax = 1))
	float MaxBrokenWhileAlive = 0.88f;

	// ---------- moving ----------

	UPROPERTY(EditAnywhere, Category="Widow|Move", meta = (Units = "CentimetersPerSecond"))
	float CrawlSpeed = 650.0f;

	/** Everything runs this much faster after it loses the leg */
	UPROPERTY(EditAnywhere, Category="Widow|Move", meta = (ClampMin = 1))
	float LastPhaseSpeed = 1.4f;

	/** Seconds between attacks, min and max */
	UPROPERTY(EditAnywhere, Category="Widow|Move")
	FVector2D AttackInterval = FVector2D(2.5f, 4.5f);

	// ---------- attacks ----------

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "Seconds"))
	float FanWindUp = 0.75f;

	UPROPERTY(EditAnywhere, Category="Widow|Attack")
	TSubclassOf<ABloodClot> ShotClass;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (ClampMin = 1))
	int32 FanCount = 7;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "Degrees"))
	float FanSpread = 50.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "CentimetersPerSecond"))
	float ShotSpeed = 1700.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "Seconds"))
	float LeapWindUp = 0.8f;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "CentimetersPerSecond"))
	float LeapSpeed = 3800.0f;

	/** Passing this close to the player in a leap hits him */
	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "cm"))
	float LeapHitRadius = 450.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "cm"))
	float LeapArc = 500.0f;

	/** A unit lead thread: 100 cm along X */
	UPROPERTY(EditAnywhere, Category="Widow|Attack")
	TObjectPtr<UStaticMesh> ThreadMesh;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (ClampMin = 1))
	int32 ThreadsPerAttack = 2;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "Seconds"))
	float ThreadLife = 10.0f;

	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "cm"))
	float ThreadGrabRadius = 100.0f;

	/** Speed left after a thread catches you */
	UPROPERTY(EditAnywhere, Category="Widow|Attack", meta = (Units = "CentimetersPerSecond"))
	float ThreadCatchSpeed = 150.0f;

	// ---------- look and sound ----------

	UPROPERTY(EditAnywhere, Category="Widow|Look")
	FText BossName = NSLOCTEXT("Widow", "Name", "Rosary Widow");

	/** Coloured glass flying off a hit, one picked at random */
	UPROPERTY(EditAnywhere, Category="Widow|Look")
	TArray<TObjectPtr<UNiagaraSystem>> HitBursts;

	/** A big shatter: the window, the eye, a leg, the landing */
	UPROPERTY(EditAnywhere, Category="Widow|Look")
	TObjectPtr<UNiagaraSystem> BigBurst;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TArray<TObjectPtr<USoundBase>> HitSounds;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> EyeHitSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> WindowSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> ScreechSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> StepSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> WindUpSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> LeapSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> LandSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> SpitSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> ThreadSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> SnapSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> CrackSound;

	UPROPERTY(EditAnywhere, Category="Widow|Sound")
	TObjectPtr<USoundBase> DeathSound;

	/** Loud sounds carry over the whole shaft: they get this volume */
	UPROPERTY(EditAnywhere, Category="Widow|Sound", meta = (ClampMin = 0))
	float LoudVolume = 2.0f;

	// ---------- reward ----------

	UPROPERTY(EditAnywhere, Category="Widow|Reward", meta = (ClampMin = 0))
	int32 RewardFlames = 2;

public:

	AGlassWidow();

	virtual void Tick(float DeltaSeconds) override;

	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	virtual void BeginPlay() override;

	// ---------- the wall ----------

	/** The wall point at an angle round the tower and a height, and the direction into the shaft there */
	void WallAt(float Phi, float Z, FVector& OutPoint, FVector& OutNormal) const;

	/** Distance from the tower's axis to the wall in this direction */
	float WallDistance(float Phi) const;

	/** Where the body is and how it is turned at Phi, Height, Heading, hovering this far off the wall */
	FTransform BodyTransform(float Hover) const;

	/** Moves towards the crawl target, true when it got there */
	bool CrawlTowards(float DeltaSeconds);

	void PickCrawlTarget();

	// ---------- legs ----------

	/** Where leg Leg's foot would like to stand now */
	FVector FootTarget(const FTransform& Body, int32 Leg, bool bTucked) const;

	void UpdateLegs(float DeltaSeconds, bool bAirborne);

	/** Puts all feet where they want to be at once */
	void PlantAllFeet();

	/** Turns the body's glass on or off for shots. Never the whole actor: the webs must keep blocking */
	void SetBodyShootable(bool bShootable);

	/** Lays the femur and tibia between root and foot, knee bent away from the wall */
	void SolveLeg(int32 Leg, const FVector& Root, const FVector& Foot, const FVector& Away);

	// ---------- fight ----------

	ARecoilCharacter* GetPlayer() const;

	bool IsPlayerOnFloor(const ARecoilCharacter* Player) const;

	void StartEntrance();

	/** The entrance as a tiny cut scene, on real time: the world slows, the view leans to the window. The player keeps control */
	void UpdateEntranceShot(ARecoilCharacter* Player);

	void StartAttack();

	/** Tells the arrows at the screen edge that an attack is coming: 0 = just started, 1 = now */
	void WarnPlayer(float Charge) const;

	void DoFan();

	void StartLeap();

	void DoThreads();

	void UpdateThreads(float DeltaSeconds);

	void UpdateFalling(float DeltaSeconds);

	/** Health went below a phase line */
	void CheckPhase();

	void LoseLeg(int32 Leg);

	void Die();

	void Land(const FHitResult& Hit);

	void HoldZones(bool bHold);

	void Burst(UNiagaraSystem* System, const FVector& Where, float Scale = 1.0f) const;

	void Play(USoundBase* Sound, const FVector& Where, float Volume = 1.0f, float PitchSpread = 0.1f) const;

	// ---------- state ----------

	EWidowState State = EWidowState::Dormant;

	EWidowAttack Attack = EWidowAttack::Fan;

	float StateTime = 0.0f;

	float Health = 0.0f;

	/** 1, 2 or 3 */
	int32 Phase = 1;

	/** Position on the wall: angle round the tower, height, and which way it faces (0 = up the wall) */
	float Phi = 0.0f;
	float Height = 0.0f;
	float Heading = 0.0f;
	float Hover = 0.0f;

	float NestPhi = 0.0f;
	float NestHeight_ = 0.0f;

	float TargetPhi = 0.0f;
	float TargetHeight = 0.0f;
	float CrawlTime = 0.0f;

	float AttackCooldown = 3.0f;

	FTransform LeapFrom;
	FTransform LeapTo;
	float LeapDuration = 1.0f;
	float LeapEndPhi = 0.0f;
	float LeapEndHeight = 0.0f;
	bool bLeapHit = false;

	FVector FallVelocity = FVector::ZeroVector;
	FRotator FallSpin = FRotator::ZeroRotator;
	float FallBurstClock = 0.0f;

	TArray<FVector> Planted;
	TArray<FVector> StepFrom;
	TArray<float> StepAlpha;
	TArray<bool> LegLost;

	UPROPERTY(Transient)
	TArray<FWidowThread> Threads;

	UPROPERTY(Transient)
	TArray<FWidowFalling> Falling;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RoseGlass;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MaskGlass;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ATowerZone>> HeldZones;

	bool bEntered = false;

	/** Real time the entrance began, -1 when no entrance shot is running */
	double EntranceShotStart = -1.0;

	/** Where the view leans during the entrance: the burst window */
	FVector FocusPoint = FVector::ZeroVector;
};

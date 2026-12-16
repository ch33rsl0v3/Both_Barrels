// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "ShooterCharacter.h"
#include "Upgrades.h"
#include "RecoilCharacter.generated.h"

class ADoubleBarrelShotgun;
class UInputAction;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;
class UTextureRenderTarget2D;
class USoundBase;
class UAudioComponent;
class AUpgradeWindow;
class UBloodThermometer;

/** One rust stain growing out of a kill */
struct FRustSpot
{
	FVector2D Center;
	float Radius;
	float Rotation;
	float StartTime;
};

/**
 *  A character with no legs. The only way to move is shotgun recoil.
 *  Left mouse fires one barrel, right mouse fires both, R reloads early.
 */
UCLASS(abstract)
class BB_API ARecoilCharacter : public AShooterCharacter
{
	GENERATED_BODY()

protected:

	/** Fire both barrels at once */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* FireBothAction;

	/** Reload before the gun is empty */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ReloadAction;

	/** Weapon given on spawn */
	UPROPERTY(EditAnywhere, Category="Weapons")
	TSubclassOf<AShooterWeapon> StartingWeapon;

	/** Shooting up while falling cancels this part of the fall speed first. 1 = full stop, then push */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recoil", meta = (ClampMin = 0, ClampMax = 1))
	float FallCancel = 0.7f;

	/** A shot on the ground always lifts you at least this much, so you can slide off instead of sticking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recoil", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float GroundPop = 250.0f;

	/** Speed limit after a shot, so chained shots don't stack forever */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Recoil", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float MaxFlySpeed = 2800.0f;

	/** Horizontal slowdown in the air. Lower = longer flights */
	UPROPERTY(EditAnywhere, Category="Recoil", meta = (ClampMin = 0))
	float AirBraking = 200.0f;

	/** Gravity multiplier. Higher = snappier arcs */
	UPROPERTY(EditAnywhere, Category="Recoil", meta = (ClampMin = 0))
	float FlyGravityScale = 1.4f;

	/** Camera height above the capsule center */
	UPROPERTY(EditAnywhere, Category="Camera", meta = (Units = "cm"))
	float EyeHeight = 64.0f;

	/** Test switch: allow slow walking with WASD and jumping */
	UPROPERTY(EditAnywhere, Category="Light Step")
	bool bLightStep = false;

	/** Walk speed when light step is on */
	UPROPERTY(EditAnywhere, Category="Light Step", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float LightStepSpeed = 200.0f;

	/** The equipped shotgun, if the current weapon is one */
	TObjectPtr<ADoubleBarrelShotgun> Shotgun;

	/** The look of the whole picture: a post process material with an "Otherworld" parameter, 0 = comic, 1 = rust */
	UPROPERTY(EditAnywhere, Category="Style")
	TObjectPtr<UMaterialInterface> StyleMaterial;

	/** Stencil value that keeps a mesh out of the style filter (the hand-painted shotgun) */
	UPROPERTY(EditAnywhere, Category="Style")
	int32 UnfilteredStencil = 1;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StyleInstance;

	/** Rust paint mode: every kill rusts the world around it, like a stain of the otherworld spreading */
	UPROPERTY(EditAnywhere, Category="Style|Rust Paint")
	bool bRustPaint = false;

	/** Stain shape, white on transparent. Drawn into the rust mask at each kill */
	UPROPERTY(EditAnywhere, Category="Style|Rust Paint")
	TObjectPtr<UTexture2D> RustBrush;

	/** Stain radius around a kill */
	UPROPERTY(EditAnywhere, Category="Style|Rust Paint", meta = (ClampMin = 0, Units = "cm"))
	float RustRadius = 650.0f;

	/** How long a stain takes to spread to full size */
	UPROPERTY(EditAnywhere, Category="Style|Rust Paint", meta = (ClampMin = 0.05, Units = "Seconds"))
	float RustGrowTime = 0.8f;

	/** Side of the square the mask covers, centred where the player started */
	UPROPERTY(EditAnywhere, Category="Style|Rust Paint", meta = (ClampMin = 1000, Units = "cm"))
	float RustMaskExtent = 12000.0f;

	/** Mask resolution: 1024 over 120 m = about 12 cm a pixel */
	UPROPERTY(EditAnywhere, Category="Style|Rust Paint", meta = (ClampMin = 64, ClampMax = 4096))
	int32 RustMaskSize = 1024;

	/** Top-down map of rusted ground: white = otherworld */
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> RustMask;

	FVector2D RustOrigin = FVector2D::ZeroVector;

	TArray<FRustSpot> RustSpots;

	FTimerHandle RustTimer;

	FDelegateHandle KillHandle;

	/** Speed lines and wind start at this speed */
	UPROPERTY(EditAnywhere, Category="Speed", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float SpeedEffectFrom = 1100.0f;

	/** ...and are full at this speed */
	UPROPERTY(EditAnywhere, Category="Speed", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float SpeedEffectFull = 2600.0f;

	/** Looping wind, louder and higher the faster you fly */
	UPROPERTY(EditAnywhere, Category="Speed")
	TObjectPtr<USoundBase> WindSound;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Wind;

	/** Smoothed speed effect, 0 to 1 */
	float SpeedAlpha = 0.0f;

	/** Arena music, looping, starts with the level */
	UPROPERTY(EditAnywhere, Category="Music")
	TObjectPtr<USoundBase> MusicTrack;

	UPROPERTY(EditAnywhere, Category="Music", meta = (ClampMin = 0, ClampMax = 2))
	float MusicVolume = 0.6f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Music;

	/** Test enemies kept alive around the player (console: Cubes 8) */
	UPROPERTY(EditAnywhere, Category="Test")
	TSubclassOf<AActor> TestEnemyClass;

	/** How many test enemies to keep around. 0 = none */
	UPROPERTY(EditAnywhere, Category="Test", meta = (ClampMin = 0))
	int32 TestEnemyCount = 0;

	/** A rare, nastier enemy that sometimes comes instead of the usual one */
	UPROPERTY(EditAnywhere, Category="Test")
	TSubclassOf<AActor> RareEnemyClass;

	/** Chance that a new test enemy is the rare one */
	UPROPERTY(EditAnywhere, Category="Test", meta = (ClampMin = 0, ClampMax = 1))
	float RareEnemyChance = 0.1f;

	/** Never more rare enemies than this at once */
	UPROPERTY(EditAnywhere, Category="Test", meta = (ClampMin = 0))
	int32 MaxRareEnemies = 1;

	TArray<TWeakObjectPtr<AActor>> TestEnemies;

	FTimerHandle TestEnemyTimer;

	// ---------- blood level: kills fill the thermometer, a full one offers three windows ----------

	/** Blood the first level up takes */
	UPROPERTY(EditAnywhere, Category="Level", meta = (ClampMin = 1))
	float FirstLevelBlood = 5.0f;

	/** Every next level takes this much more blood than the one before */
	UPROPERTY(EditAnywhere, Category="Level", meta = (ClampMin = 0))
	float BloodPerLevel = 3.0f;

	/** Every Nth level one of the windows is a mutation (flesh glass), if any are left */
	UPROPERTY(EditAnywhere, Category="Level", meta = (ClampMin = 1))
	int32 MutationEveryLevel = 3;

	/** Everything that can be offered */
	UPROPERTY(EditAnywhere, Category="Level")
	TArray<FUpgradeCard> UpgradePool;

	/** Window material with a Picture texture and a Glow scalar */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UMaterialInterface> WindowMaterial;

	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<USoundBase> WindowBreakSound;

	/** A thin piece of glass for the shards */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UStaticMesh> WindowShardMesh;

	/** World speed while the windows hang. The player moves at full speed */
	UPROPERTY(EditAnywhere, Category="Level|Windows", meta = (ClampMin = 0.01, ClampMax = 1))
	float ChoiceTimeDilation = 0.08f;

	UPROPERTY(EditAnywhere, Category="Level|Windows", meta = (Units = "cm"))
	float WindowDistance = 700.0f;

	/** Width and height of one window */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	FVector2D WindowSize = FVector2D(230.0f, 400.0f);

	/** Angle between two windows, seen from the player */
	UPROPERTY(EditAnywhere, Category="Level|Windows", meta = (Units = "Degrees"))
	float WindowSpread = 30.0f;

	/** The thermometer: UI material with Fill, Lag, Wave, Phase, Level, Glow */
	UPROPERTY(EditAnywhere, Category="Level|Thermometer")
	TObjectPtr<UMaterialInterface> ThermometerMaterial;

	/** How hard a sideways throw swings the blood front */
	UPROPERTY(EditAnywhere, Category="Level|Thermometer")
	float SloshSwing = 0.006f;

	/** How much a throw makes waves */
	UPROPERTY(EditAnywhere, Category="Level|Thermometer")
	float SloshWaves = 0.0003f;

	float BloodAmount = 0.0f;
	int32 Level = 1;
	float ShownBlood = 0.0f;

	float SloshLag = 0.0f;
	float SloshLagSpeed = 0.0f;
	float SloshWave = 0.0f;
	float SloshPhase = 0.0f;
	FVector LastVelocity = FVector::ZeroVector;

	bool bChoosing = false;

	/** Which way the windows hang, fixed when they appear */
	float ChoiceYaw = 0.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AUpgradeWindow>> Windows;

	/** How many times each card of the pool was taken */
	TArray<int32> TakenTimes;

	UPROPERTY(Transient)
	TObjectPtr<UBloodThermometer> Thermometer;

	FDelegateHandle BloodHandle;

	// ---------- what the taken upgrades and mutations changed ----------

	/** All recoil is multiplied by this (Long Barrels weaken it) */
	float RecoilScale = 1.0f;

	bool bBloodLoads = false;
	bool bGecko = false;
	bool bBatWings = false;

	/** Gecko: sliding down the wall you stuck to */
	UPROPERTY(EditAnywhere, Category="Mutations|Gecko", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float GeckoSlideSpeed = 90.0f;

	/** Gecko: a shot off the wall throws you this much harder */
	UPROPERTY(EditAnywhere, Category="Mutations|Gecko", meta = (ClampMin = 1))
	float GeckoKick = 1.35f;

	/** Gecko: right after jumping off a wall you don't stick again for this long */
	UPROPERTY(EditAnywhere, Category="Mutations|Gecko", meta = (ClampMin = 0, Units = "Seconds"))
	float GeckoRestick = 0.3f;

	/** Bat wings: fall speed while gliding */
	UPROPERTY(EditAnywhere, Category="Mutations|Bat Wings", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float GlideFallSpeed = 250.0f;

	bool bStuck = false;
	FVector WallNormal = FVector::ZeroVector;
	float UnstuckTime = -100.0f;
	bool bGliding = false;

	FTimerHandle OtherworldTimer;
	float OtherworldFrom = 0.0f;
	float OtherworldTo = 0.0f;
	float OtherworldStartTime = 0.0f;
	float OtherworldBlendTime = 0.0f;

public:

	ARecoilCharacter();

	/** No legs: moves only with light step on */
	virtual void DoMove(float Right, float Forward) override;

	/** No legs: jumps only with light step on */
	virtual void DoJumpStart() override;

	/** Fires both barrels */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoFireBoth();

	/** Reloads the empty barrels */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoReload();

	/** The shotgun in hand, for the HUD. Can be empty */
	UFUNCTION(BlueprintPure, Category="Weapons")
	ADoubleBarrelShotgun* GetShotgun() const { return Shotgun; }

	/** Throws the character opposite to where it's looking */
	UFUNCTION(BlueprintCallable, Category="Recoil")
	void ApplyRecoil(float Strength);

	//~Begin IShooterWeaponHolder interface

	/** No arms: the weapon hangs on the camera, like a classic viewmodel */
	virtual void AttachWeaponMeshes(AShooterWeapon* Weapon) override;

	/** The template kicked the camera here. We fly instead */
	virtual void AddWeaponRecoil(float Recoil) override;

	virtual void OnWeaponActivated(AShooterWeapon* Weapon) override;

	virtual void OnWeaponDeactivated(AShooterWeapon* Weapon) override;

	//~End IShooterWeaponHolder interface

	/** Console: LightStep 1 / LightStep 0 */
	UFUNCTION(Exec)
	void LightStep(bool bEnabled);

	/** Console: Barrels 3 (upgrade test: 1 to 4 barrels) */
	UFUNCTION(Exec)
	void Barrels(int32 Count);

	/** Console: BarrelLength 1.5 (upgrade test: 1 = stock) */
	UFUNCTION(Exec)
	void BarrelLength(float Length);

	/** Console: Skin 1 (0 = stock, then the other paint jobs) */
	UFUNCTION(Exec)
	void Skin(int32 Index);

	/** Console: ReloadTime 0.6 (upgrade test: seconds per reload) */
	UFUNCTION(Exec)
	void ReloadTime(float Seconds);

	/** Fades the picture from the comic look (0) to the rusted otherworld (1), for bosses */
	UFUNCTION(BlueprintCallable, Category="Style")
	void SetOtherworld(float Alpha, float BlendTime = 1.5f);

	/** Console: Otherworld 1 (rust) / Otherworld 0 (comic) */
	UFUNCTION(Exec)
	void Otherworld(float Alpha);

	/** Rust paint mode on or off. Turning it off also cleans the world */
	UFUNCTION(BlueprintCallable, Category="Style")
	void SetRustPaint(bool bEnabled);

	/** Console: RustPaint 1 (kills rust the world) / RustPaint 0 */
	UFUNCTION(Exec)
	void RustPaint(bool bEnabled);

	virtual void Tick(float DeltaSeconds) override;

	/** Console: MusicVol 0 (silent) / MusicVol 0.6 (normal) / MusicVol 1 (loud) */
	UFUNCTION(Exec)
	void MusicVol(float Volume);

	/** Blood as a share of the next level, 0 to 1, smoothed for the thermometer */
	UFUNCTION(BlueprintPure, Category="Level")
	float GetShownBlood() const { return ShownBlood; }

	UFUNCTION(BlueprintPure, Category="Level")
	int32 GetBloodLevel() const { return Level; }

	/** Blood front lean in the thermometer, about -1 to 1 */
	float GetSloshLag() const { return SloshLag; }

	/** Wave height on the blood in the thermometer */
	float GetSloshWave() const { return SloshWave; }

	float GetSloshPhase() const { return SloshPhase; }

	/** True while the three windows hang and the world crawls */
	UFUNCTION(BlueprintPure, Category="Level")
	bool IsChoosingUpgrade() const { return bChoosing; }

	/** Blood to the thermometer, from kills */
	void EarnBlood(float Amount);

	/** A window of the offer was shot: take its card, shatter them all, time runs again */
	void PickWindow(AUpgradeWindow* Window, const FVector& ShotDirection);

	/** Console: Bleed 5 (adds blood, to test the level up) */
	UFUNCTION(Exec)
	void Bleed(float Amount);

	/** Console: Take 4 (takes card 4 of the pool right away) */
	UFUNCTION(Exec)
	void Take(int32 CardIndex);

	/** Bat wings: glide while held */
	virtual void DoJumpEnd() override;

	/** Gecko: a wall hit in flight sticks */
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

	/** Console: Cubes 8 (keeps 8 test enemies flying around, Cubes 0 removes them) */
	UFUNCTION(Exec)
	void Cubes(int32 Count);

protected:

	virtual void BeginPlay() override;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Copies the Recoil and Light Step settings into the movement component */
	void ApplyMovementSettings();

	/** One step of the otherworld fade */
	void UpdateOtherworld();

	/** Spawns one missing test enemy, if any are missing */
	void TopUpTestEnemies();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** A kill happened: start a rust stain there */
	void OnGoreKill(const FVector& Location, float Size);

	/** Grows the stains: draws them a bit bigger into the mask */
	void UpdateRustPaint();

	/** Blood needed for the current level */
	float BloodForLevel() const { return FirstLevelBlood + BloodPerLevel * (Level - 1); }

	/** The thermometer is full: slow the world, hang three windows */
	void OfferUpgrades();

	/** Keeps the windows hanging around the player and lights the one under the crosshair */
	void UpdateWindows();

	/** Does what the card says */
	void ApplyUpgrade(const FUpgradeCard& Card);

	/** Blood front lean and waves from how the player is thrown */
	void UpdateSlosh(float DeltaSeconds);

	/** Gecko: hold on to the wall */
	void StickToWall(const FVector& Normal);

	/** Gecko: let go and fall */
	void LetGoOfWall();

	/** Gecko: slide down, let go when the wall ends */
	void UpdateWallStick(float DeltaSeconds);
};

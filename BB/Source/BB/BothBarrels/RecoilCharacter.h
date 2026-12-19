// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "ShooterCharacter.h"
#include "Upgrades.h"
#include "PauseMenu.h"
#include "CandleHUD.h"
#include "ThreatHUD.h"
#include "RecoilCharacter.generated.h"

class ADoubleBarrelShotgun;
class UInputAction;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;
class UTextureRenderTarget2D;
class USoundBase;
class UAudioComponent;
class UUpgradeScreen;
class UBloodThermometer;
class USoundClass;
class USoundMix;
class UCameraShakeBase;
class UDeathScreen;
class AFlamePickup;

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

	/** Stops the game and opens the pause menu: Esc, and P for the editor where Esc ends the play session */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* PauseAction;

	// ---------- settings: the pause menu and what its sliders move ----------

	/** Pictures, fonts and sounds of the pause menu */
	UPROPERTY(EditAnywhere, Category="Settings")
	FMenuArt MenuArt;

	/** Holds the volume of the music and the effects classes; pushed once at the start */
	UPROPERTY(EditAnywhere, Category="Settings")
	TObjectPtr<USoundMix> SettingsMix;

	/** The arena music plays in this class, the Music slider sets its volume */
	UPROPERTY(EditAnywhere, Category="Settings")
	TObjectPtr<USoundClass> MusicClass;

	/** Every other sound: the project's default sound class, the Effects slider sets its volume */
	UPROPERTY(EditAnywhere, Category="Settings")
	TObjectPtr<USoundClass> EffectsClass;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenu> PauseMenu;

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
	UPROPERTY(Transient)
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

	/** Real seconds from the kill that fills the thermometer to the choice screen: the enemy bursts first, the blood drips in */
	UPROPERTY(EditAnywhere, Category="Level", meta = (ClampMin = 0, Units = "s"))
	float OfferDelay = 0.6f;

	/** A run starts with a free choice of three windows */
	UPROPERTY(EditAnywhere, Category="Level")
	bool bStartUpgrade = true;

	/** Real seconds from the start of the run to that choice: first you see where you are */
	UPROPERTY(EditAnywhere, Category="Level", meta = (ClampMin = 0, Units = "s"))
	float StartUpgradeDelay = 1.0f;

	/** Explosive Shot: the burst size it starts with, and how much each next level adds */
	UPROPERTY(EditAnywhere, Category="Level|Upgrades", meta = (ClampMin = 0, Units = "cm"))
	float ExplosiveShotRadius = 140.0f;

	UPROPERTY(EditAnywhere, Category="Level|Upgrades", meta = (ClampMin = 0, Units = "cm"))
	float ExplosiveShotGrowth = 60.0f;

	/** Everything that can be offered */
	UPROPERTY(EditAnywhere, Category="Level")
	TArray<FUpgradeCard> UpgradePool;

	/** UI material for the windows on the choice screen: Picture (the empty window), Icon in IconRect, Glow, Shard */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UMaterialInterface> CardMaterial;

	/** The empty windows the text and icons go on */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UTexture2D> GunFrame;

	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UTexture2D> FleshFrame;

	/** The question mark in the round pane: every card for now, and any card without an icon */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UTexture2D> UnknownIcon;

	/** Off: every window shows the question mark, whatever icon its card has */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	bool bShowIcons = false;

	/** The ink band under the cost line */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<UTexture2D> CostStrip;

	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TObjectPtr<USoundBase> WindowBreakSound;

	/** Medallions pinned to a window that upgrades something you already have: II, III, IV... in this order */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TArray<TObjectPtr<UTexture2D>> RankPictures;

	/** Lizard Tail's button under the windows, one picture per rerolls left: Reroll (1), Reroll (2)... */
	UPROPERTY(EditAnywhere, Category="Level|Windows")
	TArray<TObjectPtr<UTexture2D>> RerollPictures;

	/** Rerolls every choice screen starts with: Lizard Tail gives one per level */
	int32 RerollsPerChoice = 0;

	int32 RerollsLeft = 0;

	/** The cards in the windows now */
	TArray<int32> CurrentOffer;

	/** The thermometer: UI material with Fill, Lag, Wave, Phase, Level, Glow */
	UPROPERTY(EditAnywhere, Category="Level|Thermometer")
	TObjectPtr<UMaterialInterface> ThermometerMaterial;

	float BloodAmount = 0.0f;

	/** A boss promised a mutation: the next offer has one whatever the level */
	bool bForceMutation = false;
	int32 Level = 1;

	bool bChoosing = false;

	/** The next choice is the free one of the start: it costs no blood and the level stays */
	bool bFreeOffer = false;

	/** Takes the blood for the choice and raises the level, unless the choice was free */
	void PayForLevel();

	/** Real time when the choice screen opens, below zero when none is waiting */
	float OfferAt = -1.0f;

	UPROPERTY(Transient)
	TObjectPtr<UUpgradeScreen> UpgradeScreen;

	/** How many times each card of the pool was taken */
	TArray<int32> TakenTimes;

	UPROPERTY(Transient)
	TObjectPtr<UBloodThermometer> Thermometer;

	FDelegateHandle BloodHandle;

	// ---------- life: candles on the thermometer ----------

	/** Candles at the start of a run: hits you can take */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 1, ClampMax = 6))
	int32 MaxCandles = 3;

	int32 Candles = 0;

	/** After a hit nothing can hurt you for this long */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 0, Units = "Seconds"))
	float HitInvulnerability = 1.0f;

	/** A hit knocks you away from what hit you, this fast: your flight is broken */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float HitKnockback = 1300.0f;

	/** ...and a little up */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float HitLift = 300.0f;

	/** The world nearly stops for a moment when you are hit, real seconds */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 0, Units = "Seconds"))
	float HurtStopTime = 0.1f;

	/** The candles, the cracks and the red edge */
	UPROPERTY(EditAnywhere, Category="Life")
	FCandleArt CandleArt;

	/** The arrows at the screen edge that point at an attacker you don't see */
	UPROPERTY(EditAnywhere, Category="Life")
	FThreatArt ThreatArt;

	/** You got hit */
	UPROPERTY(EditAnywhere, Category="Life")
	TObjectPtr<USoundBase> HurtSound;

	/** A candle goes out */
	UPROPERTY(EditAnywhere, Category="Life")
	TObjectPtr<USoundBase> CandleOutSound;

	/** A loose flame lights a candle */
	UPROPERTY(EditAnywhere, Category="Life")
	TObjectPtr<USoundBase> RelightSound;

	/** The last candle went out */
	UPROPERTY(EditAnywhere, Category="Life")
	TObjectPtr<USoundBase> RunOverSound;

	UPROPERTY(EditAnywhere, Category="Life")
	TSubclassOf<UCameraShakeBase> HurtShake;

	/** The world runs this slow when you die, until the death screen is up */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 0.01, ClampMax = 1))
	float DeathSlowMo = 0.25f;

	/** Real seconds from the last candle going out to the death screen */
	UPROPERTY(EditAnywhere, Category="Life", meta = (ClampMin = 0, Units = "Seconds"))
	float DeathScreenDelay = 1.0f;

	/** What kills drop to heal you: a loose flame that lights a candle */
	UPROPERTY(EditAnywhere, Category="Life|Flames")
	TSubclassOf<AFlamePickup> FlameClass;

	/** Chance a kill drops a flame */
	UPROPERTY(EditAnywhere, Category="Life|Flames", meta = (ClampMin = 0, ClampMax = 1))
	float FlameDropChance = 0.1f;

	/** While a candle is out, every kill without a flame adds this much to the chance: no long dry runs */
	UPROPERTY(EditAnywhere, Category="Life|Flames", meta = (ClampMin = 0, ClampMax = 1))
	float FlameDropGrowth = 0.01f;

	/** Kills since the last flame, counted while a candle is out */
	int32 DryKills = 0;

	/** ...times this while only one candle burns */
	UPROPERTY(EditAnywhere, Category="Life|Flames", meta = (ClampMin = 1))
	float LastCandleDropScale = 3.0f;

	/** A flame taken with every candle burning gives this much blood instead */
	UPROPERTY(EditAnywhere, Category="Life|Flames", meta = (ClampMin = 0))
	float FlameBloodWhenFull = 2.0f;

	UPROPERTY(Transient)
	TObjectPtr<UCandleHUD> CandleHUD;

	UPROPERTY(Transient)
	TObjectPtr<UThreatHUD> ThreatHUD;

	UPROPERTY(Transient)
	TObjectPtr<UDeathScreen> DeathScreen;

	float InvulnerableUntil = -100.0f;

	bool bRunOver = false;

	/** Real time when the death screen comes up, below zero when not waiting */
	float DeathScreenAt = -1.0f;

	/** The run's numbers for the death screen */
	float RunStartTime = 0.0f;
	float StartHeight = 0.0f;
	float BestHeight = 0.0f;
	float RunSeconds = 0.0f;
	int32 Kills = 0;

	// ---------- what the taken upgrades and mutations changed ----------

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

	/** Bat wings: gravity is multiplied by this */
	UPROPERTY(EditAnywhere, Category="Mutations|Bat Wings", meta = (ClampMin = 0.1, ClampMax = 1))
	float BatWingsGravity = 0.75f;

	bool bStuck = false;
	FVector WallNormal = FVector::ZeroVector;
	float UnstuckTime = -100.0f;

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

	/** Stops the game and shows the pause menu. Not while the level up windows hang */
	UFUNCTION(BlueprintCallable, Category="Settings")
	void OpenPauseMenu();

	/** Takes the pause menu away and lets the game go on */
	UFUNCTION(BlueprintCallable, Category="Settings")
	void ClosePauseMenu();

	/** Puts the saved settings into the game: volumes, field of view. The mouse ones are read on every look */
	UFUNCTION(BlueprintCallable, Category="Settings")
	void ApplyPlayerSettings();

	/** Mouse look with the player's sensitivity and Y invert */
	virtual void DoAim(float Yaw, float Pitch) override;

	/** Console: MusicVol 0 (silent) / MusicVol 0.6 (normal) / MusicVol 1 (loud) */
	UFUNCTION(Exec)
	void MusicVol(float Volume);

	/** Blood as a share of the next level, 0 to 1. Full while the windows hang */
	UFUNCTION(BlueprintPure, Category="Level")
	float GetBloodFill() const { return bChoosing && !bFreeOffer ? 1.0f : FMath::Clamp(BloodAmount / BloodForLevel(), 0.0f, 1.0f); }

	UFUNCTION(BlueprintPure, Category="Level")
	int32 GetBloodLevel() const { return Level; }

	/** True while the choice screen is up and the game stands still */
	UFUNCTION(BlueprintPure, Category="Level")
	bool IsChoosingUpgrade() const { return bChoosing; }

	/** Blood to the thermometer, from kills */
	void EarnBlood(float Amount);

	/** A window of the choice screen was clicked: does what its card says, the level goes up */
	void PickCard(int32 CardIndex);

	/** The glass has flown: the screen goes, the game goes on */
	void FinishChoice();

	/** Lizard Tail: the Reroll button was clicked, the windows drop off and new ones grow in their place */
	void RerollOffer();

	/** Console: Pick 1 (clicks the middle window of the choice screen) */
	UFUNCTION(Exec)
	void Pick(int32 Window);

	/** Console: Reroll (clicks the Reroll button of the choice screen, if Lizard Tail gave one) */
	UFUNCTION(Exec)
	void Reroll();

	/** Console: Bleed 5 (adds blood, to test the level up) */
	UFUNCTION(Exec)
	void Bleed(float Amount);

	/** Console: Take 4 (takes card 4 of the pool right away) */
	UFUNCTION(Exec)
	void Take(int32 CardIndex);

	/** Enemies blow out a candle; your own shots and blasts don't hurt you */
	virtual float TakeDamage(float Damage, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category="Life")
	int32 GetCandles() const { return Candles; }

	UFUNCTION(BlueprintPure, Category="Life")
	int32 GetMaxCandles() const { return MaxCandles; }

	/** The last candle went out: the run is over until the restart */
	UFUNCTION(BlueprintPure, Category="Life")
	bool IsRunOver() const { return bRunOver; }

	/** The menu's fonts and pictures, for other screens (the boss's name) */
	const FMenuArt& GetMenuArt() const { return MenuArt; }

	/** A boss died: enough blood for a level, loose flames around you, and the next choice has a mutation */
	void GrantBossReward(int32 Flames);

	/** A loose flame was flown into: lights a candle, or gives blood if all of them burn */
	void PickUpFlame();

	/** Starts the climb again from the bottom: the level loads anew, nothing is kept */
	void RestartRun();

	/** Console: Hurt (an enemy hit: one candle goes out) */
	UFUNCTION(Exec)
	void Hurt();

	/** Console: Mend (a flame: one candle lit) */
	UFUNCTION(Exec)
	void Mend();

	/** Console: Snuff (all candles out, the run ends) */
	UFUNCTION(Exec)
	void Snuff();

	/** Console: Flame (drops a loose flame 4 m in front of you) */
	UFUNCTION(Exec)
	void Flame();

	/** Gecko: a wall hit in flight sticks */
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;

protected:

	/** Landing on a chandelier or a hanging body wakes it up (they sleep while still) */
	virtual void BaseChange() override;

	/** The velocity on the last frame in the air: what a landing hits with */
	FVector AirVelocity = FVector::ZeroVector;


	virtual void BeginPlay() override;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Copies the Recoil and Light Step settings into the movement component */
	void ApplyMovementSettings();

	/** One step of the otherworld fade */
	void UpdateOtherworld();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** A kill happened: counts it, maybe drops a flame, and in rust paint mode starts a rust stain there */
	void OnGoreKill(const FVector& Location, float Size);

	/** Puts the candles on screen once a player controls us */
	void ShowCandles(APlayerController* PlayerController);

	/** The last candle is out: slow motion, then the death screen */
	void EndRun();

	/** The numbers of the run and the screen that shows them */
	void OpenDeathScreen();

	/** Grows the stains: draws them a bit bigger into the mask */
	void UpdateRustPaint();

	/** Blood needed for the current level */
	float BloodForLevel() const { return FirstLevelBlood + BloodPerLevel * (Level - 1); }

	/** The thermometer is full: stop the game, show three windows to click */
	void OfferUpgrades();

	/** Picks the cards for the three windows, leaving out the ones in Skip */
	TArray<int32> BuildOffer(const TArray<int32>& Skip) const;

	/** What the windows of these cards show: frame, icon, medallion, text */
	TArray<FCardLook> GetWindowLooks(const TArray<int32>& Offer) const;

	/** The Reroll button picture for this many rerolls left, null when none are left */
	UTexture2D* GetRerollPicture(int32 Count) const { return Count > 0 && RerollPictures.Num() > 0 ? RerollPictures[FMath::Min(Count, RerollPictures.Num()) - 1].Get() : nullptr; }

	/** Does what the card says */
	void ApplyUpgrade(const FUpgradeCard& Card);

	/** Gecko: hold on to the wall */
	void StickToWall(const FVector& Normal);

	/** Gecko: let go and fall */
	void LetGoOfWall();

	/** Gecko: slide down, let go when the wall ends */
	void UpdateWallStick(float DeltaSeconds);
};

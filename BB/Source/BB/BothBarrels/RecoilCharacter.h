// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "ShooterCharacter.h"
#include "RecoilCharacter.generated.h"

class ADoubleBarrelShotgun;
class UInputAction;
class UMaterialInterface;
class UMaterialInstanceDynamic;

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

	/** Test enemies kept alive around the player (console: Cubes 8) */
	UPROPERTY(EditAnywhere, Category="Test")
	TSubclassOf<AActor> TestEnemyClass;

	/** How many test enemies to keep around. 0 = none */
	UPROPERTY(EditAnywhere, Category="Test", meta = (ClampMin = 0))
	int32 TestEnemyCount = 0;

	TArray<TWeakObjectPtr<AActor>> TestEnemies;

	FTimerHandle TestEnemyTimer;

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
};

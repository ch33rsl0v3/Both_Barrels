// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "ShooterCharacter.h"
#include "RecoilCharacter.generated.h"

class ADoubleBarrelShotgun;
class UInputAction;

/**
 *  A character with no legs. The only way to move is shotgun recoil.
 *  Left mouse fires one barrel, right mouse fires both.
 *  Touching a wall reloads both barrels at once, standing on the ground reloads slowly.
 */
UCLASS(abstract)
class BB_API ARecoilCharacter : public AShooterCharacter
{
	GENERATED_BODY()

protected:

	/** Fire both barrels at once */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* FireBothAction;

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

	/** Surfaces with normal Z below this count as walls (floor is 1, wall is 0, ceiling is -1) */
	UPROPERTY(EditAnywhere, Category="Reload", meta = (ClampMin = -1, ClampMax = 1))
	float WallMaxNormalZ = 0.5f;

	/** Seconds on the ground per shell. 0 = no ground reload, walls only */
	UPROPERTY(EditAnywhere, Category="Reload", meta = (ClampMin = 0, Units = "s"))
	float GroundReloadTime = 0.6f;

	/** Test switch: allow slow walking with WASD and jumping */
	UPROPERTY(EditAnywhere, Category="Light Step")
	bool bLightStep = false;

	/** Walk speed when light step is on */
	UPROPERTY(EditAnywhere, Category="Light Step", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float LightStepSpeed = 200.0f;

	/** The equipped shotgun, if the current weapon is one */
	TObjectPtr<ADoubleBarrelShotgun> Shotgun;

	/** Time spent on the ground towards the next shell */
	float GroundReloadProgress = 0.0f;

public:

	ARecoilCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** Called by the movement component when we bump into something. Walls reload the shotgun */
	virtual void MoveBlockedBy(const FHitResult& Impact) override;

	/** No legs: moves only with light step on */
	virtual void DoMove(float Right, float Forward) override;

	/** No legs: jumps only with light step on */
	virtual void DoJumpStart() override;

	/** Fires both barrels */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoFireBoth();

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

	/** Console: GroundReload 0.5 (seconds per shell, 0 = walls only) */
	UFUNCTION(Exec)
	void GroundReload(float SecondsPerShell);

protected:

	virtual void BeginPlay() override;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Copies the Recoil and Light Step settings into the movement component */
	void ApplyMovementSettings();

	/** Loads shells into the shotgun */
	void Reload(int32 Shells, bool bFromWall);

	/** Hook for reload sound and effects */
	UFUNCTION(BlueprintImplementableEvent, Category="Reload", meta = (DisplayName = "On Reloaded"))
	void BP_OnReloaded(int32 Shells, bool bFromWall);
};

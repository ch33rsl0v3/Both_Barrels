// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlamePickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;
class USoundBase;
class UNiagaraSystem;

/**
 *  A loose flame dropped by a kill. It hangs in the air for a few seconds; fly through it to light a candle again.
 *  Shooting it does nothing: you have to go and get it with your body.
 *  It is a drawn picture that always faces the camera, kept out of the style filter like the shotgun.
 */
UCLASS(abstract)
class BB_API AFlamePickup : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Sprite;

protected:

	/** Unlit picture material with a Picture texture parameter */
	UPROPERTY(EditAnywhere, Category="Flame")
	TObjectPtr<UMaterialInterface> SpriteMaterial;

	/** Boil frames of the flame, shown one after another */
	UPROPERTY(EditAnywhere, Category="Flame")
	TArray<TObjectPtr<UTexture2D>> Frames;

	/** Picture size in the world */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 10, Units = "cm"))
	float SpriteSize = 110.0f;

	/** How close the player's body must come to take it */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 10, Units = "cm"))
	float PickupRadius = 90.0f;

	/** Inside this it drifts toward the player a little, to forgive a near miss */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "cm"))
	float MagnetRadius = 260.0f;

	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float MagnetSpeed = 700.0f;

	/** Seconds it stays; the last two it blinks */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 1, Units = "Seconds"))
	float Life = 8.0f;

	/** Seconds per boil frame */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0.01, Units = "Seconds"))
	float FrameTime = 0.08f;

	/** It jumps up out of the kill and floats, bobbing */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float PopSpeed = 450.0f;

	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "cm"))
	float BobHeight = 18.0f;

	/** Stencil that keeps the picture out of the style filter */
	UPROPERTY(EditAnywhere, Category="Flame")
	int32 UnfilteredStencil = 1;

	UPROPERTY(EditAnywhere, Category="Flame")
	TObjectPtr<USoundBase> TakeSound;

	/** A short burst where it was taken */
	UPROPERTY(EditAnywhere, Category="Flame")
	TObjectPtr<UNiagaraSystem> TakeBurst;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SpriteInstance;

	FVector Velocity = FVector::ZeroVector;

	float Age = 0.0f;

	int32 ShownFrame = -1;

	bool bTaken = false;

public:

	AFlamePickup();

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	/** The player flew into it */
	void Take(class ARecoilCharacter* Player);
};

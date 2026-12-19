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
	float SpriteSize = 190.0f;

	/** From afar it never looks smaller than this share of its distance, so you can find it across the shaft */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0))
	float MinViewSize = 0.14f;

	/** ...but never grows bigger than this */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 10, Units = "cm"))
	float MaxSpriteSize = 420.0f;

	/** How close it must come to the player's body, from feet to head, to be taken */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 10, Units = "cm"))
	float PickupRadius = 130.0f;

	/** Come this close once and it flies after you until it catches you */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "cm"))
	float MagnetRadius = 700.0f;

	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "CentimetersPerSecond"))
	float MagnetSpeed = 600.0f;

	/** ...and faster every second, so it always catches up */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "CentimetersPerSecondSquared"))
	float MagnetAcceleration = 2500.0f;

	/** Seconds it stays, the last two it blinks; 0 = waits until it is taken */
	UPROPERTY(EditAnywhere, Category="Flame", meta = (ClampMin = 0, Units = "Seconds"))
	float Life = 0.0f;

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

	/** Flying after the player, and for how long */
	bool bChasing = false;
	float ChaseTime = 0.0f;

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

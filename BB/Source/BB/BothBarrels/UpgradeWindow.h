// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "StainedGlass.h"
#include "UpgradeWindow.generated.h"

class UMaterialInstanceDynamic;
class UTexture2D;

/**
 *  One window of the level-up offer. It hangs in the air in front of the player while time crawls.
 *  Shooting it picks its upgrade, then every window of the offer shatters.
 */
UCLASS()
class BB_API AUpgradeWindow : public AStainedGlass
{
	GENERATED_BODY()

public:

	AUpgradeWindow();

	/** Which card of the player's pool this window shows */
	int32 CardIndex = INDEX_NONE;

	/** Puts the picture on and sizes the window. Size is width and height in cm */
	void Setup(UMaterialInterface* Material, UTexture2D* Picture, const FVector2D& Size, int32 InCardIndex);

	/** Sound and shard mesh for when it shatters */
	void SetBreakLook(USoundBase* Sound, UStaticMesh* Shard) { BreakSound = Sound; if (Shard) { ShardMesh = Shard; } }

	/** 1 = the crosshair is on it, 0 = not */
	void SetHighlight(float Alpha);

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

protected:

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Picture;

	float Highlight = 0.0f;
};

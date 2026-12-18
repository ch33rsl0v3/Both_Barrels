// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Upgrades.generated.h"

class UTexture2D;

/** Everything the player can take on a level up. Upgrades change the gun, mutations change the body */
UENUM(BlueprintType)
enum class EUpgradeKind : uint8
{
	ExtraBarrel,
	LongBarrels,
	QuickHands,
	BloodLoads,
	Gecko,
	BatWings,
	Ricochet,
	ExplosiveShot,
	LizardTail,
	ChainLightning,
	Buckshot,
	LeadShot,
	DragonsBreath,
	FrostShells,
	Tallow
};

/** One stained-glass window in the level-up offer */
USTRUCT(BlueprintType)
struct FUpgradeCard
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	EUpgradeKind Kind = EUpgradeKind::ExtraBarrel;

	/** Mutations come in flesh windows and more rarely than gun upgrades */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	bool bMutation = false;

	/** How many times it can be taken in one run */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade", meta = (ClampMin = 1))
	int32 MaxTimes = 1;

	/** The window with its plaque: name, plus and cost, drawn by hand */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	TObjectPtr<UTexture2D> Picture;
};

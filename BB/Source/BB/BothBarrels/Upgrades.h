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

	/** On the plaque, big */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	FText Name;

	/** What it gives, on the plaque under the name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	FText Plus;

	/** What it costs, in red on an ink band */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	FText Cost;

	/** The picture in the window's round pane. None shows the question mark */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Upgrade")
	TObjectPtr<UTexture2D> Icon;
};

/** Everything one window on the choice screen shows: built from a card when the screen opens */
struct FCardLook
{
	/** The empty window: bone glass for the gun, flesh for the body */
	TObjectPtr<UTexture2D> Frame;

	/** The picture in its round pane */
	TObjectPtr<UTexture2D> Icon;

	/** The level medallion, none on a new thing */
	TObjectPtr<UTexture2D> Rank;

	FText Name;
	FText Plus;
	FText Cost;
	bool bMutation = false;
};

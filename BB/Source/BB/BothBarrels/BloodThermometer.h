// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BloodThermometer.generated.h"

class UImage;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;

/** One drop of blood in the thermometer, in the picture's pixels (1024 x 192) */
struct FBloodDrop
{
	FVector2f Position;
	FVector2f Velocity;
	FVector2f Previous;
};

/**
 *  The experience bar: a glass thermometer at the bottom centre with real liquid in it.
 *  The blood is a few hundred drops of a small 2D liquid simulation (double density relaxation).
 *  Kills drip new drops in; the player's jolts shove the liquid around, free fall makes it lighter, a landing slams it down.
 *  The drops are drawn into a small density texture each frame; the material turns that into a liquid surface.
 */
UCLASS()
class BB_API UBloodThermometer : public UUserWidget
{
	GENERATED_BODY()

public:

	/** UI material with BloodTex (texture object), Level and Glow */
	UPROPERTY(EditAnywhere, Category="Thermometer")
	TObjectPtr<UMaterialInterface> BarMaterial;

	/** Size on a 1080p screen */
	UPROPERTY(EditAnywhere, Category="Thermometer")
	FVector2D BarSize = FVector2D(640.0f, 120.0f);

	/** Gap to the bottom edge of the screen */
	UPROPERTY(EditAnywhere, Category="Thermometer")
	float BottomGap = 18.0f;

	/** Drops in a full thermometer */
	UPROPERTY(EditAnywhere, Category="Thermometer|Liquid", meta = (ClampMin = 10, ClampMax = 2000))
	int32 MaxDrops = 620;

	/** Screen gravity on the liquid, picture pixels per second squared */
	UPROPERTY(EditAnywhere, Category="Thermometer|Liquid")
	float Gravity = 1800.0f;

	/** How much of the player's acceleration the liquid feels */
	UPROPERTY(EditAnywhere, Category="Thermometer|Liquid")
	float Feel = 0.6f;

	/** How much turning the camera throws the liquid sideways */
	UPROPERTY(EditAnywhere, Category="Thermometer|Liquid")
	float TurnFeel = 6.0f;

	/** Drops that drip in or drain out per frame */
	UPROPERTY(EditAnywhere, Category="Thermometer|Liquid", meta = (ClampMin = 1))
	int32 DropsPerFrame = 6;

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** One step of the liquid */
	void Simulate(float DeltaSeconds, const FVector2f& Force);

	/** Keeps a drop inside the glass: the tube and the bulb */
	void Contain(FBloodDrop& Drop) const;

	/** Puts the drops into the density texture */
	void DrawDensity();

	/** Fills the neighbour grid with the drops' current positions */
	void BuildGrid();

	UPROPERTY(Transient)
	TObjectPtr<UImage> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BarInstance;

	/** Liquid density, a quarter of the picture's size */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> DensityTexture;

	TArray<FBloodDrop> Drops;

	/** Neighbour grid: drop indices per cell */
	TArray<TArray<int32>> Cells;

	TArray<float> Density;

	FVector LastVelocity = FVector::ZeroVector;
	bool bHasLastVelocity = false;

	float LastYaw = 0.0f;
	float TurnSpeed = 0.0f;
};

// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ThreatHUD.generated.h"

class UCanvasPanel;
class UImage;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UTexture2D;

/** The arrow's pictures and where it sits */
USTRUCT(BlueprintType)
struct FThreatArt
{
	GENERATED_BODY()

	/** Boil frames of the arrow, drawn pointing up: white paint, ink lines */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Threat")
	TArray<TObjectPtr<UTexture2D>> Frames;

	/** UI material: Picture, and Fill = how much of the arrow is red, from its foot to its point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Threat")
	TObjectPtr<UMaterialInterface> Material;

	/** On a 1080p screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Threat", meta = (ClampMin = 1))
	float Size = 150.0f;

	/** From the screen edges to the middle of the arrow: sides, top, bottom (the thermometer stands there) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Threat")
	FVector Inset = FVector(110.0f, 110.0f, 230.0f);

	/** Two enemies closer than this on the rim share one arrow, degrees */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Threat", meta = (ClampMin = 0))
	float MergeAngle = 22.0f;
};

/**
 *  Warns about attacks from off screen: an arrow on the rim of the screen points at the enemy
 *  and fills with red while it winds up. Full red = it strikes now.
 *  Enemies in view get no arrow, their own blinking is the warning.
 *  Who is attacking comes from UBloodSubsystem::Threaten.
 */
UCLASS()
class BB_API UThreatHUD : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Makes the arrows. Call once, before it goes on screen */
	void Setup(const FThreatArt& InArt);

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** One arrow and the enemy it follows */
	struct FArrow
	{
		TWeakObjectPtr<const AActor> Source;

		/** Around the screen, clockwise from the top, radians */
		float Angle = 0.0f;

		/** 0 to 1, see FThreat */
		float Charge = 0.0f;

		/** How visible it is: pops in, fades out */
		float Shown = 0.0f;

		bool bWanted = false;
	};

	/** Is this direction in view; if not, OutAngle is where on the rim it points. Local: X forward, Y right, Z up */
	bool IsOffScreen(const FVector& Local, const FVector2D& HalfView, float& OutAngle) const;

	FThreatArt Art;

	TArray<FArrow> Arrows;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Images;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	float Clock = 0.0f;
	float BoilClock = 0.0f;
	int32 BoilFrame = 0;
};

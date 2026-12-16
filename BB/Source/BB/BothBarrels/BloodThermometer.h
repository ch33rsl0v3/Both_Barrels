// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BloodThermometer.generated.h"

class UImage;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 *  The experience bar: a glass thermometer at the bottom centre that fills with blood.
 *  The blood sloshes when the player is thrown around. Built in code, no widget blueprint.
 *  The look is all in BarMaterial; this widget only feeds it the numbers every frame.
 */
UCLASS()
class BB_API UBloodThermometer : public UUserWidget
{
	GENERATED_BODY()

public:

	/** UI material with the parameters Fill, Lag, Wave, Phase, Level, Glow */
	UPROPERTY(EditAnywhere, Category="Thermometer")
	TObjectPtr<UMaterialInterface> BarMaterial;

	/** Size on a 1080p screen */
	UPROPERTY(EditAnywhere, Category="Thermometer")
	FVector2D BarSize = FVector2D(640.0f, 120.0f);

	/** Gap to the bottom edge of the screen */
	UPROPERTY(EditAnywhere, Category="Thermometer")
	float BottomGap = 18.0f;

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BarInstance;
};

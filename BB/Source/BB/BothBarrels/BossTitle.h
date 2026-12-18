// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseMenu.h"
#include "BossTitle.generated.h"

class UTextBlock;
class UImage;

/**
 *  A boss's name across the top of the screen when it shows up: drops in, holds, fades and removes itself.
 *  The game doesn't stop. Built in C++ like the death screen.
 */
UCLASS()
class BB_API UBossTitle : public UUserWidget
{
	GENERATED_BODY()

public:

	void Open(const FMenuArt& Art, const FText& Name);

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Line;

	/** Black bars, top and bottom: for a moment the game is a film */
	UPROPERTY(Transient)
	TObjectPtr<UImage> TopBar;

	UPROPERTY(Transient)
	TObjectPtr<UImage> BottomBar;

	float Age = 0.0f;
};

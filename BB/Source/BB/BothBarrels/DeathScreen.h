// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseMenu.h"
#include "DeathScreen.generated.h"

class ARecoilCharacter;
class UTextBlock;
class UImage;

/**
 *  The last candle went out: the run is over. Shows how high you got, how long you lasted, how many you killed.
 *  A click or any key starts the climb again from the bottom, with nothing kept.
 *  Built in C++ like the pause menu, in its fonts and colours.
 */
UCLASS()
class BB_API UDeathScreen : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Builds the screen. Lines are the numbers of the run, one per row */
	void Open(ARecoilCharacter* InPlayer, const FMenuArt& InArt, const TArray<FText>& Lines);

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** Climbs again, once the screen has been up long enough not to be clicked away by a shot */
	FReply TryRestart();

	UTextBlock* MakeText(const FText& Text, bool bTitleFont, float Size, const FLinearColor& Color);

	/** Real seconds before a click counts */
	float ReadyAfter = 1.2f;

	float Age = 0.0f;

	bool bRestarting = false;

	TWeakObjectPtr<ARecoilCharacter> Player;

	FMenuArt Art;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Veil;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> Rows;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Prompt;
};

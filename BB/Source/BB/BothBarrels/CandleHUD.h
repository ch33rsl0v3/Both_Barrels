// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CandleHUD.generated.h"

class UCanvasPanel;
class UImage;
class UTexture2D;

/** The drawn pictures of the life HUD. All candle layers are drawn on one canvas, so they simply stack */
USTRUCT(BlueprintType)
struct FCandleArt
{
	GENERATED_BODY()

	/** Wax and wick of each candle, left to right. As many candles as pictures here */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	TArray<TObjectPtr<UTexture2D>> Candles;

	/** Optional iron holder with cups, drawn over the candle bottoms. Empty = the candles stand right on the thermometer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	TObjectPtr<UTexture2D> Holder;

	/** Boil frames of the flames: all frames of candle 0, then of candle 1... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	TArray<TObjectPtr<UTexture2D>> Flames;

	/** Boil frames of the smoke out of a wick that just went out, ordered like the flames */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	TArray<TObjectPtr<UTexture2D>> Smokes;

	/** The red ember left on a wick, one per candle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	TArray<TObjectPtr<UTexture2D>> Embers;

	/** Where each flame sits on the canvas, 0 to 1: it grows and shrinks around this point */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	TArray<FVector2D> FlamePivots;

	/** Size of the candle canvas on a 1080p screen */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	FVector2D GroupSize = FVector2D(265.0f, 210.0f);

	/** Bottom middle of the candle canvas, from the bottom middle of the screen: standing on the tube, just right of the bulb */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Candles")
	FVector2D GroupPosition = FVector2D(-107.5f, -86.0f);

	/** Full screen cracks, one per corner: bottom left, top right, top left, bottom right */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hurt")
	TArray<TObjectPtr<UTexture2D>> Cracks;

	/** Red ink creeping in from the screen edges while only one candle burns */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Hurt")
	TObjectPtr<UTexture2D> BloodEdge;
};

/**
 *  Life as candles standing on the blood thermometer. A hit blows one out (smoke, an ember on the wick)
 *  and cracks the screen for a moment from the side the hit came from. A loose flame lights one again.
 *  Built in C++ like the thermometer, no widget blueprint.
 */
UCLASS()
class BB_API UCandleHUD : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Makes the pictures. Call once, before it goes on screen. Shown = how many candles stand (the rest wait for upgrades) */
	void Setup(const FCandleArt& InArt, int32 InLit, int32 InShown);

	/** How many candles stand on the thermometer. A new one appears unlit: light it with SetLit */
	void SetShown(int32 InShown);

	/** How many candles burn now. Going down puffs them out, going up lights them */
	void SetLit(int32 InLit);

	/** A hit: the glass cracks from this corner (0 bottom left, 1 top right, 2 top left, 3 bottom right) */
	void Crack(int32 Corner);

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** A picture filling the candle canvas */
	UImage* AddLayer(UTexture2D* Texture);

	/** A picture filling the screen, it lets the mouse through */
	UImage* AddFullScreen(UTexture2D* Texture, const FLinearColor& Color = FLinearColor::White);

	/** Frame of candle Candle's boil, from pictures ordered candle by candle */
	static UTexture2D* Frame(const TArray<TObjectPtr<UTexture2D>>& Frames, int32 CandleCount, int32 Candle, int32 FrameIndex);

	FCandleArt Art;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Group;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CandleImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> FlameImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> SmokeImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> EmberImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> CrackImages;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Edge;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Flash;

	int32 Lit = 0;
	int32 Shown = 0;

	/** Per candle: seconds since it went out (smoke rises), and since it was lit (the flame pops up) */
	TArray<float> OutAge;
	TArray<float> LitAge;

	/** Per corner: seconds since it cracked, below zero = no crack */
	TArray<float> CrackAge;

	float FlashAge = 10.0f;

	/** Seconds since a candle was lit again: the candles swell and the screen warms for a moment */
	float HealAge = 10.0f;
	float ShakeLeft = 0.0f;
	float Clock = 0.0f;
	float BoilClock = 0.0f;
	int32 BoilFrame = 0;
};

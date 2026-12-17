// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UpgradeScreen.generated.h"

class ARecoilCharacter;
class UImage;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class UTexture2D;

/** One piece of a broken window flying off */
struct FGlassShard
{
	TObjectPtr<UImage> Image;
	FVector2D Velocity;
	float Spin = 0.0f;
};

/**
 *  The level up choice: the game stops, the screen darkens, three stained glass windows hang in the middle.
 *  The one under the mouse lights up and leans forward; a click shatters it into pieces, the others fade, the game goes on.
 *  Built in code, no widget blueprint. The shards are copies of the window, each showing one cell of the same crack pattern.
 */
UCLASS()
class BB_API UUpgradeScreen : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Window size on a 1080p screen */
	UPROPERTY(EditAnywhere, Category="Choice")
	FVector2D CardSize = FVector2D(300.0f, 527.0f);

	/** Gap between the windows */
	UPROPERTY(EditAnywhere, Category="Choice")
	float CardGap = 70.0f;

	/** The level medallion of an upgrade window: its size and where its middle sits on the window, here on the tip of the arch */
	UPROPERTY(EditAnywhere, Category="Choice")
	float RankSize = 88.0f;

	UPROPERTY(EditAnywhere, Category="Choice")
	FVector2D RankCenter = FVector2D(150.0f, 22.0f);

	/** Seconds the glass flies before the game goes on */
	UPROPERTY(EditAnywhere, Category="Choice")
	float BreakTime = 0.7f;

	/** Sets the windows up: the card pictures, their level medallions (none for a new thing) and which pool card each one gives */
	void Open(ARecoilCharacter* InPlayer, UMaterialInterface* InCardMaterial, USoundBase* InBreakSound, const TArray<UTexture2D*>& Pictures, const TArray<UTexture2D*>& RankPictures, const TArray<int32>& InCardIndices);

	/** Takes the window in this slot, as if it was clicked */
	void PickSlot(int32 Window);

protected:

	virtual TSharedRef<SWidget> RebuildWidget() override;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	/** Which window the mouse is on, or INDEX_NONE */
	int32 SlotUnderMouse() const;

	/** Breaks the picked window into shards flying away from where it was hit */
	void Shatter(int32 Window, const FVector2D& HitPoint);

	/** Moves, scales and fades a window together with its medallion */
	void PoseWindow(int32 Window, const FWidgetTransform& Transform, float Opacity);

	TWeakObjectPtr<ARecoilCharacter> Player;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> CardMaterial;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> BreakSound;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Veil;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Cards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CardInstances;

	/** The level medallion of each window, null on a new thing */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Ranks;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> CardPictures;

	/** Keeps the shard images alive */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> ShardImages;

	TArray<FGlassShard> Shards;

	TArray<int32> CardIndices;

	/** How lit each window is, eased */
	TArray<float> Glow;

	/** Real seconds since the click, below zero before it */
	float BrokenTime = -1.0f;

	int32 PickedSlot = INDEX_NONE;

	/** Seconds since the screen opened, for the fade in */
	float OpenTime = 0.0f;
};

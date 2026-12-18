// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Upgrades.h"
#include "UpgradeScreen.generated.h"

class ARecoilCharacter;
class UCanvasPanel;
class UFont;
class UImage;
class UWidget;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class UTexture2D;

/** What all the windows share: their material, the break sound, the plaque fonts and the cost band */
struct FCardStyle
{
	TObjectPtr<UMaterialInterface> Material;
	TObjectPtr<USoundBase> BreakSound;
	TObjectPtr<UFont> TitleFont;
	TObjectPtr<UFont> TextFont;
	TObjectPtr<UTexture2D> CostStrip;
};

/** One piece of a broken window flying off */
struct FGlassShard
{
	TObjectPtr<UWidget> Image;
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

	/** Lizard Tail's Reroll button: its size and how far below the screen centre its middle is */
	UPROPERTY(EditAnywhere, Category="Choice")
	FVector2D RerollSize = FVector2D(300.0f, 92.0f);

	UPROPERTY(EditAnywhere, Category="Choice")
	float RerollDrop = 340.0f;

	/** Seconds the glass flies before the game goes on */
	UPROPERTY(EditAnywhere, Category="Choice")
	float BreakTime = 0.7f;

	/** Where the icon sits on the window picture, in 0..1: left, top, width, height. The round pane of the frames */
	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	FLinearColor IconRect = FLinearColor(0.22539f, 0.19267f, 0.54922f, 0.31244f);

	/** The name: its middle on the window, and its size */
	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	FVector2D NameCenter = FVector2D(150.0f, 392.0f);

	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	int32 NameSize = 29;

	/** The plus and cost lines: the top left corner of their block on the window, its width, and the letters' size */
	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	FVector2D LinesCorner = FVector2D(26.0f, 416.0f);

	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	float LinesWidth = 248.0f;

	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	int32 LinesSize = 14;

	/** The little "mutation" word on the plaque's top right corner */
	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	FVector2D TagCorner = FVector2D(268.0f, 368.0f);

	UPROPERTY(EditAnywhere, Category="Choice|Plaque")
	int32 TagSize = 11;

	/** Sets the windows up: what each one shows and which pool card each one gives */
	void Open(ARecoilCharacter* InPlayer, const FCardStyle& InStyle, const TArray<FCardLook>& Looks, const TArray<int32>& InCardIndices);

	/** Takes the window in this slot, as if it was clicked */
	void PickSlot(int32 Window);

	/** Lizard Tail: shows the Reroll button with this picture, hides it when none are left */
	void SetRerolls(int32 Count, UTexture2D* Picture);

	/** Lizard Tail: the windows drop off and these grow in their place */
	void Reroll(const TArray<FCardLook>& Looks, const TArray<int32>& InCardIndices);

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

	/** Hangs the windows and their medallions side by side around the screen centre */
	void AddWindows(const TArray<FCardLook>& Looks);

	/** The plaque's words of one window, laid over it in a panel of the window's size */
	UCanvasPanel* MakeLabel(const FCardLook& Look, int32 Seed);

	/** A window's material: its frame, its icon, and which crack cell to show (below zero: all of it) */
	UMaterialInstanceDynamic* MakeGlass(int32 Window, float Shard);

	bool IsRerollUnderMouse() const;

	/** Windows the lizard tail dropped: they fall off the screen and are gone */
	void UpdateDropped(float DeltaSeconds);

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

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> CardIcons;

	/** The words of each window, moved with it */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UCanvasPanel>> Labels;

	UPROPERTY(Transient)
	TObjectPtr<UFont> TitleFont;

	UPROPERTY(Transient)
	TObjectPtr<UFont> TextFont;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CostStrip;

	/** Keeps the shard images alive */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> ShardImages;

	TArray<FGlassShard> Shards;

	UPROPERTY(Transient)
	TObjectPtr<UImage> RerollButton;

	float RerollGlow = 0.0f;

	/** Keeps the dropped windows alive while they fall */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UWidget>> DroppedImages;

	TArray<FGlassShard> Dropped;

	/** Real seconds since the last reroll, for the falling windows */
	float DropTime = 0.0f;

	/** Real seconds since these windows were hung, for their drop-in */
	float WindowsTime = 0.0f;

	TArray<int32> CardIndices;

	/** How lit each window is, eased */
	TArray<float> Glow;

	/** Real seconds since the click, below zero before it */
	float BrokenTime = -1.0f;

	int32 PickedSlot = INDEX_NONE;

	/** Seconds since the screen opened, for the fade in */
	float OpenTime = 0.0f;
};

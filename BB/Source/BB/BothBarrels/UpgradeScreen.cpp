// Both Barrels

#include "UpgradeScreen.h"
#include "RecoilCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CrackPattern
{
	// the crack cells: a 3 x 5 grid, each cell's centre jiggled by a fixed hash. The material uses the same numbers
	constexpr int32 Columns = 3;
	constexpr int32 Rows = 5;
	constexpr int32 Count = Columns * Rows;

	FVector2D CellCenter(int32 Index)
	{
		const float HashX = FMath::Frac(FMath::Sin(Index * 12.9898f + 1.3f) * 43758.5453f);
		const float HashY = FMath::Frac(FMath::Sin(Index * 78.233f + 4.1f) * 43758.5453f);
		return FVector2D((Index % Columns + 0.2f + 0.6f * HashX) / Columns, (Index / Columns + 0.2f + 0.6f * HashY) / Rows);
	}
}

TSharedRef<SWidget> UUpgradeScreen::RebuildWidget()
{
	// a full screen canvas: the dark veil, then the windows on top
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		Veil = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Veil"));
		Veil->SetColorAndOpacity(FLinearColor(0.025f, 0.0f, 0.004f, 0.75f));

		UCanvasPanelSlot* VeilSlot = Root->AddChildToCanvas(Veil);
		VeilSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
		VeilSlot->SetOffsets(FMargin(0.0f));
	}

	return Super::RebuildWidget();
}

void UUpgradeScreen::Open(ARecoilCharacter* InPlayer, UMaterialInterface* InCardMaterial, USoundBase* InBreakSound, const TArray<UTexture2D*>& Pictures, const TArray<UTexture2D*>& RankPictures, const TArray<int32>& InCardIndices)
{
	Player = InPlayer;
	CardMaterial = InCardMaterial;
	BreakSound = InBreakSound;
	CardIndices = InCardIndices;
	CardPictures.Reset();

	// make sure the tree exists before we add to it
	TakeWidget();

	AddWindows(Pictures, RankPictures);
}

void UUpgradeScreen::AddWindows(const TArray<UTexture2D*>& Pictures, const TArray<UTexture2D*>& RankPictures)
{
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);

	if (!Root || !CardMaterial)
	{
		return;
	}

	WindowsTime = 0.0f;

	const float Middle = (Pictures.Num() - 1) * 0.5f;

	for (int32 Window = 0; Window < Pictures.Num(); ++Window)
	{
		UImage* Card = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(CardMaterial, this);
		Instance->SetTextureParameterValue(TEXT("Picture"), Pictures[Window]);
		Instance->SetScalarParameterValue(TEXT("Shard"), -1.0f);
		Card->SetBrushFromMaterial(Instance);
		Card->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		// side by side around the screen centre
		UCanvasPanelSlot* CardSlot = Root->AddChildToCanvas(Card);
		CardSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		CardSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		CardSlot->SetSize(CardSize);
		CardSlot->SetPosition(FVector2D((Window - Middle) * (CardSize.X + CardGap), 0.0f));

		Cards.Add(Card);
		CardInstances.Add(Instance);
		CardPictures.Add(Pictures[Window]);
		Glow.Add(0.0f);

		// an upgrade window gets its level medallion on the corner. It turns around the window's centre, so it leans with it
		UImage* Rank = nullptr;

		if (RankPictures.IsValidIndex(Window) && RankPictures[Window])
		{
			Rank = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Rank->SetBrushFromTexture(RankPictures[Window]);
			Rank->SetRenderTransformPivot((CardSize * 0.5f - RankCenter) / RankSize + FVector2D(0.5f));

			UCanvasPanelSlot* RankSlot = Root->AddChildToCanvas(Rank);
			RankSlot->SetAnchors(FAnchors(0.5f, 0.5f));
			RankSlot->SetSize(FVector2D(RankSize));
			RankSlot->SetAlignment(FVector2D(0.5f, 0.5f));
			RankSlot->SetPosition(CardSlot->GetPosition() - CardSize * 0.5f + RankCenter);
		}

		Ranks.Add(Rank);
	}
}

void UUpgradeScreen::SetRerolls(int32 Count, UTexture2D* Picture)
{
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);

	if (!Root)
	{
		return;
	}

	if (Count <= 0 || !Picture)
	{
		if (RerollButton)
		{
			RerollButton->SetVisibility(ESlateVisibility::Collapsed);
		}

		return;
	}

	// a stone plaque under the middle window
	if (!RerollButton)
	{
		RerollButton = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		RerollButton->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		UCanvasPanelSlot* ButtonSlot = Root->AddChildToCanvas(RerollButton);
		ButtonSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		ButtonSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ButtonSlot->SetSize(RerollSize);
		ButtonSlot->SetPosition(FVector2D(0.0f, RerollDrop));
	}

	RerollButton->SetBrushFromTexture(Picture);
	RerollButton->SetVisibility(ESlateVisibility::HitTestInvisible);
}

bool UUpgradeScreen::IsRerollUnderMouse() const
{
	return RerollButton && RerollButton->GetVisibility() != ESlateVisibility::Collapsed && FSlateApplication::IsInitialized()
		&& RerollButton->GetCachedGeometry().IsUnderLocation(FSlateApplication::Get().GetCursorPos());
}

void UUpgradeScreen::Reroll(const TArray<UTexture2D*>& Pictures, const TArray<UTexture2D*>& RankPictures, const TArray<int32>& InCardIndices)
{
	if (PickedSlot != INDEX_NONE)
	{
		return;
	}

	// the old windows come off whole, like a dropped tail, and fall away with their medallions
	for (int32 Window = 0; Window < Cards.Num(); ++Window)
	{
		for (UImage* Image : { Cards[Window].Get(), Ranks[Window].Get() })
		{
			if (!Image)
			{
				continue;
			}

			Image->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

			FGlassShard Piece;
			Piece.Image = Image;
			Piece.Velocity = FVector2D(FMath::FRandRange(-120.0f, 120.0f), FMath::FRandRange(-260.0f, -120.0f));
			Piece.Spin = FMath::FRandRange(-90.0f, 90.0f);
			Dropped.Add(Piece);
			DroppedImages.Add(Image);
		}
	}

	DropTime = 0.0f;

	Cards.Reset();
	CardInstances.Reset();
	CardPictures.Reset();
	Ranks.Reset();
	Glow.Reset();
	CardIndices = InCardIndices;

	// and the new ones drop in from above, like when the screen opened
	AddWindows(Pictures, RankPictures);
}

void UUpgradeScreen::UpdateDropped(float DeltaSeconds)
{
	if (Dropped.Num() == 0)
	{
		return;
	}

	DropTime += DeltaSeconds;

	for (const FGlassShard& Piece : Dropped)
	{
		FWidgetTransform Transform;
		Transform.Translation = Piece.Velocity * DropTime + FVector2D(0.0f, 0.5f * 2600.0f * DropTime * DropTime);
		Transform.Angle = Piece.Spin * DropTime;
		Piece.Image->SetRenderTransform(Transform);
		Piece.Image->SetRenderOpacity(1.0f - FMath::Clamp(DropTime / 0.6f, 0.0f, 1.0f));
	}

	// fallen off the screen: gone
	if (DropTime > 0.7f)
	{
		for (UImage* Image : DroppedImages)
		{
			Image->RemoveFromParent();
		}

		Dropped.Reset();
		DroppedImages.Reset();
	}
}

int32 UUpgradeScreen::SlotUnderMouse() const
{
	if (!FSlateApplication::IsInitialized())
	{
		return INDEX_NONE;
	}

	const FVector2D Mouse = FSlateApplication::Get().GetCursorPos();

	for (int32 Window = 0; Window < Cards.Num(); ++Window)
	{
		if (Cards[Window] && Cards[Window]->GetCachedGeometry().IsUnderLocation(Mouse))
		{
			return Window;
		}
	}

	return INDEX_NONE;
}

FReply UUpgradeScreen::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (PickedSlot == INDEX_NONE && IsRerollUnderMouse())
	{
		if (Player.IsValid())
		{
			Player->RerollOffer();
		}

		return FReply::Handled();
	}

	const int32 Window = SlotUnderMouse();

	if (Window != INDEX_NONE && PickedSlot == INDEX_NONE)
	{
		// where on the window the click was, 0 to 1: the shards fly away from it
		const FGeometry& CardGeometry = Cards[Window]->GetCachedGeometry();
		const FVector2D Local = CardGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()) / CardGeometry.GetLocalSize();

		PickedSlot = Window;

		if (Player.IsValid())
		{
			Player->PickCard(CardIndices[Window]);
		}

		Shatter(Window, Local);
	}

	return FReply::Handled();
}

void UUpgradeScreen::PickSlot(int32 Window)
{
	if (Cards.IsValidIndex(Window) && PickedSlot == INDEX_NONE)
	{
		PickedSlot = Window;

		if (Player.IsValid())
		{
			Player->PickCard(CardIndices[Window]);
		}

		Shatter(Window, FVector2D(0.5f, 0.45f));
	}
}

void UUpgradeScreen::Shatter(int32 Window, const FVector2D& HitPoint)
{
	BrokenTime = 0.0f;

	// the game is paused, so the sound has to be a UI sound to be heard
	if (BreakSound)
	{
		UGameplayStatics::PlaySound2D(this, BreakSound, 1.0f, FMath::FRandRange(0.95f, 1.05f), 0.0f, nullptr, nullptr, true);
	}

	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	const UCanvasPanelSlot* CardSlot = Cast<UCanvasPanelSlot>(Cards[Window]->Slot);

	if (!Root || !CardSlot)
	{
		return;
	}

	// one copy of the window per crack cell, each showing only its own piece
	for (int32 Index = 0; Index < CrackPattern::Count; ++Index)
	{
		UImage* Piece = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(CardMaterial, this);
		Instance->SetTextureParameterValue(TEXT("Picture"), CardPictures[Window]);
		Instance->SetScalarParameterValue(TEXT("Shard"), Index);
		Instance->SetScalarParameterValue(TEXT("Glow"), 1.0f);
		Piece->SetBrushFromMaterial(Instance);

		// spins around the middle of its own piece
		const FVector2D Center = CrackPattern::CellCenter(Index);
		Piece->SetRenderTransformPivot(Center);

		UCanvasPanelSlot* PieceSlot = Root->AddChildToCanvas(Piece);
		PieceSlot->SetAnchors(CardSlot->GetAnchors());
		PieceSlot->SetAlignment(CardSlot->GetAlignment());
		PieceSlot->SetSize(CardSlot->GetSize());
		PieceSlot->SetPosition(CardSlot->GetPosition());

		// away from the click, faster the closer it was
		const FVector2D Away = (Center - HitPoint) * FVector2D(1.0f, CardSize.Y / CardSize.X);
		const float Closeness = 1.0f - FMath::Clamp(Away.Size(), 0.0f, 1.0f);

		FGlassShard Shard;
		Shard.Image = Piece;
		Shard.Velocity = Away.GetSafeNormal() * FMath::FRandRange(350.0f, 700.0f) * (0.6f + Closeness) + FVector2D(0.0f, -250.0f);
		Shard.Spin = FMath::FRandRange(-500.0f, 500.0f);
		Shards.Add(Shard);
		ShardImages.Add(Piece);
	}

	// the medallion falls off as one more piece, spinning around its own middle
	if (UImage* Rank = Ranks[Window])
	{
		Rank->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		FGlassShard Shard;
		Shard.Image = Rank;
		Shard.Velocity = FVector2D(FMath::FRandRange(150.0f, 350.0f), FMath::FRandRange(-550.0f, -400.0f));
		Shard.Spin = FMath::FRandRange(300.0f, 600.0f);
		Shards.Add(Shard);
	}

	Cards[Window]->SetVisibility(ESlateVisibility::Collapsed);
}

void UUpgradeScreen::PoseWindow(int32 Window, const FWidgetTransform& Transform, float Opacity)
{
	Cards[Window]->SetRenderTransform(Transform);
	Cards[Window]->SetRenderOpacity(Opacity);

	if (UImage* Rank = Ranks[Window])
	{
		Rank->SetRenderTransform(Transform);
		Rank->SetRenderOpacity(Opacity);
	}
}

void UUpgradeScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// the game is paused but widgets still tick in real time
	OpenTime += InDeltaTime;
	WindowsTime += InDeltaTime;
	const float Appear = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Clamp(OpenTime / 0.25f, 0.0f, 1.0f), 2.0f);

	UpdateDropped(InDeltaTime);

	if (PickedSlot == INDEX_NONE)
	{
		Veil->SetRenderOpacity(Appear);

		// the window under the mouse lights up and leans out
		const int32 Hovered = SlotUnderMouse();

		for (int32 Window = 0; Window < Cards.Num(); ++Window)
		{
			Glow[Window] = FMath::FInterpTo(Glow[Window], Window == Hovered ? 1.0f : 0.0f, InDeltaTime, 14.0f);
			CardInstances[Window]->SetScalarParameterValue(TEXT("Glow"), Glow[Window]);

			// drop in from slightly above, one after the other
			const float Own = FMath::Clamp((WindowsTime - Window * 0.06f) / 0.3f, 0.0f, 1.0f);
			const float Drop = FMath::InterpEaseOut(1.0f, 0.0f, Own, 3.0f);

			FWidgetTransform Transform;
			Transform.Scale = FVector2D(1.0f + 0.06f * Glow[Window]);
			Transform.Translation = FVector2D(0.0f, -14.0f * Glow[Window] - 60.0f * Drop);
			PoseWindow(Window, Transform, Own);
		}

		// the Reroll plaque lights up and grows a little under the mouse, like the windows
		if (RerollButton)
		{
			RerollGlow = FMath::FInterpTo(RerollGlow, IsRerollUnderMouse() ? 1.0f : 0.0f, InDeltaTime, 14.0f);

			const float Light = 0.8f + 0.4f * RerollGlow;
			RerollButton->SetColorAndOpacity(FLinearColor(Light, Light, Light, 1.0f));
			RerollButton->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(1.0f + 0.06f * RerollGlow), FVector2D::ZeroVector, 0.0f));
			RerollButton->SetRenderOpacity(Appear);
		}

		return;
	}

	if (BrokenTime < 0.0f)
	{
		return;
	}

	BrokenTime += InDeltaTime;
	const float Gone = FMath::Clamp(BrokenTime / BreakTime, 0.0f, 1.0f);

	// the other windows fade and sink, the veil lifts
	for (int32 Window = 0; Window < Cards.Num(); ++Window)
	{
		if (Window != PickedSlot)
		{
			const float Fade = FMath::Clamp(BrokenTime / 0.3f, 0.0f, 1.0f);

			FWidgetTransform Transform;
			Transform.Scale = FVector2D(1.0f - 0.08f * Fade);
			Transform.Translation = FVector2D(0.0f, 40.0f * Fade * Fade);
			PoseWindow(Window, Transform, 1.0f - Fade);
		}
	}

	Veil->SetRenderOpacity(1.0f - FMath::SmoothStep(0.3f, 1.0f, Gone));

	if (RerollButton)
	{
		RerollButton->SetRenderOpacity(1.0f - FMath::Clamp(BrokenTime / 0.3f, 0.0f, 1.0f));
	}

	// the shards fly and fall
	for (const FGlassShard& Shard : Shards)
	{
		FWidgetTransform Transform;
		Transform.Translation = Shard.Velocity * BrokenTime + FVector2D(0.0f, 0.5f * 2600.0f * BrokenTime * BrokenTime);
		Transform.Angle = Shard.Spin * BrokenTime;
		Transform.Scale = FVector2D(1.0f + 0.15f * Gone);
		Shard.Image->SetRenderTransform(Transform);
		Shard.Image->SetRenderOpacity(1.0f - FMath::SmoothStep(0.55f, 1.0f, Gone));
	}

	if (Gone >= 1.0f)
	{
		BrokenTime = -100.0f;

		if (Player.IsValid())
		{
			Player->FinishChoice();
		}
	}
}

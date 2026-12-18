// Both Barrels

#include "UpgradeScreen.h"
#include "RecoilCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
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

void UUpgradeScreen::Open(ARecoilCharacter* InPlayer, const FCardStyle& InStyle, const TArray<FCardLook>& Looks, const TArray<int32>& InCardIndices)
{
	Player = InPlayer;
	CardMaterial = InStyle.Material;
	BreakSound = InStyle.BreakSound;
	TitleFont = InStyle.TitleFont;
	TextFont = InStyle.TextFont;
	CostStrip = InStyle.CostStrip;
	CardIndices = InCardIndices;
	CardPictures.Reset();

	// make sure the tree exists before we add to it
	TakeWidget();

	AddWindows(Looks);
}

UMaterialInstanceDynamic* UUpgradeScreen::MakeGlass(int32 Window, float Shard)
{
	UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(CardMaterial, this);
	Instance->SetTextureParameterValue(TEXT("Picture"), CardPictures[Window]);
	Instance->SetScalarParameterValue(TEXT("Shard"), Shard);

	// the icon is painted into the round pane by the material, so it breaks with the glass
	if (UTexture2D* Icon = CardIcons[Window])
	{
		Instance->SetTextureParameterValue(TEXT("Icon"), Icon);
		Instance->SetVectorParameterValue(TEXT("IconRect"), IconRect);
		Instance->SetScalarParameterValue(TEXT("IconOn"), 1.0f);
	}

	return Instance;
}

UCanvasPanel* UUpgradeScreen::MakeLabel(const FCardLook& Look, int32 Seed)
{
	FRandomStream Random(Seed);
	const FLinearColor Bone(0.79f, 0.70f, 0.52f);
	const FLinearColor Red(0.77f, 0.016f, 0.012f);

	UCanvasPanel* Label = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Label->SetVisibility(ESlateVisibility::HitTestInvisible);
	Label->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	auto Words = [this](const FText& Text, UFont* Font, int32 Size, const FLinearColor& Color) -> UTextBlock*
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(Text);
		Block->SetFont(FSlateFontInfo(Font, Size));
		Block->SetColorAndOpacity(FSlateColor(Color));
		return Block;
	};

	// the name, big and centred, leaning a hair like the rest of the hand-drawn UI
	UTextBlock* Name = Words(Look.Name, TitleFont, NameSize, Bone);
	Name->SetJustification(ETextJustify::Center);
	Name->SetRenderTransformAngle(Random.FRandRange(-1.5f, 1.5f));

	UCanvasPanelSlot* NameSlot = Label->AddChildToCanvas(Name);
	NameSlot->SetAutoSize(true);
	NameSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	NameSlot->SetPosition(NameCenter);

	// what it gives, and under it what it costs (if anything): red on an ink band
	UVerticalBox* Lines = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Lines->SetRenderTransformAngle(-0.8f);

	UTextBlock* Plus = Words(FText::FromString(TEXT("+ ") + Look.Plus.ToString()), TextFont, LinesSize, Bone);
	Plus->SetAutoWrapText(true);
	Lines->AddChildToVerticalBox(Plus);

	if (!Look.Cost.IsEmpty())
	{
		UBorder* Band = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Band->SetPadding(FMargin(6.0f, 2.0f, 14.0f, 3.0f));

		if (CostStrip)
		{
			Band->SetBrushFromTexture(CostStrip);
		}
		else
		{
			Band->SetBrushColor(FLinearColor(0.002f, 0.0f, 0.001f, 1.0f));
		}

		UTextBlock* Cost = Words(FText::FromString(TEXT("- ") + Look.Cost.ToString()), TextFont, LinesSize, Red);
		Cost->SetAutoWrapText(true);
		Band->SetContent(Cost);

		UVerticalBoxSlot* BandSlot = Lines->AddChildToVerticalBox(Band);
		BandSlot->SetPadding(FMargin(-6.0f, 4.0f, 0.0f, 0.0f));
	}

	UCanvasPanelSlot* LinesSlot = Label->AddChildToCanvas(Lines);
	LinesSlot->SetPosition(LinesCorner);
	LinesSlot->SetSize(FVector2D(LinesWidth, CardSize.Y - LinesCorner.Y - 10.0f));

	if (Look.bMutation)
	{
		UTextBlock* Tag = Words(NSLOCTEXT("BB", "MutationTag", "mutation"), TextFont, TagSize, FLinearColor(0.79f, 0.1f, 0.08f));
		Tag->SetRenderTransformAngle(4.0f);

		UCanvasPanelSlot* TagSlot = Label->AddChildToCanvas(Tag);
		TagSlot->SetAutoSize(true);
		TagSlot->SetAlignment(FVector2D(1.0f, 0.0f));
		TagSlot->SetPosition(TagCorner);
	}

	return Label;
}

void UUpgradeScreen::AddWindows(const TArray<FCardLook>& Looks)
{
	UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget);

	if (!Root || !CardMaterial)
	{
		return;
	}

	WindowsTime = 0.0f;

	const float Middle = (Looks.Num() - 1) * 0.5f;

	for (int32 Window = 0; Window < Looks.Num(); ++Window)
	{
		CardPictures.Add(Looks[Window].Frame);
		CardIcons.Add(Looks[Window].Icon);

		UImage* Card = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		UMaterialInstanceDynamic* Instance = MakeGlass(Cards.Num(), -1.0f);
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
		Glow.Add(0.0f);

		// the words go over the window in a panel of its size, so they lean and grow with it
		UCanvasPanel* Label = MakeLabel(Looks[Window], CardIndices.IsValidIndex(Window) ? CardIndices[Window] : Window);
		UCanvasPanelSlot* LabelSlot = Root->AddChildToCanvas(Label);
		LabelSlot->SetAnchors(CardSlot->GetAnchors());
		LabelSlot->SetAlignment(CardSlot->GetAlignment());
		LabelSlot->SetSize(CardSize);
		LabelSlot->SetPosition(CardSlot->GetPosition());
		Labels.Add(Label);

		// an upgrade window gets its level medallion on the corner. It turns around the window's centre, so it leans with it
		UImage* Rank = nullptr;

		if (Looks[Window].Rank)
		{
			Rank = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Rank->SetBrushFromTexture(Looks[Window].Rank);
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

void UUpgradeScreen::Reroll(const TArray<FCardLook>& Looks, const TArray<int32>& InCardIndices)
{
	if (PickedSlot != INDEX_NONE)
	{
		return;
	}

	// windows of a reroll a moment ago that are still falling go at once: the fall restarts for the new ones
	for (UWidget* Image : DroppedImages)
	{
		if (Image)
		{
			Image->RemoveFromParent();
		}
	}

	Dropped.Reset();
	DroppedImages.Reset();

	// the old windows come off whole, like a dropped tail, and fall away with their medallions
	for (int32 Window = 0; Window < Cards.Num(); ++Window)
	{
		for (UWidget* Image : { static_cast<UWidget*>(Cards[Window].Get()), static_cast<UWidget*>(Ranks[Window].Get()), static_cast<UWidget*>(Labels[Window].Get()) })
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
	CardIcons.Reset();
	Labels.Reset();
	Ranks.Reset();
	Glow.Reset();
	CardIndices = InCardIndices;

	// and the new ones drop in from above, like when the screen opened
	AddWindows(Looks);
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
		for (UWidget* Image : DroppedImages)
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
		UMaterialInstanceDynamic* Instance = MakeGlass(Window, Index);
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

	// the words were on the glass: they go with it, in a blink
	Labels[Window]->SetVisibility(ESlateVisibility::Collapsed);
}

void UUpgradeScreen::PoseWindow(int32 Window, const FWidgetTransform& Transform, float Opacity)
{
	Cards[Window]->SetRenderTransform(Transform);
	Cards[Window]->SetRenderOpacity(Opacity);
	Labels[Window]->SetRenderTransform(Transform);
	Labels[Window]->SetRenderOpacity(Opacity);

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

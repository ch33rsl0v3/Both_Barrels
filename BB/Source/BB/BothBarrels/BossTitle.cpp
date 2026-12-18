// Both Barrels

#include "BossTitle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"

namespace TitleLook
{
	const FLinearColor Bone = FLinearColor::FromSRGBColor(FColor(237, 222, 194));
	const FLinearColor Blood = FLinearColor::FromSRGBColor(FColor(214, 44, 34));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(20, 16, 14));

	// drops in, holds, fades
	constexpr float InTime = 0.35f;
	constexpr float HoldTime = 2.4f;
	constexpr float OutTime = 0.9f;
	constexpr float Drop = 40.0f;

	// the film bars: part of the screen height each, they slide in and out a bit slower than the name
	constexpr float BarHeight = 0.09f;
	constexpr float BarOutStart = 1.6f;
}

void UBossTitle::Open(const FMenuArt& Art, const FText& Name)
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// the bars first, so the name is drawn over them
	auto MakeBar = [this, Root](float Top)
	{
		UImage* Bar = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Bar->SetColorAndOpacity(TitleLook::Ink);
		UCanvasPanelSlot* BarSlot = Root->AddChildToCanvas(Bar);
		BarSlot->SetAnchors(FAnchors(0.0f, Top, 1.0f, Top + TitleLook::BarHeight));
		BarSlot->SetOffsets(FMargin(0.0f));
		return Bar;
	};

	TopBar = MakeBar(0.0f);
	BottomBar = MakeBar(1.0f - TitleLook::BarHeight);

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
	// low on the screen: the boss comes in through the window above, the name must not cover it
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.6f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ColumnSlot->SetPosition(FVector2D::ZeroVector);
	ColumnSlot->SetAutoSize(true);

	auto MakeText = [this, &Art](const FText& Text, UFont* Font, float Size, const FLinearColor& Color)
	{
		UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetText(Text);

		if (Font)
		{
			FSlateFontInfo Info(Font, Size);
			// a thick ink rim: the name sits over red glass, red letters alone would sink into it
			Info.OutlineSettings.OutlineSize = Size >= 60.0f ? 8 : 4;
			Info.OutlineSettings.OutlineColor = TitleLook::Ink;
			Block->SetFont(Info);
		}

		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetShadowOffset(FVector2D(2.0f, 3.0f));
		Block->SetShadowColorAndOpacity(FLinearColor(TitleLook::Ink.R, TitleLook::Ink.G, TitleLook::Ink.B, 0.85f));
		return Block;
	};

	Line = MakeText(NSLOCTEXT("BossTitle", "Line", "the glass breaks"), Art.TextFont, 42.0f, TitleLook::Bone);
	Title = MakeText(Name, Art.TitleFont, 130.0f, TitleLook::Bone);
	Column->AddChildToVerticalBox(Line)->SetHorizontalAlignment(HAlign_Center);
	Column->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);

	Title->SetRenderOpacity(0.0f);
	Line->SetRenderOpacity(0.0f);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBossTitle::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace TitleLook;

	Super::NativeTick(MyGeometry, InDeltaTime);

	Age += InDeltaTime;

	const float In = FMath::Clamp(Age / InTime, 0.0f, 1.0f);
	const float Out = FMath::Clamp((Age - InTime - HoldTime) / OutTime, 0.0f, 1.0f);
	const float TextOpacity = In * (1.0f - Out);
	SetRenderOpacity(1.0f);

	if (Title)
	{
		Title->SetRenderTranslation(FVector2D(0.0f, -Drop * (1.0f - FMath::InterpEaseOut(0.0f, 1.0f, In, 3.0f))));
		Title->SetRenderOpacity(TextOpacity);
	}

	if (Line)
	{
		Line->SetRenderOpacity(TextOpacity);
	}

	// the bars slide in from the edges and leave before the name does, when the fight is already on
	const float BarIn = FMath::InterpEaseOut(0.0f, 1.0f, In, 2.0f);
	const float BarOut = FMath::InterpEaseIn(0.0f, 1.0f, FMath::Clamp((Age - BarOutStart) / 0.6f, 0.0f, 1.0f), 2.0f);
	const float Shown = BarIn * (1.0f - BarOut);
	const float Height = MyGeometry.GetLocalSize().Y * TitleLook::BarHeight;

	if (TopBar)
	{
		TopBar->SetRenderTranslation(FVector2D(0.0f, -Height * (1.0f - Shown)));
	}

	if (BottomBar)
	{
		BottomBar->SetRenderTranslation(FVector2D(0.0f, Height * (1.0f - Shown)));
	}

	if (Out >= 1.0f)
	{
		RemoveFromParent();
	}
}

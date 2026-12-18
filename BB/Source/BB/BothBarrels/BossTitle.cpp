// Both Barrels

#include "BossTitle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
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
}

void UBossTitle::Open(const FMenuArt& Art, const FText& Name)
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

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

	SetRenderOpacity(0.0f);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UBossTitle::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace TitleLook;

	Super::NativeTick(MyGeometry, InDeltaTime);

	Age += InDeltaTime;

	const float In = FMath::Clamp(Age / InTime, 0.0f, 1.0f);
	const float Out = FMath::Clamp((Age - InTime - HoldTime) / OutTime, 0.0f, 1.0f);
	SetRenderOpacity(In * (1.0f - Out));

	if (Title)
	{
		Title->SetRenderTranslation(FVector2D(0.0f, -Drop * (1.0f - FMath::InterpEaseOut(0.0f, 1.0f, In, 3.0f))));
	}

	if (Out >= 1.0f)
	{
		RemoveFromParent();
	}
}

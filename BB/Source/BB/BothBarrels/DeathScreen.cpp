// Both Barrels

#include "DeathScreen.h"
#include "RecoilCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"

namespace DeathLook
{
	// the same paper, blood and ink as the pause menu
	const FLinearColor Bone = FLinearColor::FromSRGBColor(FColor(237, 222, 194));
	const FLinearColor Blood = FLinearColor::FromSRGBColor(FColor(214, 44, 34));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(20, 16, 14));

	// the veil darkens in, the title drops in, the numbers follow one by one
	constexpr float VeilTime = 0.8f;
	constexpr float RowDelay = 0.25f;
}

void UDeathScreen::Open(ARecoilCharacter* InPlayer, const FMenuArt& InArt, const TArray<FText>& Lines)
{
	Player = InPlayer;
	Art = InArt;

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	Veil = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Veil"));
	Veil->SetColorAndOpacity(FLinearColor(0.06f, 0.0f, 0.005f, 1.0f));
	Veil->SetRenderOpacity(0.0f);

	UCanvasPanelSlot* VeilSlot = Root->AddChildToCanvas(Veil);
	VeilSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	VeilSlot->SetOffsets(FMargin(0.0f));

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	UCanvasPanelSlot* ColumnSlot = Root->AddChildToCanvas(Column);
	ColumnSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	ColumnSlot->SetAlignment(FVector2D(0.5f, 0.5f));
	ColumnSlot->SetAutoSize(true);

	Title = MakeText(NSLOCTEXT("DeathScreen", "Title", "Snuffed Out"), true, 140.0f, DeathLook::Blood);
	Title->SetRenderOpacity(0.0f);
	Column->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);
	Column->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>())->SetPadding(FMargin(0.0f, 16.0f));

	for (const FText& Line : Lines)
	{
		UTextBlock* Row = MakeText(Line, false, 40.0f, DeathLook::Bone);
		Row->SetRenderOpacity(0.0f);
		Column->AddChildToVerticalBox(Row)->SetHorizontalAlignment(HAlign_Center);
		Rows.Add(Row);
	}

	Column->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>())->SetPadding(FMargin(0.0f, 24.0f));

	Prompt = MakeText(NSLOCTEXT("DeathScreen", "Prompt", "click to climb again"), false, 30.0f, DeathLook::Blood);
	Prompt->SetRenderOpacity(0.0f);
	Column->AddChildToVerticalBox(Prompt)->SetHorizontalAlignment(HAlign_Center);

	// keys and clicks come to us
	SetIsFocusable(true);
}

UTextBlock* UDeathScreen::MakeText(const FText& Text, bool bTitleFont, float Size, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);

	if (UFont* Font = bTitleFont ? Art.TitleFont : Art.TextFont)
	{
		FSlateFontInfo Info(Font, Size);
		Info.OutlineSettings.OutlineSize = Size >= 60.0f ? 4 : 2;
		Info.OutlineSettings.OutlineColor = DeathLook::Ink;
		Block->SetFont(Info);
	}

	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(2.0f, 3.0f));
	Block->SetShadowColorAndOpacity(FLinearColor(DeathLook::Ink.R, DeathLook::Ink.G, DeathLook::Ink.B, 0.85f));

	return Block;
}

void UDeathScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace DeathLook;

	Super::NativeTick(MyGeometry, InDeltaTime);

	// real time: the world below is still in slow motion
	Age += FMath::Min(InDeltaTime, 0.1f);

	Veil->SetRenderOpacity(0.78f * FMath::Clamp(Age / VeilTime, 0.0f, 1.0f));

	// the title drops in from above and lands with a little bounce
	const float TitleT = FMath::Clamp((Age - 0.2f) / 0.35f, 0.0f, 1.0f);
	Title->SetRenderOpacity(TitleT);
	Title->SetRenderTranslation(FVector2D(0.0f, -60.0f * (1.0f - FMath::InterpEaseOut(0.0f, 1.0f, TitleT, 3.0f))));
	Title->SetRenderTransformAngle(-3.0f * (1.0f - TitleT) - 2.0f);

	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		Rows[Index]->SetRenderOpacity(FMath::Clamp((Age - 0.6f - Index * RowDelay) / 0.2f, 0.0f, 1.0f));
	}

	// the prompt shows when a click counts, and breathes
	Prompt->SetRenderOpacity(Age >= ReadyAfter ? 0.6f + 0.4f * FMath::Sin((Age - ReadyAfter) * 3.0f) : 0.0f);
}

FReply UDeathScreen::TryRestart()
{
	if (Age < ReadyAfter || bRestarting)
	{
		return FReply::Handled();
	}

	bRestarting = true;

	if (ARecoilCharacter* Owner = Player.Get())
	{
		Owner->RestartRun();
	}

	return FReply::Handled();
}

FReply UDeathScreen::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return TryRestart();
}

FReply UDeathScreen::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	return TryRestart();
}

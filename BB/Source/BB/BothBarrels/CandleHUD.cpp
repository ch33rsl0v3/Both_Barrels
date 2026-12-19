// Both Barrels

#include "CandleHUD.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"

namespace
{
	/** Sets a full-screen layer's opacity; an invisible one is taken out of drawing altogether */
	void Fade(UWidget* Layer, float Opacity)
	{
		Layer->SetRenderOpacity(Opacity);

		const ESlateVisibility Wanted = Opacity > 0.001f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;

		if (Layer->GetVisibility() != Wanted)
		{
			Layer->SetVisibility(Wanted);
		}
	}
}

namespace CandleFeel
{
	// a blown out candle: the smoke rises this far and fades in this long
	constexpr float SmokeRise = 70.0f;
	constexpr float SmokeLife = 1.4f;

	// a crack holds, then fades
	constexpr float CrackHold = 0.25f;
	constexpr float CrackFade = 0.8f;

	// the white flash of a hit
	constexpr float FlashLife = 0.14f;
	constexpr float FlashStrength = 0.35f;

	// the candles jump when you get hit
	constexpr float ShakeTime = 0.3f;
	constexpr float ShakeSize = 6.0f;

	// a candle lit again: the whole group swells, a warm flash over the screen
	constexpr float HealTime = 0.45f;
	constexpr float HealSwell = 0.35f;
	constexpr float HealFlash = 0.22f;

	// the drawn lines boil like the crosshair, the flames a bit faster
	constexpr float BoilInterval = 0.09f;
}

void UCandleHUD::Setup(const FCandleArt& InArt, int32 InLit, int32 InShown)
{
	Art = InArt;

	const int32 Count = Art.Candles.Num();
	Shown = FMath::Clamp(InShown, 0, Count);
	Lit = FMath::Clamp(InLit, 0, Shown);

	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// screen layers first, under the candles: the cracks, the red edge, the flash
	for (int32 Corner = 0; Corner < Art.Cracks.Num(); ++Corner)
	{
		UImage* CrackImage = AddFullScreen(Art.Cracks[Corner]);
		Fade(CrackImage, 0.0f);
		CrackImages.Add(CrackImage);
		CrackAge.Add(-1.0f);
	}

	Edge = AddFullScreen(Art.BloodEdge);
	Fade(Edge, 0.0f);

	Flash = AddFullScreen(nullptr, FLinearColor(1.0f, 0.97f, 0.9f, 1.0f));
	Fade(Flash, 0.0f);

	// the candle canvas stands on the thermometer: bottom middle of the screen, moved left onto the start of the tube
	Group = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Candles"));
	Group->SetVisibility(ESlateVisibility::HitTestInvisible);

	UCanvasPanelSlot* GroupSlot = Root->AddChildToCanvas(Group);
	GroupSlot->SetAnchors(FAnchors(0.5f, 1.0f));
	GroupSlot->SetAlignment(FVector2D(0.5f, 1.0f));
	GroupSlot->SetPosition(Art.GroupPosition);
	GroupSlot->SetSize(Art.GroupSize);

	// it swells up from where the candles stand
	Group->SetRenderTransformPivot(FVector2D(0.5f, 1.0f));

	// wax, then the holder's cups over the bottoms, then what burns on the wicks
	for (int32 Index = 0; Index < Count; ++Index)
	{
		UImage* Wax = AddLayer(Art.Candles[Index]);
		Wax->SetVisibility(Index < Shown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		CandleImages.Add(Wax);
	}

	if (Art.Holder)
	{
		AddLayer(Art.Holder);
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		UImage* Smoke = AddLayer(Frame(Art.Smokes, Count, Index, 0));
		Smoke->SetRenderOpacity(0.0f);
		SmokeImages.Add(Smoke);

		UImage* Ember = AddLayer(Art.Embers.IsValidIndex(Index) ? Art.Embers[Index].Get() : nullptr);
		Ember->SetVisibility(Index < Lit || Index >= Shown ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
		EmberImages.Add(Ember);

		UImage* FlameImage = AddLayer(Frame(Art.Flames, Count, Index, 0));
		FlameImage->SetRenderTransformPivot(Art.FlamePivots.IsValidIndex(Index) ? Art.FlamePivots[Index] : FVector2D(0.5f, 0.5f));
		FlameImage->SetVisibility(Index < Lit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		FlameImages.Add(FlameImage);

		OutAge.Add(100.0f);
		LitAge.Add(100.0f);
	}
}

UImage* UCandleHUD::AddLayer(UTexture2D* Texture)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());

	if (Texture)
	{
		Image->SetBrushFromTexture(Texture);
	}

	Image->SetVisibility(ESlateVisibility::HitTestInvisible);

	UCanvasPanelSlot* LayerSlot = Group->AddChildToCanvas(Image);
	LayerSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	LayerSlot->SetOffsets(FMargin(0.0f));

	return Image;
}

UImage* UCandleHUD::AddFullScreen(UTexture2D* Texture, const FLinearColor& Color)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());

	if (Texture)
	{
		Image->SetBrushFromTexture(Texture);
	}

	Image->SetColorAndOpacity(Color);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);

	UCanvasPanelSlot* ScreenSlot = Root->AddChildToCanvas(Image);
	ScreenSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	ScreenSlot->SetOffsets(FMargin(0.0f));

	return Image;
}

UTexture2D* UCandleHUD::Frame(const TArray<TObjectPtr<UTexture2D>>& Frames, int32 CandleCount, int32 Candle, int32 FrameIndex)
{
	const int32 PerCandle = CandleCount > 0 ? Frames.Num() / CandleCount : 0;

	if (PerCandle <= 0)
	{
		return nullptr;
	}

	return Frames[Candle * PerCandle + FrameIndex % PerCandle].Get();
}

void UCandleHUD::SetShown(int32 InShown)
{
	InShown = FMath::Clamp(InShown, 0, CandleImages.Num());

	for (int32 Index = 0; Index < CandleImages.Num(); ++Index)
	{
		const bool bStands = Index < InShown;
		CandleImages[Index]->SetVisibility(bStands ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

		if (!bStands)
		{
			FlameImages[Index]->SetVisibility(ESlateVisibility::Hidden);
			EmberImages[Index]->SetVisibility(ESlateVisibility::Hidden);
			SmokeImages[Index]->SetRenderOpacity(0.0f);
		}
		else if (Index >= Shown)
		{
			// a new candle: it stands there cold, with a dark wick, until it is lit
			EmberImages[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}

	Shown = InShown;
	Lit = FMath::Min(Lit, Shown);
	ShakeLeft = CandleFeel::ShakeTime;
}

void UCandleHUD::SetLit(int32 InLit)
{
	InLit = FMath::Clamp(InLit, 0, Shown);

	if (InLit > Lit)
	{
		HealAge = 0.0f;
	}

	for (int32 Index = 0; Index < Shown; ++Index)
	{
		const bool bWas = Index < Lit;
		const bool bNow = Index < InLit;

		if (bWas && !bNow)
		{
			// puffed out: the flame goes, smoke curls up off the wick, an ember stays
			OutAge[Index] = 0.0f;
			FlameImages[Index]->SetVisibility(ESlateVisibility::Hidden);
			EmberImages[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (!bWas && bNow)
		{
			// lit again: the flame pops up out of the ember
			LitAge[Index] = 0.0f;
			OutAge[Index] = 100.0f;
			FlameImages[Index]->SetVisibility(ESlateVisibility::HitTestInvisible);
			EmberImages[Index]->SetVisibility(ESlateVisibility::Hidden);
			SmokeImages[Index]->SetRenderOpacity(0.0f);
		}
	}

	Lit = InLit;
}

void UCandleHUD::Crack(int32 Corner)
{
	if (CrackAge.IsValidIndex(Corner))
	{
		CrackAge[Corner] = 0.0f;
	}

	FlashAge = 0.0f;
	HealAge = 10.0f;
	ShakeLeft = CandleFeel::ShakeTime;
}

void UCandleHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace CandleFeel;

	Super::NativeTick(MyGeometry, InDeltaTime);

	// widget time is real time: the hit stop slow-mo doesn't freeze the HUD
	const float DeltaSeconds = FMath::Min(InDeltaTime, 0.1f);
	Clock += DeltaSeconds;

	const int32 Count = FlameImages.Num();

	// boil: every line redrawn a little differently a few times a second
	BoilClock += DeltaSeconds;

	if (BoilClock >= BoilInterval)
	{
		BoilClock = 0.0f;
		++BoilFrame;

		for (int32 Index = 0; Index < Count; ++Index)
		{
			// each candle on its own beat, so they don't flicker in step
			if (UTexture2D* Texture = Frame(Art.Flames, Count, Index, BoilFrame + Index * 2))
			{
				FlameImages[Index]->SetBrushFromTexture(Texture);
			}

			if (UTexture2D* Texture = Frame(Art.Smokes, Count, Index, BoilFrame / 2 + Index))
			{
				SmokeImages[Index]->SetBrushFromTexture(Texture);
			}
		}
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		// a flame that was just lit grows past full and settles; the last candle trembles
		LitAge[Index] += DeltaSeconds;
		const float Pop = LitAge[Index] < 0.35f ? FMath::Sin(FMath::Min(LitAge[Index] / 0.35f, 1.0f) * PI * 0.75f) / FMath::Sin(PI * 0.75f) : 1.0f;
		const float Tremble = Lit == 1 ? 0.12f * FMath::Sin(Clock * 31.0f + Index) * FMath::Sin(Clock * 7.0f) : 0.04f * FMath::Sin(Clock * 13.0f + Index * 2.1f);
		FlameImages[Index]->SetRenderScale(FVector2D(Pop * (1.0f - Tremble * 0.5f), Pop * (1.0f + Tremble)));

		// smoke rises off a dead wick and thins out
		OutAge[Index] += DeltaSeconds;
		const float SmokeT = OutAge[Index] / SmokeLife;

		if (SmokeT <= 1.0f)
		{
			SmokeImages[Index]->SetRenderOpacity(FMath::Sin(FMath::Min(SmokeT * 4.0f, 1.0f) * HALF_PI) * (1.0f - SmokeT));
			SmokeImages[Index]->SetRenderTranslation(FVector2D(0.0f, -SmokeRise * SmokeT));
		}
		else
		{
			SmokeImages[Index]->SetRenderOpacity(0.0f);
		}

		// the ember breathes
		EmberImages[Index]->SetRenderOpacity(0.65f + 0.35f * FMath::Sin(Clock * 3.0f + Index));
	}

	// cracks: sharp at once, then they fade
	for (int32 Corner = 0; Corner < CrackImages.Num(); ++Corner)
	{
		if (CrackAge[Corner] < 0.0f)
		{
			continue;
		}

		CrackAge[Corner] += DeltaSeconds;
		const float Gone = FMath::Clamp((CrackAge[Corner] - CrackHold) / CrackFade, 0.0f, 1.0f);
		Fade(CrackImages[Corner], 1.0f - Gone);

		if (Gone >= 1.0f)
		{
			CrackAge[Corner] = -1.0f;
		}
	}

	FlashAge += DeltaSeconds;
	HealAge += DeltaSeconds;

	// one flash layer for both: white for a hit, candle gold for a healed candle
	const float Heal = HealAge < HealTime ? 1.0f - HealAge / HealTime : 0.0f;
	Flash->SetColorAndOpacity(Heal > 0.0f ? FLinearColor(1.0f, 0.45f, 0.06f) : FLinearColor(1.0f, 0.97f, 0.9f));
	Fade(Flash, FlashAge < FlashLife ? FlashStrength * (1.0f - FlashAge / FlashLife) : HealFlash * Heal);
	Group->SetRenderScale(FVector2D(1.0f + HealSwell * FMath::Sin(Heal * PI)));

	// one candle left: the edges go red and pulse like a heartbeat
	const float Beat = FMath::Pow(FMath::Abs(FMath::Sin(Clock * 2.6f)), 6.0f);
	Fade(Edge, Lit == 1 ? 0.55f + 0.3f * Beat : (Lit == 0 ? 0.9f : 0.0f));

	// the candles jump on a hit
	if (ShakeLeft > 0.0f)
	{
		ShakeLeft -= DeltaSeconds;
		const float Size = ShakeSize * FMath::Max(ShakeLeft, 0.0f) / ShakeTime;
		Group->SetRenderTranslation(FVector2D(FMath::FRandRange(-Size, Size), FMath::FRandRange(-Size, Size)));
	}
	else
	{
		Group->SetRenderTranslation(FVector2D::ZeroVector);
	}
}

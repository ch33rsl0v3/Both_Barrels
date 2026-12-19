// Both Barrels

#include "ThreatHUD.h"
#include "BloodSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace ThreatFeel
{
	// two skulls attack at once, the rest are shots in flight
	constexpr int32 MaxArrows = 5;

	constexpr float InTime = 0.08f;
	constexpr float OutTime = 0.18f;

	// an enemy this close to the edge of the view, as a share of it, still counts as seen
	constexpr float ViewShare = 0.95f;

	// it grows with the charge, and at full charge it stabs outward
	constexpr float SmallScale = 0.8f;
	constexpr float StabSize = 14.0f;
	constexpr float StabRate = 26.0f;

	constexpr float BoilInterval = 0.12f;

	// the path around the screen: 2 = an oval, higher = closer to a rectangle
	constexpr float CornerPower = 6.0f;
}

void UThreatHUD::Setup(const FThreatArt& InArt)
{
	Art = InArt;

	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	Root->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Root;

	if (!Art.Material || Art.Frames.Num() == 0)
	{
		return;
	}

	Arrows.SetNum(ThreatFeel::MaxArrows);

	for (int32 Index = 0; Index < Arrows.Num(); ++Index)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Art.Material, this);
		Material->SetTextureParameterValue(TEXT("Picture"), Art.Frames[0]);
		Materials.Add(Material);

		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromMaterial(Material);
		Image->SetVisibility(ESlateVisibility::Collapsed);
		Images.Add(Image);

		UCanvasPanelSlot* ArrowSlot = Root->AddChildToCanvas(Image);
		ArrowSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		ArrowSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		ArrowSlot->SetPosition(FVector2D::ZeroVector);
		ArrowSlot->SetSize(FVector2D(Art.Size, Art.Size));
	}
}

bool UThreatHUD::IsOffScreen(const FVector& Local, const FVector2D& HalfView, float& OutAngle) const
{
	// the same angle works for what is behind us: left stays left, above stays above
	OutAngle = FMath::Atan2(Local.Y, Local.Z);

	const float Depth = Local.X * ThreatFeel::ViewShare;
	return Local.X <= 0.0f || FMath::Abs(Local.Y) > Depth * HalfView.X || FMath::Abs(Local.Z) > Depth * HalfView.Y;
}

void UThreatHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace ThreatFeel;

	Super::NativeTick(MyGeometry, InDeltaTime);

	const UWorld* World = GetWorld();
	const APlayerCameraManager* Camera = GetOwningPlayerCameraManager();
	const UBloodSubsystem* Blood = World ? World->GetSubsystem<UBloodSubsystem>() : nullptr;
	const FVector2D Screen = MyGeometry.GetLocalSize();

	if (!Camera || !Blood || Arrows.Num() == 0 || Screen.X < 1.0f || Screen.Y < 1.0f)
	{
		return;
	}

	// nothing attacks under the pause menu or the level up windows
	Root->SetRenderOpacity(World->IsPaused() ? 0.0f : 1.0f);

	if (World->IsPaused())
	{
		return;
	}

	const float DeltaSeconds = FMath::Min(InDeltaTime, 0.1f);
	Clock += DeltaSeconds;
	BoilClock += DeltaSeconds;

	if (BoilClock >= BoilInterval)
	{
		BoilClock = 0.0f;
		++BoilFrame;
	}

	// tangents of half the view, sideways and up
	FVector2D HalfView;
	HalfView.X = FMath::Tan(FMath::DegreesToRadians(Camera->GetFOVAngle() * 0.5f));
	HalfView.Y = HalfView.X * Screen.Y / Screen.X;

	for (FArrow& Arrow : Arrows)
	{
		Arrow.bWanted = false;
	}

	for (const FThreat& Threat : Blood->GetThreats())
	{
		const AActor* Source = Threat.Source.Get();

		if (!Source || !Threat.IsFresh())
		{
			continue;
		}

		const FVector Local = Camera->GetCameraRotation().UnrotateVector(Source->GetActorLocation() - Camera->GetCameraLocation());
		float Angle = 0.0f;

		if (!IsOffScreen(Local, HalfView, Angle))
		{
			continue;
		}

		// its own arrow from the last frame first; then one that already points there; then a free one
		FArrow* Arrow = Arrows.FindByPredicate([Source](const FArrow& Other) { return Other.Source == Source && !Other.bWanted; });

		FArrow* Near = Arrows.FindByPredicate([this, Angle](const FArrow& Other)
		{
			return Other.bWanted && FMath::Abs(FMath::FindDeltaAngleRadians(Other.Angle, Angle)) < FMath::DegreesToRadians(Art.MergeAngle);
		});

		if (Near)
		{
			// two from one side: the arrow shows the one closer to striking
			Near->Charge = FMath::Max(Near->Charge, Threat.Charge);
			continue;
		}

		if (!Arrow)
		{
			Arrow = Arrows.FindByPredicate([](const FArrow& Other) { return !Other.bWanted && Other.Shown <= 0.0f; });
		}

		if (!Arrow)
		{
			continue;
		}

		Arrow->Source = Source;
		Arrow->Angle = Angle;
		Arrow->Charge = Threat.Charge;
		Arrow->bWanted = true;
	}

	for (int32 Index = 0; Index < Arrows.Num(); ++Index)
	{
		FArrow& Arrow = Arrows[Index];
		UImage* Image = Images[Index];

		Arrow.Shown = FMath::Clamp(Arrow.Shown + (Arrow.bWanted ? DeltaSeconds / InTime : -DeltaSeconds / OutTime), 0.0f, 1.0f);

		if (Arrow.Shown <= 0.0f)
		{
			Arrow.Source = nullptr;

			if (Image->GetVisibility() != ESlateVisibility::Collapsed)
			{
				Image->SetVisibility(ESlateVisibility::Collapsed);
			}

			continue;
		}

		// along the edges, with round corners; higher at the bottom where the thermometer stands
		const FVector2D Direction(FMath::Sin(Arrow.Angle), -FMath::Cos(Arrow.Angle));
		const float RadiusX = Screen.X * 0.5f - Art.Inset.X;
		const float RadiusY = Screen.Y * 0.5f - (Direction.Y < 0.0f ? Art.Inset.Y : Art.Inset.Z);
		const float Stab = Arrow.Charge >= 1.0f ? StabSize * FMath::Abs(FMath::Sin(Clock * StabRate)) : 0.0f;

		const float Reach = FMath::Pow(FMath::Pow(FMath::Abs(Direction.X) / RadiusX, CornerPower) + FMath::Pow(FMath::Abs(Direction.Y) / RadiusY, CornerPower), -1.0f / CornerPower);

		Image->SetRenderTranslation(Direction * (Reach + Stab));
		Image->SetRenderTransformAngle(FMath::RadiansToDegrees(Arrow.Angle));
		Image->SetRenderScale(FVector2D(FMath::Lerp(SmallScale, 1.0f, Arrow.Charge) * (Arrow.bWanted ? FMath::Lerp(1.5f, 1.0f, Arrow.Shown) : 1.0f)));
		Image->SetRenderOpacity(Arrow.Shown);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);

		Materials[Index]->SetScalarParameterValue(TEXT("Fill"), Arrow.Charge);
		Materials[Index]->SetTextureParameterValue(TEXT("Picture"), Art.Frames[(BoilFrame + Index) % Art.Frames.Num()]);
	}
}

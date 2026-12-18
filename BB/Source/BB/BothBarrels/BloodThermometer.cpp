// Both Barrels

#include "BloodThermometer.h"
#include "RecoilCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace BloodGlass
{
	// the glass in the picture's pixels (1024 x 192), the same numbers the textures were drawn with
	const FVector2f BulbCenter(104.0f, 96.0f);
	constexpr float BulbRadius = 62.0f;
	const FVector2f TubeStart(140.0f, 96.0f);
	const FVector2f TubeEnd(960.0f, 96.0f);
	constexpr float TubeRadius = 30.0f;

	constexpr float PictureWidth = 1024.0f;
	constexpr float PictureHeight = 192.0f;

	// the liquid: how far drops feel each other, how close they like to be, how hard they push back
	constexpr float DropRadius = 6.0f;
	constexpr float Reach = 24.0f;
	constexpr float RestDensity = 2.2f;
	constexpr float Stiffness = 500.0f;
	constexpr float NearStiffness = 1200.0f;
	constexpr float Viscosity = 0.035f;

	// the density texture is a quarter of the picture
	constexpr int32 TexWidth = 256;
	constexpr int32 TexHeight = 48;
	constexpr int32 SplatRadius = 4;

	const int32 GridWidth = FMath::CeilToInt(PictureWidth / Reach);
	const int32 GridHeight = FMath::CeilToInt(PictureHeight / Reach);
}

TSharedRef<SWidget> UBloodThermometer::RebuildWidget()
{
	// the glass and liquid numbers from the top of the file. Only here, not for the whole file:
	// in a unity build a file-wide using spills into the next files and clashes with the engine
	using namespace BloodGlass;

	// no widget blueprint: make the tree here the first time. A full screen canvas with one image at the bottom centre
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		Bar = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Bar"));

		UCanvasPanelSlot* BarSlot = Root->AddChildToCanvas(Bar);
		BarSlot->SetAnchors(FAnchors(0.5f, 1.0f));
		BarSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		BarSlot->SetPosition(FVector2D(0.0f, -BottomGap));
		BarSlot->SetSize(BarSize);

		// the density the material reads, rewritten every frame
		DensityTexture = UTexture2D::CreateTransient(TexWidth, TexHeight, PF_G8);
		DensityTexture->SRGB = false;
		DensityTexture->Filter = TF_Bilinear;
		DensityTexture->AddressX = TA_Clamp;
		DensityTexture->AddressY = TA_Clamp;
		DensityTexture->UpdateResource();

		Density.SetNumZeroed(TexWidth * TexHeight);
		Cells.SetNum(GridWidth * GridHeight);

		if (BarMaterial)
		{
			BarInstance = UMaterialInstanceDynamic::Create(BarMaterial, this);
			BarInstance->SetTextureParameterValue(TEXT("BloodTex"), DensityTexture);
			Bar->SetBrushFromMaterial(BarInstance);
		}
	}

	return Super::RebuildWidget();
}

void UBloodThermometer::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace BloodGlass;

	Super::NativeTick(MyGeometry, InDeltaTime);

	const ARecoilCharacter* Player = Cast<ARecoilCharacter>(GetOwningPlayerPawn());

	if (!Player || !BarInstance || !DensityTexture)
	{
		return;
	}

	const float DeltaSeconds = FMath::Min(InDeltaTime, 1.0f / 30.0f);

	if (DeltaSeconds <= 0.0f)
	{
		return;
	}

	// as much blood as the level is full: drip new drops in at the top, or drain the lowest ones out
	const int32 Wanted = FMath::RoundToInt(Player->GetBloodFill() * MaxDrops);

	for (int32 Index = 0; Index < DropsPerFrame && Drops.Num() < Wanted; ++Index)
	{
		const FVector2f Start(FMath::FRandRange(TubeStart.X + 10.0f, TubeEnd.X - 10.0f), TubeStart.Y - TubeRadius + DropRadius + 2.0f);
		Drops.Add({ Start, FVector2f(0.0f, 60.0f), Start });
	}

	// draining after a level up is quicker than filling
	for (int32 Index = 0; Index < DropsPerFrame * 4 && Drops.Num() > Wanted; ++Index)
	{
		int32 Lowest = 0;

		for (int32 Other = 1; Other < Drops.Num(); ++Other)
		{
			if (Drops[Other].Position.Y > Drops[Lowest].Position.Y)
			{
				Lowest = Other;
			}
		}

		Drops.RemoveAtSwap(Lowest);
	}

	// what the player's body feels: a kick right shoves the blood left, a landing slams it down, free fall makes it light
	const FVector Velocity = Player->GetVelocity();
	FVector Acceleration = bHasLastVelocity ? (Velocity - LastVelocity) / DeltaSeconds : FVector::ZeroVector;
	Acceleration = Acceleration.GetClampedToMaxSize(200000.0f);
	LastVelocity = Velocity;
	bHasLastVelocity = true;

	const float Yaw = Player->GetControlRotation().Yaw;
	const FRotationMatrix Facing(FRotator(0.0f, Yaw, 0.0f));
	const FVector Right = Facing.GetScaledAxis(EAxis::Y);
	const FVector Forward = Facing.GetScaledAxis(EAxis::X);

	// turning the head: the liquid lags behind the turn, so a flick to the right throws it left and back
	const float NewTurnSpeed = bHasLastVelocity ? FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / DeltaSeconds : 0.0f;
	const float TurnKick = FMath::Clamp((NewTurnSpeed - TurnSpeed) / DeltaSeconds, -8000.0f, 8000.0f);
	TurnSpeed = FMath::FInterpTo(TurnSpeed, NewTurnSpeed, DeltaSeconds, 25.0f);
	LastYaw = Yaw;

	// a jolt forward or back makes the surface jump
	const float ForwardJolt = FMath::Abs(FVector::DotProduct(Acceleration, Forward));

	const FVector2f Force(-FVector::DotProduct(Acceleration, Right) * Feel - TurnKick * TurnFeel,
		Gravity + (Acceleration.Z - ForwardJolt * 0.35f) * Feel);

	// fixed small steps: steady, and the same liquid at 60 or 144 frames a second. A long hitch is dropped, not caught up
	constexpr float SimStep = 1.0f / 120.0f;
	SimClock = FMath::Min(SimClock + DeltaSeconds, SimStep * 4.0f);

	while (SimClock >= SimStep)
	{
		Simulate(SimStep, Force);
		SimClock -= SimStep;
	}

	// an empty tube stays empty: no need to send the same blank picture every frame
	if (Drops.Num() > 0 || !bTextureEmpty)
	{
		DrawDensity();
		bTextureEmpty = Drops.Num() == 0;
	}

	BarInstance->SetScalarParameterValue(TEXT("Level"), Player->GetBloodLevel());
	BarInstance->SetScalarParameterValue(TEXT("Glow"), Player->IsChoosingUpgrade() ? 1.0f : 0.0f);
	BarInstance->SetScalarParameterValue(TEXT("Phase"), GetWorld() ? GetWorld()->GetRealTimeSeconds() * 6.0f : 0.0f);
}

void UBloodThermometer::BuildGrid()
{
	using namespace BloodGlass;

	for (TArray<int32>& Cell : Cells)
	{
		Cell.Reset();
	}

	for (int32 Index = 0; Index < Drops.Num(); ++Index)
	{
		const int32 X = FMath::Clamp(FMath::FloorToInt(Drops[Index].Position.X / Reach), 0, GridWidth - 1);
		const int32 Y = FMath::Clamp(FMath::FloorToInt(Drops[Index].Position.Y / Reach), 0, GridHeight - 1);
		Cells[Y * GridWidth + X].Add(Index);
	}
}

void UBloodThermometer::Simulate(float DeltaSeconds, const FVector2f& Force)
{
	using namespace BloodGlass;

	if (Drops.Num() == 0)
	{
		return;
	}

	for (FBloodDrop& Drop : Drops)
	{
		Drop.Velocity += Force * DeltaSeconds;
	}

	// calls Visit(i, j, q, direction) for every pair of drops closer than Reach
	auto ForEachPair = [this](auto&& Visit)
	{
		for (int32 Index = 0; Index < Drops.Num(); ++Index)
		{
			const FVector2f Here = Drops[Index].Position;
			const int32 CellX = FMath::Clamp(FMath::FloorToInt(Here.X / Reach), 0, GridWidth - 1);
			const int32 CellY = FMath::Clamp(FMath::FloorToInt(Here.Y / Reach), 0, GridHeight - 1);

			for (int32 Y = FMath::Max(CellY - 1, 0); Y <= FMath::Min(CellY + 1, GridHeight - 1); ++Y)
			{
				for (int32 X = FMath::Max(CellX - 1, 0); X <= FMath::Min(CellX + 1, GridWidth - 1); ++X)
				{
					for (const int32 Other : Cells[Y * GridWidth + X])
					{
						if (Other <= Index)
						{
							continue;
						}

						const FVector2f Offset = Drops[Other].Position - Drops[Index].Position;
						const float Distance = Offset.Size();

						if (Distance < Reach && Distance > KINDA_SMALL_NUMBER)
						{
							Visit(Index, Other, 1.0f - Distance / Reach, Offset / Distance);
						}
					}
				}
			}
		}
	};

	// thick like blood: neighbours drag each other's speed together
	BuildGrid();
	ForEachPair([this](int32 A, int32 B, float Q, const FVector2f&)
	{
		const FVector2f Pull = (Drops[B].Velocity - Drops[A].Velocity) * (Viscosity * Q);
		Drops[A].Velocity += Pull;
		Drops[B].Velocity -= Pull;
	});

	for (FBloodDrop& Drop : Drops)
	{
		Drop.Previous = Drop.Position;
		Drop.Position += Drop.Velocity * DeltaSeconds;
	}

	// density relaxation: too crowded pushes apart, the "near" part keeps drops from piling into one point
	BuildGrid();
	Crowd.SetNumZeroed(Drops.Num(), EAllowShrinking::No);
	NearCrowd.SetNumZeroed(Drops.Num(), EAllowShrinking::No);
	Pairs.Reset();

	ForEachPair([this](int32 A, int32 B, float Q, const FVector2f& Direction)
	{
		Crowd[A] += Q * Q; Crowd[B] += Q * Q;
		NearCrowd[A] += Q * Q * Q; NearCrowd[B] += Q * Q * Q;
		Pairs.Add({ A, B, Q, Direction });
	});

	// the pressure pass works on the same pairs: no second neighbour search
	const float Step2 = DeltaSeconds * DeltaSeconds;

	for (const FDropPair& Pair : Pairs)
	{
		const float Pressure = Stiffness * ((Crowd[Pair.A] + Crowd[Pair.B]) * 0.5f - RestDensity);
		const float NearPressure = NearStiffness * (NearCrowd[Pair.A] + NearCrowd[Pair.B]) * 0.5f;
		const FVector2f Push = Pair.Direction * (Step2 * (Pressure * Pair.Q + NearPressure * Pair.Q * Pair.Q) * 0.5f);
		Drops[Pair.A].Position -= Push;
		Drops[Pair.B].Position += Push;
	}

	for (FBloodDrop& Drop : Drops)
	{
		Contain(Drop);

		// the speed is what the step really moved, walls and pushes included
		Drop.Velocity = (Drop.Position - Drop.Previous) / DeltaSeconds;
	}
}

void UBloodThermometer::Contain(FBloodDrop& Drop) const
{
	using namespace BloodGlass;

	// distance past the tube wall (a capsule) and past the bulb wall (a circle). Inside either one is fine
	const FVector2f Along = TubeEnd - TubeStart;
	const float T = FMath::Clamp(FVector2f::DotProduct(Drop.Position - TubeStart, Along) / Along.SizeSquared(), 0.0f, 1.0f);
	const FVector2f TubePoint = TubeStart + Along * T;

	const FVector2f FromTube = Drop.Position - TubePoint;
	const FVector2f FromBulb = Drop.Position - BulbCenter;
	const float PastTube = FromTube.Size() - (TubeRadius - DropRadius);
	const float PastBulb = FromBulb.Size() - (BulbRadius - DropRadius);

	if (PastTube <= 0.0f || PastBulb <= 0.0f)
	{
		return;
	}

	// outside both: back to the nearer wall
	if (PastTube <= PastBulb)
	{
		Drop.Position -= FromTube.GetSafeNormal() * PastTube;
	}
	else
	{
		Drop.Position -= FromBulb.GetSafeNormal() * PastBulb;
	}
}

void UBloodThermometer::DrawDensity()
{
	using namespace BloodGlass;

	FMemory::Memzero(Density.GetData(), Density.Num() * sizeof(float));

	const float Scale = TexWidth / PictureWidth;

	for (const FBloodDrop& Drop : Drops)
	{
		const float X = Drop.Position.X * Scale;
		const float Y = Drop.Position.Y * Scale;
		const int32 CenterX = FMath::FloorToInt(X);
		const int32 CenterY = FMath::FloorToInt(Y);

		for (int32 PixelY = FMath::Max(CenterY - SplatRadius, 0); PixelY <= FMath::Min(CenterY + SplatRadius, TexHeight - 1); ++PixelY)
		{
			for (int32 PixelX = FMath::Max(CenterX - SplatRadius, 0); PixelX <= FMath::Min(CenterX + SplatRadius, TexWidth - 1); ++PixelX)
			{
				const float DistanceSquared = (FMath::Square(PixelX + 0.5f - X) + FMath::Square(PixelY + 0.5f - Y)) / (SplatRadius * SplatRadius);

				if (DistanceSquared < 1.0f)
				{
					Density[PixelY * TexWidth + PixelX] += FMath::Square(1.0f - DistanceSquared) * 0.5f;
				}
			}
		}
	}

	// to bytes; the render thread frees the copy when it has uploaded it
	uint8* Bytes = new uint8[TexWidth * TexHeight];

	for (int32 Index = 0; Index < Density.Num(); ++Index)
	{
		Bytes[Index] = static_cast<uint8>(FMath::Clamp(Density[Index] * 255.0f, 0.0f, 255.0f));
	}

	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, TexWidth, TexHeight);

	DensityTexture->UpdateTextureRegions(0, 1, Region, TexWidth, 1, Bytes, [](uint8* Data, const FUpdateTextureRegion2D* Regions)
	{
		delete[] Data;
		delete Regions;
	});
}

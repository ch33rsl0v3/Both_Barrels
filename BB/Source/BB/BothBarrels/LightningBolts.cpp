// Both Barrels

#include "LightningBolts.h"

ULightningBolts::ULightningBolts()
{
	Thickness = 4.0f;
	TracerStencil = 5;
}

void ULightningBolts::Strike(const FVector& From, const FVector& To)
{
	FLightningBolt Bolt;
	Bolt.From = From;
	Bolt.To = To;
	Bolt.TimeLeft = BoltLife;
	Bolts.Add(Bolt);
	SetComponentTickEnabled(true);
}

void ULightningBolts::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// past the tracers' tick on purpose: bolts don't fly, they stand and shake
	UInstancedStaticMeshComponent::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Bolts.Num() == 0 && GetInstanceCount() == 0)
	{
		return;
	}

	for (FLightningBolt& Bolt : Bolts)
	{
		Bolt.TimeLeft -= DeltaTime;
	}

	Bolts.RemoveAll([](const FLightningBolt& Bolt) { return Bolt.TimeLeft <= 0.0f; });

	Pieces.Reset();

	for (const FLightningBolt& Bolt : Bolts)
	{
		const FVector Line = Bolt.To - Bolt.From;
		const float Length = Line.Size();

		if (Length < 1.0f)
		{
			continue;
		}

		// a new zigzag every frame: that's what makes it crackle. The ends stay put on the skulls
		const int32 Bends = FMath::Clamp(FMath::RoundToInt(Length / BendStep), 3, 16);
		const FVector Side = FVector::CrossProduct(Line, FVector::UpVector).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Side, Line).GetSafeNormal();
		const float Reach = FMath::Min(Length * Jagged, 45.0f);

		FPelletTrail Path;
		Path.Points.Add(Bolt.From);

		for (int32 Bend = 1; Bend < Bends; ++Bend)
		{
			const FVector OnLine = Bolt.From + Line * (float(Bend) / Bends);
			Path.Points.Add(OnLine + Side * FMath::FRandRange(-Reach, Reach) + Up * FMath::FRandRange(-Reach, Reach));
		}

		Path.Points.Add(Bolt.To);

		for (int32 Index = 1; Index < Path.Points.Num(); ++Index)
		{
			Path.Length += FVector::Dist(Path.Points[Index - 1], Path.Points[Index]);
		}

		AddStreak(Path, 0.0f, Path.Length);
	}

	ShowPieces(Bolts.Num() > 0);
}

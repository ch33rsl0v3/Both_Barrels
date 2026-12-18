// Both Barrels

#include "PelletTracers.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UPelletTracers::UPelletTracers()
{
	// sleeps between shots
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// the engine's plain cylinder: 100 cm tall along Z, 100 cm across
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	if (Cylinder.Succeeded())
	{
		SetStaticMesh(Cylinder.Object);
	}

	if (Plain.Succeeded())
	{
		SetMaterial(0, Plain.Object);
	}

	// the streaks live in the world, not on the gun: the gun moves, a pellet in flight doesn't care
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);

	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetGenerateOverlapEvents(false);
}

void UPelletTracers::BeginPlay()
{
	Super::BeginPlay();

	SetWorldTransform(FTransform::Identity);
	SetRenderCustomDepth(true);
	SetCustomDepthStencilValue(TracerStencil);
}

void UPelletTracers::Launch(const TArray<FVector>& Points)
{
	if (Points.Num() < 2)
	{
		return;
	}

	FPelletTrail Trail;
	Trail.Points = Points;

	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		Trail.Length += FVector::Dist(Points[Index - 1], Points[Index]);
	}

	Trails.Add(MoveTemp(Trail));
	SetComponentTickEnabled(true);
}

void UPelletTracers::ShowPieces(bool bStillBusy)
{
	// the same number of pieces as last frame: just move them. Otherwise start over
	if (GetInstanceCount() == Pieces.Num())
	{
		if (Pieces.Num() > 0)
		{
			BatchUpdateInstancesTransforms(0, Pieces, true, true, true);
		}
	}
	else
	{
		ClearInstances();

		if (Pieces.Num() > 0)
		{
			AddInstances(Pieces, false, true);
		}
	}

	if (!bStillBusy && Pieces.Num() == 0)
	{
		SetComponentTickEnabled(false);
	}
}

void UPelletTracers::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Trails.Num() == 0 && GetInstanceCount() == 0)
	{
		return;
	}

	// every streak moves on; once its tail has passed the end, it's gone
	for (FPelletTrail& Trail : Trails)
	{
		Trail.Head += Speed * DeltaTime;
	}

	Trails.RemoveAll([this](const FPelletTrail& Trail) { return Trail.Head - StreakLength >= Trail.Length; });

	Pieces.Reset();

	for (const FPelletTrail& Trail : Trails)
	{
		AddStreak(Trail, FMath::Max(Trail.Head - StreakLength, 0.0f), FMath::Min(Trail.Head, Trail.Length));
	}

	ShowPieces(Trails.Num() > 0);
}

void UPelletTracers::AddStreak(const FPelletTrail& Trail, float From, float To)
{
	if (To <= From)
	{
		return;
	}

	float Walked = 0.0f;

	// walk the straight pieces of the path and keep the part of each that falls between From and To
	for (int32 Index = 1; Index < Trail.Points.Num(); ++Index)
	{
		const FVector A = Trail.Points[Index - 1];
		const FVector B = Trail.Points[Index];
		const float Piece = FVector::Dist(A, B);

		const float Start = FMath::Max(From, Walked);
		const float End = FMath::Min(To, Walked + Piece);

		if (End > Start && Piece > KINDA_SMALL_NUMBER)
		{
			const FVector Direction = (B - A) / Piece;
			const FVector P0 = A + Direction * (Start - Walked);
			const FVector P1 = A + Direction * (End - Walked);

			// the cylinder stands along Z: turn Z to the flight, stretch it to the length
			const FQuat Rotation = FRotationMatrix::MakeFromZ(Direction).ToQuat();
			const FVector Scale(Thickness / 100.0f, Thickness / 100.0f, (End - Start) / 100.0f);
			Pieces.Add(FTransform(Rotation, (P0 + P1) * 0.5f, Scale));
		}

		Walked += Piece;

		if (Walked >= To)
		{
			break;
		}
	}
}

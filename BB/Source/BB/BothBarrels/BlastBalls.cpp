// Both Barrels

#include "BlastBalls.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

UBlastBalls::UBlastBalls()
{
	// sleeps until something pops
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;

	// the engine's plain sphere, 100 cm across
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	if (Sphere.Succeeded())
	{
		SetStaticMesh(Sphere.Object);
	}

	// the balls live in the world, not on the gun
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);
	SetUsingAbsoluteScale(true);

	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetCastShadow(false);
	SetGenerateOverlapEvents(false);
}

void UBlastBalls::BeginPlay()
{
	Super::BeginPlay();

	SetWorldTransform(FTransform::Identity);
	SetRenderCustomDepth(true);
	SetCustomDepthStencilValue(BlastStencil);
}

void UBlastBalls::Pop(const FVector& Center, float Radius)
{
	FBlastBall Ball;
	Ball.Center = Center;
	Ball.Radius = Radius * FMath::FRandRange(0.8f, 1.15f);

	// a negative age is the wait before it pops
	Ball.Age = -FMath::FRandRange(0.0f, MaxDelay);
	Ball.Spin = FRotator(FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(0.0f, 360.0f)).Quaternion();
	Balls.Add(Ball);
	SetComponentTickEnabled(true);
}

void UBlastBalls::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Balls.Num() == 0 && GetInstanceCount() == 0)
	{
		return;
	}

	for (FBlastBall& Ball : Balls)
	{
		Ball.Age += DeltaTime;
	}

	Balls.RemoveAll([this](const FBlastBall& Ball) { return Ball.Age >= Life; });

	Pieces.Reset();

	for (const FBlastBall& Ball : Balls)
	{
		if (Ball.Age < 0.0f)
		{
			continue;
		}

		// swells fast with a little overshoot, then shrinks away slower
		float Size;

		if (Ball.Age < GrowTime)
		{
			const float T = Ball.Age / GrowTime;
			Size = FMath::Sin(T * HALF_PI) * 1.1f;
		}
		else
		{
			const float T = (Ball.Age - GrowTime) / FMath::Max(Life - GrowTime, 0.01f);
			Size = 1.1f * (1.0f - T * T);
		}

		Pieces.Add(FTransform(Ball.Spin, Ball.Center + FVector(0.0f, 0.0f, RiseSpeed * Ball.Age), FVector(Ball.Radius * Size / 50.0f)));
	}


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

	if (Balls.Num() == 0)
	{
		SetComponentTickEnabled(false);
	}
}

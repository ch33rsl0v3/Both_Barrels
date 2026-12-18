// Both Barrels

#include "BloodClot.h"
#include "BloodSubsystem.h"
#include "RecoilCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

ABloodClot::ABloodClot()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// moved by hand and checked by traces: no collision of its own
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetStaticMesh(Sphere.Object);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCastShadow(false);
	RootComponent = Body;
}

void ABloodClot::BeginPlay()
{
	Super::BeginPlay();

	Body->SetRenderCustomDepth(true);
	Body->SetCustomDepthStencilValue(BloodStencil);
	SetActorScale3D(FVector(Radius / 50.0f));
}

void ABloodClot::Launch(const FVector& InVelocity)
{
	Velocity = InVelocity;
}

void ABloodClot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;

	if (Age >= Life)
	{
		Destroy();
		return;
	}

	Velocity.Z -= Gravity * DeltaSeconds;

	const FVector From = GetActorLocation();
	const FVector To = From + Velocity * DeltaSeconds;

	// the player: anywhere along this frame's path, so a fast clot can't skip through
	if (ARecoilCharacter* Player = Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const float Reach = Radius + Player->GetCapsuleComponent()->GetScaledCapsuleRadius();

		if (FMath::PointDistToSegment(Player->GetActorLocation(), From, To) < Reach)
		{
			UGameplayStatics::ApplyDamage(Player, 1.0f, nullptr, this, nullptr);
			Burst(nullptr);
			return;
		}
	}

	// walls and floors: a splat
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BloodClot), false, this);
	Params.AddIgnoredActor(GetOwner());

	if (GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(Radius * 0.5f), Params)
		&& !(Hit.GetActor() && Hit.GetActor()->IsA<APawn>()))
	{
		SetActorLocation(Hit.Location);
		Burst(&Hit);
		return;
	}

	SetActorLocation(To);

	// a wobbling drop, stretched along its flight
	const float Wobble = 1.0f + 0.12f * FMath::Sin(Age * 25.0f);
	SetActorRotation(Velocity.Rotation());
	SetActorScale3D(FVector(1.25f * Wobble, 0.9f / Wobble, 0.9f / Wobble) * Radius / 50.0f);
}

void ABloodClot::Burst(const FHitResult* Hit)
{
	const FVector Where = GetActorLocation();

	if (Hit && SplatDecals.Num() > 0)
	{
		if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
		{
			Blood->SplatOnSurface(SplatDecals[FMath::RandRange(0, SplatDecals.Num() - 1)], *Hit, FMath::FRandRange(SplatSize.X, SplatSize.Y));
		}
	}

	if (SplatSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SplatSound, Where, 1.0f, FMath::FRandRange(0.9f, 1.1f));
	}

	if (SplatBurst)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SplatBurst, Where, (-Velocity).Rotation());
	}

	Destroy();
}

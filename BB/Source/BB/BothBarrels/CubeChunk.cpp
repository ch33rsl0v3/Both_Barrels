// Both Barrels

#include "CubeChunk.h"
#include "BloodSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACubeChunk::ACubeChunk()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Mesh->SetStaticMesh(Cube.Object);

	// physics on its own, hits report back so we know where to splat
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetSimulatePhysics(true);
	Mesh->SetNotifyRigidBodyCollision(true);

	// the player and living cubes go through chunks. Pellets still hit them and kick them around
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetCastShadow(false);
}

void ACubeChunk::Init(float Size, UMaterialInterface* Material, float Flesh, int32 Stencil, const TArray<TObjectPtr<UMaterialInterface>>& Decals, const TArray<TObjectPtr<USoundBase>>& Sounds)
{
	ChunkSize = Size;

	// the engine cube is 100 cm
	SetActorScale3D(FVector(Size / 100.0f));
	StartScale = GetActorScale3D();

	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}

	// how raw this piece looks: the material reads it as custom primitive data 0
	Mesh->SetCustomPrimitiveDataFloat(0, Flesh);

	// same stencil as the living cube, so the style filter paints it in the enemy colour
	Mesh->SetRenderCustomDepth(true);
	Mesh->SetCustomDepthStencilValue(Stencil);

	BloodDecals = Decals;
	LandSounds = Sounds;
}

void ACubeChunk::InitPiece(UStaticMesh* PieceMesh, const FVector& Scale, UMaterialInterface* Material, UMaterialInterface* CutMaterial, float Flesh, int32 Stencil,
	const TArray<TObjectPtr<UMaterialInterface>>& Decals, const TArray<TObjectPtr<USoundBase>>& Sounds)
{
	Mesh->SetStaticMesh(PieceMesh);
	SetActorScale3D(Scale);
	StartScale = Scale;

	// splats from this piece are sized by how big it is
	ChunkSize = PieceMesh ? PieceMesh->GetBounds().BoxExtent.GetMax() * 2.0f * Scale.GetMax() : 25.0f;

	if (Material)
	{
		Mesh->SetMaterial(0, Material);
	}

	if (CutMaterial)
	{
		Mesh->SetMaterial(1, CutMaterial);
	}

	Mesh->SetCustomPrimitiveDataFloat(0, Flesh);
	Mesh->SetRenderCustomDepth(true);
	Mesh->SetCustomDepthStencilValue(Stencil);

	BloodDecals = Decals;
	LandSounds = Sounds;
}

void ACubeChunk::BeginPlay()
{
	Super::BeginPlay();

	SpawnTime = GetWorld()->GetTimeSeconds();

	Mesh->OnComponentHit.AddDynamic(this, &ACubeChunk::OnMeshHit);

	GetWorldTimerManager().SetTimer(SettleTimer, this, &ACubeChunk::SettleCheck, 0.3f, true, 0.5f);

	if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
	{
		Blood->AddChunk(this);
	}
}

void ACubeChunk::OnMeshHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	// chunks bumping into each other don't count
	if (SplatsLeft <= 0 || Cast<ACubeChunk>(OtherActor))
	{
		return;
	}

	// only real slams: the speed lost in this hit
	const float SpeedLost = NormalImpulse.Size() / FMath::Max(Mesh->GetMass(), 0.1f);
	const float Now = GetWorld()->GetTimeSeconds();

	if (SpeedLost < 220.0f || Now - LastSplatTime < 0.12f)
	{
		return;
	}

	LastSplatTime = Now;
	SplatsLeft--;

	if (BloodDecals.Num() > 0)
	{
		if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
		{
			// harder slam, bigger splat
			const float Size = ChunkSize * FMath::GetMappedRangeValueClamped(FVector2D(220.0f, 1200.0f), FVector2D(1.6f, 3.4f), SpeedLost);

			// the hit is reported from our side: flip it so the splat lands on the other surface
			FHitResult Surface = Hit;
			Surface.Component = OtherComp;

			Blood->SplatOnSurface(BloodDecals[FMath::RandRange(0, BloodDecals.Num() - 1)], Surface, Size);
		}
	}

	if (LandSounds.Num() > 0)
	{
		const float Volume = FMath::GetMappedRangeValueClamped(FVector2D(220.0f, 1200.0f), FVector2D(0.25f, 0.8f), SpeedLost);
		UGameplayStatics::PlaySoundAtLocation(this, LandSounds[FMath::RandRange(0, LandSounds.Num() - 1)], Hit.ImpactPoint, Volume, FMath::FRandRange(0.85f, 1.2f));
	}
}

void ACubeChunk::SettleCheck()
{
	const bool bAsleep = !Mesh->IsAnyRigidBodyAwake();

	if (!bAsleep && GetWorld()->GetTimeSeconds() - SpawnTime < 6.0f)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(SettleTimer);

	// lying still: no physics and no collision, it costs only its draw
	Mesh->SetSimulatePhysics(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ACubeChunk::Retire()
{
	if (RetireStart >= 0.0f)
	{
		return;
	}

	RetireStart = GetWorld()->GetTimeSeconds();
	StartScale = GetActorScale3D();
	GetWorldTimerManager().SetTimer(ShrinkTimer, this, &ACubeChunk::ShrinkStep, 0.03f, true);
}

void ACubeChunk::ShrinkStep()
{
	const float Alpha = FMath::Clamp((GetWorld()->GetTimeSeconds() - RetireStart) / 0.4f, 0.0f, 1.0f);

	SetActorScale3D(StartScale * (1.0f - Alpha));

	if (Alpha >= 1.0f)
	{
		Destroy();
	}
}

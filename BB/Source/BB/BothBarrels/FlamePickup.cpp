// Both Barrels

#include "FlamePickup.h"
#include "RecoilCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraFunctionLibrary.h"
#include "UObject/ConstructorHelpers.h"

AFlamePickup::AFlamePickup()
{
	PrimaryActorTick.bCanEverTick = true;

	// nothing collides with it: the player is checked by distance, pellets fly through
	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Trigger->SetSphereRadius(90.0f);
	RootComponent = Trigger;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));

	Sprite = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Sprite"));
	Sprite->SetupAttachment(Trigger);
	Sprite->SetStaticMesh(Plane.Object);
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetGenerateOverlapEvents(false);
	Sprite->SetCastShadow(false);
}

void AFlamePickup::BeginPlay()
{
	Super::BeginPlay();

	Trigger->SetSphereRadius(PickupRadius);

	if (SpriteMaterial)
	{
		SpriteInstance = UMaterialInstanceDynamic::Create(SpriteMaterial, this);
		Sprite->SetMaterial(0, SpriteInstance);
	}

	// keeps its drawn colours: the style filter skips this stencil
	Sprite->SetRenderCustomDepth(true);
	Sprite->SetCustomDepthStencilValue(UnfilteredStencil);

	// jumps up out of the kill, a little to the side
	Velocity = FVector(FMath::FRandRange(-0.3f, 0.3f), FMath::FRandRange(-0.3f, 0.3f), 1.0f).GetSafeNormal() * PopSpeed;
}

void AFlamePickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bTaken)
	{
		return;
	}

	Age += DeltaSeconds;

	if (Age >= Life)
	{
		Destroy();
		return;
	}

	ARecoilCharacter* Player = Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	FVector Location = GetActorLocation();

	// the pop slows down to a float
	Velocity *= FMath::Max(0.0f, 1.0f - DeltaSeconds * 3.0f);
	FVector Move = Velocity * DeltaSeconds;

	// close enough: it drifts to the player, so a near miss still counts
	if (Player && !Player->IsRunOver())
	{
		const FVector ToPlayer = Player->GetActorLocation() - Location;
		const float Distance = ToPlayer.Size();

		if (Distance < PickupRadius)
		{
			Take(Player);
			return;
		}

		if (Distance < MagnetRadius)
		{
			Move += ToPlayer / Distance * MagnetSpeed * (1.0f - Distance / MagnetRadius) * DeltaSeconds;
		}
	}

	SetActorLocation(Location + Move);

	// the picture: bobbing, facing the camera, beating
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Bob(0.0f, 0.0f, BobHeight * FMath::Sin(Age * 2.4f));

	if (Camera)
	{
		// the plane faces up (+Z): turn its face to the camera, keep the picture's top up
		const FVector ToCamera = (Camera->GetCameraLocation() - GetActorLocation()).GetSafeNormal();
		const FVector Up = Camera->GetCameraRotation().RotateVector(FVector::UpVector);
		Sprite->SetWorldRotation(FRotationMatrix::MakeFromZY(ToCamera, -Up).Rotator());
	}

	// it flickers: a little breathing in size, and the drawn lines boil
	const float Flicker = 0.06f * FMath::Sin(Age * 17.0f) + 0.04f * FMath::Sin(Age * 29.0f + 1.3f);
	Sprite->SetRelativeScale3D(FVector(SpriteSize / 100.0f * (1.0f + Flicker)));
	Sprite->SetRelativeLocation(Bob);

	const int32 Frame = Frames.Num() > 0 ? FMath::FloorToInt(Age / FrameTime) % Frames.Num() : -1;

	if (SpriteInstance && Frame != ShownFrame && Frames.IsValidIndex(Frame))
	{
		ShownFrame = Frame;
		SpriteInstance->SetTextureParameterValue(TEXT("Picture"), Frames[Frame]);
	}

	// the last two seconds it blinks, faster and faster
	const float Left = Life - Age;
	Sprite->SetVisibility(Left > 2.0f || FMath::Fmod(Left * (6.0f + (2.0f - Left) * 5.0f), 1.0f) > 0.35f);
}

void AFlamePickup::Take(ARecoilCharacter* Player)
{
	bTaken = true;

	Player->PickUpFlame();

	if (TakeSound)
	{
		UGameplayStatics::PlaySound2D(this, TakeSound);
	}

	if (TakeBurst)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, TakeBurst, GetActorLocation(), (GetActorLocation() - Player->GetActorLocation()).Rotation());
	}

	Destroy();
}

// Both Barrels

#include "FlamePickup.h"
#include "RecoilCharacter.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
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
	Trigger->SetSphereRadius(PickupRadius);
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

	// once it is after the player it doesn't burn out on the way
	if (Life > 0.0f && Age >= Life && !bChasing)
	{
		Destroy();
		return;
	}

	ARecoilCharacter* Player = Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	FVector Location = GetActorLocation();

	// the pop slows down to a float
	Velocity *= FMath::Max(0.0f, 1.0f - DeltaSeconds * 3.0f);
	FVector Move = Velocity * DeltaSeconds;

	// flown close by: it comes after the player and lights a candle
	if (Player && !Player->IsRunOver())
	{
		// the nearest point of the body, feet to head: what passes your eyes counts too
		const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FVector Body = Player->GetActorLocation();
		Body.Z = FMath::Clamp(Location.Z, Body.Z - HalfHeight, Body.Z + HalfHeight);

		const FVector ToPlayer = Body - Location;
		const float Distance = ToPlayer.Size();

		if (Distance < PickupRadius)
		{
			Take(Player);
			return;
		}

		bChasing |= Distance < MagnetRadius;

		if (bChasing)
		{
			// on top of the player's own speed, or it would never catch a flying one
			ChaseTime += DeltaSeconds;
			const float Speed = Player->GetVelocity().Size() + MagnetSpeed + MagnetAcceleration * ChaseTime;
			Move = ToPlayer / Distance * FMath::Min(Speed * DeltaSeconds, Distance);
		}
	}

	SetActorLocation(Location + Move);

	// the picture: bobbing, facing the camera, beating
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Bob(0.0f, 0.0f, BobHeight * FMath::Sin(Age * 2.4f));
	float Size = SpriteSize;

	if (Camera)
	{
		// the plane faces up (+Z): turn its face to the camera, keep the picture's top up
		const FVector ToCamera = (Camera->GetCameraLocation() - GetActorLocation()).GetSafeNormal();
		Size = FMath::Clamp(FVector::Dist(Camera->GetCameraLocation(), GetActorLocation()) * MinViewSize, SpriteSize, FMath::Max(MaxSpriteSize, SpriteSize));
		const FVector Up = Camera->GetCameraRotation().RotateVector(FVector::UpVector);
		Sprite->SetWorldRotation(FRotationMatrix::MakeFromZY(ToCamera, -Up).Rotator());
	}

	// it flickers: a little breathing in size, and the drawn lines boil
	const float Flicker = 0.06f * FMath::Sin(Age * 17.0f) + 0.04f * FMath::Sin(Age * 29.0f + 1.3f);
	Sprite->SetRelativeScale3D(FVector(Size / 100.0f * (1.0f + Flicker)));
	Sprite->SetRelativeLocation(Bob);

	const int32 Frame = Frames.Num() > 0 ? FMath::FloorToInt(Age / FrameTime) % Frames.Num() : -1;

	if (SpriteInstance && Frame != ShownFrame && Frames.IsValidIndex(Frame))
	{
		ShownFrame = Frame;
		SpriteInstance->SetTextureParameterValue(TEXT("Picture"), Frames[Frame]);
	}

	// the last two seconds it blinks, faster and faster
	const float Left = Life - Age;
	Sprite->SetVisibility(Life <= 0.0f || bChasing || Left > 2.0f || FMath::Fmod(Left * (6.0f + (2.0f - Left) * 5.0f), 1.0f) > 0.35f);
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

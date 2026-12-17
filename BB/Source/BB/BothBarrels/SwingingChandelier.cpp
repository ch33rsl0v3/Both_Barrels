// Both Barrels

#include "SwingingChandelier.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	/** A tilt (rotation vector in the XY plane) as a rotation */
	FQuat TiltQuat(const FVector2D& Tilt)
	{
		const float Size = Tilt.Size();
		return Size > UE_KINDA_SMALL_NUMBER ? FQuat(FVector(Tilt.X / Size, Tilt.Y / Size, 0.0f), Size) : FQuat::Identity;
	}

	/** Keeps a tilt inside the limit, and stops it moving further out at the edge */
	void Limit(FVector2D& Tilt, FVector2D& Speed, float MaxRadians)
	{
		const float Size = Tilt.Size();

		if (Size > MaxRadians)
		{
			const FVector2D Out = Tilt / Size;
			Tilt = Out * MaxRadians;
			Speed -= Out * FMath::Max(FVector2D::DotProduct(Speed, Out), 0.0f);
		}
	}
}

ASwingingChandelier::ASwingingChandelier()
{
	PrimaryActorTick.bCanEverTick = true;

	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetMobility(EComponentMobility::Movable);
	RootComponent = Pivot;

	Hoop = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hoop"));
	Hoop->SetupAttachment(Pivot);
	Hoop->SetMobility(EComponentMobility::Movable);
	Hoop->SetRelativeLocation(FVector(0.0f, 0.0f, -800.0f));
	Hoop->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}

void ASwingingChandelier::BeginPlay()
{
	Super::BeginPlay();

	RestRotation = GetActorQuat();
	Length = FMath::Max(-Hoop->GetRelativeLocation().Z, 100.0f);

	// shots into the hoop or anything hanging off it push the whole thing
	OnTakePointDamage.AddDynamic(this, &ASwingingChandelier::OnPointDamage);
	OnTakeRadialDamage.AddDynamic(this, &ASwingingChandelier::OnRadialDamage);

	TArray<AActor*> Parts;
	GetAttachedActors(Parts, true, true);

	for (AActor* Part : Parts)
	{
		Part->OnTakePointDamage.AddDynamic(this, &ASwingingChandelier::OnPointDamage);
		Part->OnTakeRadialDamage.AddDynamic(this, &ASwingingChandelier::OnRadialDamage);

		if (Part->ActorHasTag(DangleTag))
		{
			FChandelierDangle& Dangle = Dangles.AddDefaulted_GetRef();
			Dangle.Actor = Part;
			Dangle.RestRotation = Part->GetRootComponent()->GetRelativeRotation().Quaternion();

			// its length: from where it hangs down to the lowest thing hanging off it, plus a bit for the cage itself
			TArray<AActor*> Below;
			Part->GetAttachedActors(Below, true, true);
			float Lowest = Part->GetActorLocation().Z;

			for (const AActor* Piece : Below)
			{
				Lowest = FMath::Min(Lowest, Piece->GetActorLocation().Z);
			}

			Dangle.Length = FMath::Max(Part->GetActorLocation().Z - Lowest + 150.0f, 100.0f);
		}
	}
}

void ASwingingChandelier::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// a long frame would throw it: step in small pieces
	const float Step = FMath::Min(DeltaSeconds, 1.0f / 30.0f);
	const float Omega = 2.0f * PI / SwingPeriod;

	// gravity pulls it back under the pivot, the player's weight leans it over
	FVector2D Accel = -Angle * Omega * Omega - Speed * Damping;
	FeelPlayer(Step, Accel);

	Speed += Accel * Step;
	Angle += Speed * Step;
	Limit(Angle, Speed, FMath::DegreesToRadians(MaxAngle));

	SetActorRotation(TiltQuat(Angle) * RestRotation);

	SwingDangles(Step, Accel);
}

void ASwingingChandelier::FeelPlayer(float DeltaSeconds, FVector2D& Accel)
{
	const ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));

	if (!Player)
	{
		return;
	}

	const UPrimitiveComponent* Base = Cast<UPrimitiveComponent>(Player->GetMovementBaseObject());
	const bool bOn = Base && IsPart(Base->GetOwner());
	const FVector Offset = Player->GetActorLocation() - GetActorLocation();
	const float Omega = 2.0f * PI / SwingPeriod;

	if (bOn)
	{
		// the weight: leans toward the side the player stands on (torque of a downward force)
		Accel += FVector2D(-Offset.Y, Offset.X) / Length * Omega * Omega * PlayerWeight;

		if (!bPlayerOn)
		{
			// just landed: the fall's speed goes into the swing
			Speed += KickAround(GetActorLocation(), Length, Player->GetActorLocation(), LastPlayerVelocity, 0.0f) * LandKick;
		}
	}
	else if (bPlayerOn)
	{
		// just flew off: the shot that threw the player kicks the hoop the other way
		Speed += KickAround(GetActorLocation(), Length, Player->GetActorLocation(), -Player->GetVelocity(), 0.0f) * LaunchKick;
	}

	bPlayerOn = bOn;
	LastPlayerVelocity = Player->GetVelocity();
}

void ASwingingChandelier::SwingDangles(float DeltaSeconds, const FVector2D& HoopAccel)
{
	const float Omega = 2.0f * PI / DanglePeriod;
	const float MaxRadians = FMath::DegreesToRadians(DangleMaxAngle);
	const FQuat HoopRotation = GetActorQuat();

	for (FChandelierDangle& Dangle : Dangles)
	{
		AActor* Actor = Dangle.Actor.Get();

		if (!Actor)
		{
			continue;
		}

		// it lags behind the hoop: when the hoop speeds up one way, the cage swings back the other
		const FVector2D Accel = -Dangle.Angle * Omega * Omega - Dangle.Speed * DangleDamping - HoopAccel * DangleFollow;
		Dangle.Speed += Accel * DeltaSeconds;
		Dangle.Angle += Dangle.Speed * DeltaSeconds;
		Limit(Dangle.Angle, Dangle.Speed, MaxRadians);

		// the tilt is in world axes, the attachment turns with the hoop
		const FVector LocalAxis = HoopRotation.UnrotateVector(FVector(Dangle.Angle, 0.0f));
		const float Size = LocalAxis.Size();
		const FQuat Tilt = Size > UE_KINDA_SMALL_NUMBER ? FQuat(LocalAxis / Size, Size) : FQuat::Identity;

		Actor->SetActorRelativeRotation(Tilt * Dangle.RestRotation);
	}
}

FVector2D ASwingingChandelier::KickAround(const FVector& PivotLocation, float PendulumLength, const FVector& At, const FVector& Direction, float Strength) const
{
	// the torque of a push around the pivot, as a change of swing speed; Strength 0 means Direction is a velocity, used as is
	const FVector Push = Strength > 0.0f ? Direction.GetSafeNormal() * Strength : Direction;
	const FVector Torque = FVector::CrossProduct(At - PivotLocation, Push);
	return FVector2D(Torque.X, Torque.Y) / FMath::Square(PendulumLength);
}

void ASwingingChandelier::Push(const AActor* HitActor, const FVector& At, const FVector& Direction, float Strength)
{
	if (Strength <= 0.0f)
	{
		return;
	}

	// a pellet at the hoop's depth, square on, adds exactly ShotKick
	const float Kick = FMath::DegreesToRadians(ShotKick);

	// a cage takes most of the push itself and passes a little up to the hoop
	for (FChandelierDangle& Dangle : Dangles)
	{
		const AActor* Actor = Dangle.Actor.Get();

		if (Actor && HitActor && (HitActor == Actor || HitActor->IsAttachedTo(Actor)))
		{
			Dangle.Speed += KickAround(Actor->GetActorLocation(), Dangle.Length, At, Direction, Strength * Kick * Dangle.Length);
			Speed += KickAround(GetActorLocation(), Length, At, Direction, Strength * Kick * Length) * 0.3f;
			return;
		}
	}

	Speed += KickAround(GetActorLocation(), Length, At, Direction, Strength * Kick * Length);
}

void ASwingingChandelier::OnPointDamage(AActor* DamagedActor, float Damage, AController* InstigatedBy, FVector HitLocation, UPrimitiveComponent* HitComponent,
	FName BoneName, FVector ShotFromDirection, const UDamageType* DamageType, AActor* DamageCauser)
{
	// ShotFromDirection is the way the pellet was flying
	Push(DamagedActor, HitLocation, ShotFromDirection, Damage / DamageReference);
}

void ASwingingChandelier::OnRadialDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, FVector Origin, const FHitResult& HitInfo,
	AController* InstigatedBy, AActor* DamageCauser)
{
	const FVector At = HitInfo.bBlockingHit ? FVector(HitInfo.ImpactPoint) : DamagedActor->GetActorLocation();
	Push(DamagedActor, At, At - Origin, Damage / DamageReference * BlastScale);
}

bool ASwingingChandelier::IsPart(const AActor* Actor) const
{
	return Actor && (Actor == this || Actor->IsAttachedTo(this));
}

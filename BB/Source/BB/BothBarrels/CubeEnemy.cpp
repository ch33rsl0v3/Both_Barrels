// Both Barrels

#include "CubeEnemy.h"
#include "BloodSubsystem.h"
#include "CubeChunk.h"
#include "BlastBalls.h"
#include "TowerZone.h"
#include "BloodClot.h"
#include "RecoilCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACubeEnemy::ACubeEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	Body->SetStaticMesh(Cube.Object);

	// a pawn: pellets hit it, it bumps into walls and the player, blood splats don't land on other cubes
	Body->SetCollisionProfileName(TEXT("Pawn"));
	Body->SetGenerateOverlapEvents(false);

	// empty unless the blueprint gives it a mesh; only for looks
	Jaw = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Jaw"));
	Jaw->SetupAttachment(Body);
	Jaw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Jaw->SetGenerateOverlapEvents(false);

	for (TObjectPtr<UStaticMeshComponent>* Wing : { &WingRight, &WingLeft })
	{
		*Wing = CreateDefaultSubobject<UStaticMeshComponent>(Wing == &WingRight ? TEXT("WingRight") : TEXT("WingLeft"));
		(*Wing)->SetupAttachment(Body);
		(*Wing)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(*Wing)->SetGenerateOverlapEvents(false);
		(*Wing)->SetCastShadow(true);
	}

	ChunkClass = ACubeChunk::StaticClass();

	// flames: small fireballs that lick upward, one after another
	Flames = CreateDefaultSubobject<UBlastBalls>(TEXT("Flames"));
	Flames->SetupAttachment(Body);
	Flames->RiseSpeed = 170.0f;
	Flames->MaxDelay = 0.0f;
	Flames->GrowTime = 0.06f;
	Flames->Life = 0.35f;

	// the ice block: a plain cube around the skull, shown only while frozen
	IceBlock = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("IceBlock"));
	IceBlock->SetupAttachment(Body);
	IceBlock->SetStaticMesh(Cube.Object);
	IceBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	IceBlock->SetGenerateOverlapEvents(false);
	IceBlock->SetVisibility(false);
}

void ACubeEnemy::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// the left wing is the right one mirrored across the body
	WingRight->SetStaticMesh(WingMesh);
	WingLeft->SetStaticMesh(WingMesh);
	WingRight->SetRelativeLocation(WingShoulder);
	WingLeft->SetRelativeLocation(FVector(WingShoulder.X, -WingShoulder.Y, WingShoulder.Z));
	WingRight->SetRelativeScale3D(FVector(WingScale));
	WingLeft->SetRelativeScale3D(FVector(WingScale, -WingScale, WingScale));
	WingPhase = 0.0f;
	FlapWings(0.0f);
}

void ACubeEnemy::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;
	SpawnTime = GetWorld()->GetTimeSeconds();

	// the engine cube is 100 cm. Starts at zero and pops up in Tick
	SetActorScale3D(FVector(0.01f));

	Body->SetRenderCustomDepth(true);
	Body->SetCustomDepthStencilValue(EnemyStencil);
	Jaw->SetRenderCustomDepth(true);
	Jaw->SetCustomDepthStencilValue(EnemyStencil);
	WingRight->SetRenderCustomDepth(true);
	WingRight->SetCustomDepthStencilValue(EnemyStencil);
	WingLeft->SetRenderCustomDepth(true);
	WingLeft->SetCustomDepthStencilValue(EnemyStencil);

	if (FlameMaterial)
	{
		Flames->SetMaterial(0, FlameMaterial);
	}

	if (IceMaterial)
	{
		IceBlock->SetMaterial(0, IceMaterial);
	}

	IceBlock->SetRenderCustomDepth(true);
	IceBlock->SetCustomDepthStencilValue(IceStencil);
	WingPhase = FMath::FRand();

	NoiseSeed = FVector(FMath::FRandRange(0.0f, 1000.0f), FMath::FRandRange(0.0f, 1000.0f), FMath::FRandRange(0.0f, 1000.0f));
	PreferredHeight = FMath::FRandRange(HeightAbovePlayer.X, HeightAbovePlayer.Y);
	NextDartTime = SpawnTime + FMath::FRandRange(DartInterval.X, DartInterval.Y);
	NextAttackTime = SpawnTime + FMath::FRandRange(AttackInterval.X, AttackInterval.Y);

	// a cube tumbles all the time, a skull only when something hits it
	BaseSpin = bFacePlayer ? FRotator::ZeroRotator : FRotator(FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-60.0f, 60.0f));
	Spin = BaseSpin;
}

void ACubeEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bDead)
	{
		return;
	}

	// pop in: overshoots a little and settles
	const float Age = GetWorld()->GetTimeSeconds() - SpawnTime;
	const float Pop = Age < 0.35f ? FMath::InterpEaseOut(0.01f, 1.0f, Age / 0.35f, 3.0f) * (1.0f + 0.15f * FMath::Sin(Age / 0.35f * PI)) : 1.0f;
	// winding up for an attack it swells, a warning you can read from far away
	const float Swell = Phase == EAttackPhase::WindUp ? 1.0f + WindUpSwell * FMath::Clamp(PhaseTime / WindUpTime, 0.0f, 1.0f) : 1.0f;
	SetActorScale3D(FVector(Size / 100.0f * Pop * Swell));

	if (FreezeLeft > 0.0f)
	{
		// in the ice: it falls like a stone until the ice breaks
		FreezeLeft -= DeltaSeconds;
		Fall(DeltaSeconds);

		if (FreezeLeft <= 0.0f)
		{
			FreezeLeft = 0.0f;
			SetFrozenLook(false);

			if (ThawSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, ThawSound, GetActorLocation(), 0.7f, FMath::FRandRange(1.2f, 1.4f));
			}

			// back in the air with a flap
			Velocity = FVector(0.0f, 0.0f, FlySpeed);
		}
	}
	else
	{
		// while it winds up or strikes, the attack steers it
		if (!UpdateAttack(DeltaSeconds))
		{
			Fly(DeltaSeconds);
		}

		// nobody sees the jaw and wings of a skull behind you
		if (WasRecentlyRendered(0.2f))
		{
			MoveJaw(DeltaSeconds);
			FlapWings(DeltaSeconds);
		}
	}

	Burn(DeltaSeconds);

	// the fire may have killed it
	if (bDead)
	{
		return;
	}

	// the hit flash fades fast, the material reads it as custom primitive data 1
	if (Flash > 0.0f)
	{
		Flash = FMath::Max(Flash - DeltaSeconds * 8.0f, 0.0f);
		Body->SetCustomPrimitiveDataFloat(1, Flash);
		Jaw->SetCustomPrimitiveDataFloat(1, Flash);
		WingRight->SetCustomPrimitiveDataFloat(1, Flash);
		WingLeft->SetCustomPrimitiveDataFloat(1, Flash);
	}
}

void ACubeEnemy::Fly(float DeltaSeconds)
{
	const FVector Location = GetActorLocation();
	const float Now = GetWorld()->GetTimeSeconds();

	// wander: a smooth random direction from noise, flatter up and down than sideways
	const float T = Now * WanderRate;
	const FVector Wander(FMath::PerlinNoise1D(T + NoiseSeed.X), FMath::PerlinNoise1D(T + NoiseSeed.Y), 0.6f * FMath::PerlinNoise1D(T + NoiseSeed.Z));
	FVector Desired = Wander.GetSafeNormal() * FlySpeed;

	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);

	// the player left its floor: a moment later it gives up and flies back to where it came in, and waits there
	if (Player && HomeZone.IsValid() && !HomeZone->IsInside(Player->GetActorLocation()))
	{
		PlayerAwayTime += DeltaSeconds;
	}
	else
	{
		PlayerAwayTime = 0.0f;
	}

	// back home and waiting, it only needs a look ten times a second
	bool bResting = false;

	if (PlayerAwayTime > GiveUpDelay)
	{
		const FVector ToHome = HomePoint - Location;
		const float Distance = ToHome.Size();

		// far: straight home, a bit faster; close: just hangs around the spot
		Desired = Distance > 300.0f ? ToHome / Distance * FlySpeed * HomeSpeedScale : Desired * 0.4f + ToHome * 0.5f;
		bResting = Distance <= 300.0f;
	}
	// keep around the player: pulled in when far, pushed out when close
	else if (Player)
	{
		const FVector ToPlayer = Player->GetActorLocation() + FVector(0.0f, 0.0f, PreferredHeight) - Location;
		const float Distance = ToPlayer.Size();
		const FVector Toward = ToPlayer / FMath::Max(Distance, 1.0f);

		if (Distance > PlayerDistance.Y)
		{
			Desired += Toward * FlySpeed * FMath::Min((Distance - PlayerDistance.Y) / 500.0f, 2.0f);
		}
		else if (Distance < PlayerDistance.X)
		{
			Desired -= Toward * FlySpeed * 2.0f * (1.0f - Distance / PlayerDistance.X);
		}
	}

	SetActorTickInterval(bResting ? 0.1f : 0.0f);

	// pull up off the ground. The ground doesn't change fast: looked for every third frame, skulls spread over the frames
	if (bResting || (GFrameCounter + GetUniqueID()) % 3 == 0)
	{
		FHitResult Ground;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CubeGround), false, this);

		GroundLift = GetWorld()->LineTraceSingleByChannel(Ground, Location, Location - FVector(0.0f, 0.0f, MinGroundClearance + Size * 0.5f), ECC_WorldStatic, Params)
			? FlySpeed * (1.0f - Ground.Time) * 2.0f : 0.0f;
	}

	Desired.Z += GroundLift;

	Velocity = FMath::VInterpTo(Velocity, Desired, DeltaSeconds, Steering);

	// a jerk to a random side now and then
	if (Now >= NextDartTime)
	{
		Velocity += FMath::VRand() * DartSpeed;
		NextDartTime = Now + FMath::FRandRange(DartInterval.X, DartInterval.Y);
		Spin += FRotator(FMath::FRandRange(-200.0f, 200.0f), FMath::FRandRange(-200.0f, 200.0f), FMath::FRandRange(-200.0f, 200.0f));
	}

	// spinning calms down to its own pace after a hit or a jerk
	FRotator Rotation = (GetActorQuat() * (Spin * DeltaSeconds).Quaternion()).Rotator();
	Spin = FMath::RInterpTo(Spin, BaseSpin, DeltaSeconds, 1.5f);

	// a skull keeps turning back to stare at the player, never quite still
	if (bFacePlayer && Player)
	{
		FRotator Want = (Player->GetActorLocation() - Location).Rotation();
		Want.Pitch += FaceWobble * FMath::PerlinNoise1D(T * 2.0f + NoiseSeed.Z);
		Want.Yaw += FaceWobble * FMath::PerlinNoise1D(T * 2.0f + NoiseSeed.X);
		Want.Roll = FaceWobble * 1.5f * FMath::PerlinNoise1D(T * 1.5f + NoiseSeed.Y);

		Rotation = FMath::RInterpTo(Rotation, Want, DeltaSeconds, TurnSpeed);
	}

	// move and turn in one go, and bounce off whatever is in the way
	FHitResult Hit;
	SetActorLocationAndRotation(Location + Velocity * DeltaSeconds, Rotation, true, &Hit);

	if (Hit.bBlockingHit)
	{
		Velocity = Velocity.MirrorByVector(Hit.ImpactNormal) * 0.7f;
	}
}

void ACubeEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// never leave an attacker place taken
	if (bHoldsAttackSlot)
	{
		if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
		{
			Blood->EndAttack();
		}

		bHoldsAttackSlot = false;
	}

	Super::EndPlay(EndPlayReason);
}

bool ACubeEnemy::CanAttack(const ARecoilCharacter* Player) const
{
	if (!Player || Player->IsRunOver() || Player->IsChoosingUpgrade() || PlayerAwayTime > 0.0f)
	{
		return false;
	}

	const FVector Location = GetActorLocation();
	const FVector Target = Player->GetActorLocation();

	if (FVector::DistSquared(Location, Target) > FMath::Square(AttackRange))
	{
		return false;
	}

	// only from where the player can see it coming: no hits in the back from off screen
	const FVector Look = Player->GetControlRotation().Vector();

	if (FVector::DotProduct(Look, (Location - Target).GetSafeNormal()) < AttackViewCone)
	{
		return false;
	}

	// only at a player it can see: not through walls and floors
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SkullSight), false, this);
	return !GetWorld()->LineTraceSingleByChannel(Hit, Location, Target, ECC_Visibility, Params) || Hit.GetActor() == Player;
}

void ACubeEnemy::WarnPlayer(float Charge) const
{
	if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
	{
		Blood->Threaten(this, Charge);
	}
}

void ACubeEnemy::SetPhase(EAttackPhase NewPhase)
{
	// the place among the attackers is held through the wind-up and the strike only
	const bool bAttacking = NewPhase == EAttackPhase::WindUp || NewPhase == EAttackPhase::Strike;

	if (!bAttacking && bHoldsAttackSlot)
	{
		if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
		{
			Blood->EndAttack();
		}

		bHoldsAttackSlot = false;
	}

	Phase = NewPhase;
	PhaseTime = 0.0f;
}

void ACubeEnemy::CancelAttack()
{
	if (Phase == EAttackPhase::WindUp || Phase == EAttackPhase::Strike)
	{
		SetPartsStencil(EnemyStencil);
		SetPhase(EAttackPhase::Recover);
	}
}

void ACubeEnemy::SetPartsStencil(int32 Stencil)
{
	for (UStaticMeshComponent* Part : { Body.Get(), Jaw.Get(), WingRight.Get(), WingLeft.Get() })
	{
		Part->SetCustomDepthStencilValue(Stencil);
	}
}

void ACubeEnemy::FaceToward(const FVector& Direction, float DeltaSeconds, float Speed)
{
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Direction.Rotation(), DeltaSeconds, Speed));
}

bool ACubeEnemy::UpdateAttack(float DeltaSeconds)
{
	if (Attack == ESkullAttack::None)
	{
		return false;
	}

	ARecoilCharacter* Player = Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const float Now = GetWorld()->GetTimeSeconds();
	PhaseTime += DeltaSeconds;

	switch (Phase)
	{
	case EAttackPhase::Cruise:
	{
		if (Now < NextAttackTime)
		{
			return false;
		}

		UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>();

		// only a few attack at once: the rest wait their turn a moment and look again
		if (!CanAttack(Player) || !Blood || !Blood->TryStartAttack())
		{
			NextAttackTime = Now + 0.5f;
			return false;
		}

		bHoldsAttackSlot = true;
		SetPhase(EAttackPhase::WindUp);

		if (WindUpSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, WindUpSound, GetActorLocation(), 1.0f, FMath::FRandRange(0.9f, 1.1f));
		}

		return true;
	}

	case EAttackPhase::WindUp:
	{
		if (!Player || Player->IsRunOver())
		{
			CancelAttack();
			return false;
		}

		const float Alpha = FMath::Clamp(PhaseTime / WindUpTime, 0.0f, 1.0f);
		const FVector ToPlayer = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal();
		WarnPlayer(Alpha);

		// it stops wandering and stares; a rammer pulls back first, like a fist
		const FVector Want = Attack == ESkullAttack::Ram ? -ToPlayer * RamPullBack : FVector::ZeroVector;
		Velocity = FMath::VInterpTo(Velocity, Want, DeltaSeconds, 6.0f);

		// and trembles, harder toward the end
		FHitResult Hit;
		AddActorWorldOffset(Velocity * DeltaSeconds + FMath::VRand() * Size * 0.05f * Alpha, true, &Hit);
		FaceToward(ToPlayer, DeltaSeconds, 12.0f);

		// blinks in the warning colour, faster and faster
		const float Blink = FMath::Fmod(PhaseTime * (5.0f + 15.0f * Alpha), 1.0f);
		SetPartsStencil(Blink < 0.5f ? WarnStencil : EnemyStencil);

		// a spitter opens its jaw wide, a rammer grinds its teeth
		Scream = FMath::Max(Scream, Attack == ESkullAttack::Spit ? FMath::Min(Alpha * 1.5f, 1.0f) : 0.35f);

		if (PhaseTime < WindUpTime)
		{
			return true;
		}

		SetPartsStencil(EnemyStencil);

		if (StrikeSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, StrikeSound, GetActorLocation(), 1.0f, FMath::FRandRange(0.9f, 1.1f));
		}

		if (Attack == ESkullAttack::Ram)
		{
			// the charge goes where the player is about to be, and doesn't turn after that
			const FVector Aim = Player->GetActorLocation() + Player->GetVelocity() * RamLead;
			StrikeDirection = (Aim - GetActorLocation()).GetSafeNormal();
			SetPhase(EAttackPhase::Strike);
		}
		else
		{
			SpitClot(Player);
			SetPhase(EAttackPhase::Recover);
		}

		return true;
	}

	case EAttackPhase::Strike:
	{
		const FVector From = GetActorLocation();
		Velocity = StrikeDirection * RamSpeed;

		// once it has flown past, it is no threat any more
		if (Player && FVector::DotProduct(Player->GetActorLocation() - From, StrikeDirection) > 0.0f)
		{
			WarnPlayer(1.0f);
		}

		FHitResult Hit;
		AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);
		FaceToward(StrikeDirection, DeltaSeconds, 20.0f);

		// got the player: bumped into it, or passed close enough this frame
		if (Player && !Player->IsRunOver())
		{
			const float Reach = Size * 0.5f + Player->GetCapsuleComponent()->GetScaledCapsuleRadius() + 20.0f;

			if (Hit.GetActor() == Player || FMath::PointDistToSegment(Player->GetActorLocation(), From, GetActorLocation()) < Reach)
			{
				UGameplayStatics::ApplyDamage(Player, 1.0f, nullptr, this, nullptr);

				// and bounces off
				Velocity = -StrikeDirection * 700.0f + FVector(0.0f, 0.0f, 200.0f);
				Spin += FRotator(FMath::FRandRange(-300.0f, 300.0f), FMath::FRandRange(-300.0f, 300.0f), 0.0f);
				SetPhase(EAttackPhase::Recover);
				return true;
			}
		}

		// missed into a wall: a dazed bounce
		if (Hit.bBlockingHit)
		{
			Velocity = Velocity.MirrorByVector(Hit.ImpactNormal) * 0.35f;
			Spin += FRotator(FMath::FRandRange(-400.0f, 400.0f), FMath::FRandRange(-400.0f, 400.0f), FMath::FRandRange(-400.0f, 400.0f));
			Scream = 1.0f;
			SetPhase(EAttackPhase::Recover);
		}
		else if (PhaseTime >= RamTime)
		{
			SetPhase(EAttackPhase::Recover);
		}

		return true;
	}

	case EAttackPhase::Recover:
	{
		if (PhaseTime >= RecoverTime)
		{
			SetPhase(EAttackPhase::Cruise);
			NextAttackTime = Now + FMath::FRandRange(AttackInterval.X, AttackInterval.Y);
		}

		return false;
	}
	}

	return false;
}

void ACubeEnemy::SpitClot(const ARecoilCharacter* Player)
{
	Scream = 1.0f;

	if (!ClotClass || !Player)
	{
		return;
	}

	// out of the mouth, toward where the player is going, a bit high so the sag brings it down on target
	const FVector Mouth = GetActorLocation() + GetActorForwardVector() * Size * 0.45f;
	const FVector Aim = Player->GetActorLocation() + Player->GetVelocity() * SpitLead;
	const FVector Direction = (Aim - Mouth).GetSafeNormal();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ABloodClot* Clot = GetWorld()->SpawnActor<ABloodClot>(ClotClass, Mouth, Direction.Rotation(), SpawnParams);

	if (Clot)
	{
		const float FlightTime = FVector::Dist(Aim, Mouth) / FMath::Max(SpitSpeed, 1.0f);
		Clot->Launch(Direction * SpitSpeed + FVector(0.0f, 0.0f, 0.5f * Clot->GetGravity() * FlightTime));
	}

	// the spit kicks it back
	Velocity = -Direction * 350.0f;
}

void ACubeEnemy::SetHome(ATowerZone* Zone, const FVector& Point)
{
	HomeZone = Zone;
	HomePoint = Point;

	// a higher floor sends tougher skulls that bleed more: climbing pays better than farming the bottom.
	// Set once, right after the spawn, before anything hit it
	if (Zone && !bDead && Health == MaxHealth)
	{
		MaxHealth *= Zone->GetHealthScale();
		Health = MaxHealth;
		BloodValue *= Zone->GetHealthScale();
	}
}

void ACubeEnemy::Ignite(float DamagePerSecond, float Duration, AController* By)
{
	if (bDead || FreezeLeft > 0.0f || DamagePerSecond <= 0.0f)
	{
		return;
	}

	if (BurnLeft <= 0.0f && IgniteSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, IgniteSound, GetActorLocation(), 0.8f, FMath::FRandRange(0.9f, 1.1f));
	}

	BurnLeft = FMath::Max(BurnLeft, Duration);
	BurnDamage = FMath::Max(BurnDamage, DamagePerSecond);
	BurnedBy = By;
}

void ACubeEnemy::Freeze(float Duration)
{
	if (bDead || Duration <= 0.0f)
	{
		return;
	}

	// no attacking from inside a block of ice
	CancelAttack();

	// the ice puts the fire out
	BurnLeft = 0.0f;
	BurnDamage = 0.0f;

	if (FreezeLeft <= 0.0f)
	{
		SetFrozenLook(true);

		if (FreezeSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, FreezeSound, GetActorLocation(), 0.9f, FMath::FRandRange(0.9f, 1.1f));
		}

		// it keeps a little of its swing, then gravity takes over
		Velocity *= 0.3f;
		Spin = FRotator(FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(-60.0f, 60.0f));
	}

	FreezeLeft = FMath::Max(FreezeLeft, Duration);
}

void ACubeEnemy::Fall(float DeltaSeconds)
{
	Velocity.Z -= FrozenGravity * DeltaSeconds;
	Velocity.X *= FMath::Max(0.0f, 1.0f - DeltaSeconds);
	Velocity.Y *= FMath::Max(0.0f, 1.0f - DeltaSeconds);

	FHitResult Hit;
	AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);

	// ice doesn't bounce much: a thud, a small hop, then it lies there
	if (Hit.bBlockingHit)
	{
		Velocity = Velocity.MirrorByVector(Hit.ImpactNormal) * 0.25f;
		Spin *= 0.5f;

		if (Hit.ImpactNormal.Z > 0.7f && Velocity.Size() < 80.0f)
		{
			Velocity = FVector::ZeroVector;
		}
	}

	AddActorLocalRotation(Spin * DeltaSeconds);
	Spin = FMath::RInterpTo(Spin, FRotator::ZeroRotator, DeltaSeconds, 1.5f);
}

void ACubeEnemy::Burn(float DeltaSeconds)
{
	if (BurnLeft <= 0.0f)
	{
		return;
	}

	BurnLeft -= DeltaSeconds;

	// a new flame somewhere on the skull every few hundredths of a second
	FlameClock -= DeltaSeconds;

	if (FlameClock <= 0.0f)
	{
		FlameClock = 0.045f;
		const FVector Where = GetActorLocation() + FMath::VRand() * Size * FMath::FRandRange(0.1f, 0.4f);
		Flames->Pop(Where, Size * FMath::FRandRange(0.15f, 0.28f));
	}

	// the damage comes in small bites, twice a second
	BurnClock += DeltaSeconds;

	if (BurnClock >= 0.5f)
	{
		BurnClock -= 0.5f;
		AController* By = BurnedBy.Get();
		UGameplayStatics::ApplyDamage(this, BurnDamage * 0.5f, By, By ? By->GetPawn() : nullptr, nullptr);
	}

	if (BurnLeft <= 0.0f)
	{
		BurnDamage = 0.0f;
	}
}

void ACubeEnemy::SetFrozenLook(bool bFrozen)
{
	const int32 Stencil = bFrozen ? IceStencil : EnemyStencil;

	for (UStaticMeshComponent* Part : { Body.Get(), Jaw.Get(), WingRight.Get(), WingLeft.Get() })
	{
		Part->SetCustomDepthStencilValue(Stencil);
	}

	// the block fits around the skull's own mesh, a bit bigger, a bit crooked
	if (bFrozen && Body->GetStaticMesh())
	{
		const FBoxSphereBounds Bounds = Body->GetStaticMesh()->GetBounds();
		IceBlock->SetRelativeLocation(Bounds.Origin);
		IceBlock->SetRelativeScale3D(Bounds.BoxExtent * 2.0f / 100.0f * 1.15f);
		IceBlock->SetRelativeRotation(FRotator(FMath::FRandRange(-8.0f, 8.0f), FMath::FRandRange(-8.0f, 8.0f), FMath::FRandRange(-8.0f, 8.0f)));
	}

	IceBlock->SetVisibility(bFrozen);
}

void ACubeEnemy::MoveJaw(float DeltaSeconds)
{
	if (!Jaw->GetStaticMesh())
	{
		return;
	}

	// chatters in bursts: noise decides when, a fast sine does the clacking
	const float Now = GetWorld()->GetTimeSeconds();
	const float Burst = FMath::Clamp(FMath::PerlinNoise1D(Now * 0.8f + NoiseSeed.Y) * 2.0f + 0.3f, 0.0f, 1.0f);
	const float Clack = 0.5f + 0.5f * FMath::Sin(Now * JawChatterRate * 2.0f * PI);

	Scream = FMath::Max(Scream - DeltaSeconds * 2.5f, 0.0f);
	const float Open = FMath::Max(Burst * Clack * 0.6f, Scream);

	// the hinge is the jaw's origin: dropping it is a negative pitch
	Jaw->SetRelativeRotation(FRotator(-JawOpenAngle * Open, 0.0f, 0.0f));
}

void ACubeEnemy::FlapWings(float DeltaSeconds)
{
	if (!WingMesh)
	{
		return;
	}

	// beats faster the faster it flies; a hit makes it flail
	const float Hurry = FMath::Clamp(Velocity.Size() / FMath::Max(FlySpeed, 1.0f), 0.0f, 2.0f);
	WingPhase = FMath::Fmod(WingPhase + DeltaSeconds * WingFlapRate * (0.75f + 0.45f * Hurry + Scream), 1.0f);

	// a quick hard downstroke and a slower upstroke: the sine is pushed toward the bottom of the beat
	const float Wave = FMath::Sin(WingPhase * 2.0f * PI);
	const float Beat = Wave >= 0.0f ? Wave : -FMath::Pow(-Wave, 0.6f);
	const float Up = WingDihedral + WingFlapAngle * Beat;

	// the right wing reaches along +Y, where a positive roll lowers it; the mirrored left one is the other way round
	WingRight->SetRelativeRotation(FRotator(0.0f, -WingSweep, -Up));
	WingLeft->SetRelativeRotation(FRotator(0.0f, WingSweep, Up));
}

float ACubeEnemy::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead)
	{
		return 0.0f;
	}

	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

	FVector ShotDirection = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal() : FVector::ForwardVector;

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		ShotDirection = Point.ShotDirection.GetSafeNormal();
		Bleed(Point.HitInfo, ShotDirection);
	}

	Health -= Damage;

	// it gets rawer as it takes damage: the material shows more meat
	Body->SetCustomPrimitiveDataFloat(0, FMath::Clamp(1.0f - Health / MaxHealth, 0.0f, 1.0f) * 0.7f);
	Jaw->SetCustomPrimitiveDataFloat(0, FMath::Clamp(1.0f - Health / MaxHealth, 0.0f, 1.0f) * 0.7f);
	WingRight->SetCustomPrimitiveDataFloat(0, FMath::Clamp(1.0f - Health / MaxHealth, 0.0f, 1.0f) * 0.7f);
	WingLeft->SetCustomPrimitiveDataFloat(0, FMath::Clamp(1.0f - Health / MaxHealth, 0.0f, 1.0f) * 0.7f);

	if (Health <= 0.0f)
	{
		Die(ShotDirection);
	}

	return Damage;
}

void ACubeEnemy::Bleed(const FHitResult& Hit, const FVector& ShotDirection)
{
	UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>();

	// knocked along the shot, spun by it
	Velocity += ShotDirection * KnockPerPellet;
	Spin += FRotator(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-90.0f, 90.0f));
	Flash = 1.0f;
	Scream = 1.0f;

	// shot while winding up: the attack is knocked out of it
	if (Phase == EAttackPhase::WindUp)
	{
		CancelAttack();
	}

	if (Blood)
	{
		// a wound on the cube where the pellet went in
		Blood->SplatOnSurface(PickSplat(), Hit, FMath::FRandRange(WoundSize.X, WoundSize.Y));

		// blood thrown out the back onto whatever is behind: a little spread, falling a little
		if (FMath::FRand() < HitSplatChance)
		{
			const FVector Direction = FMath::VRandCone(ShotDirection, FMath::DegreesToRadians(25.0f)) - FVector(0.0f, 0.0f, 0.25f);
			Blood->SplatAlong(PickSplat(), Hit.ImpactPoint, Direction, HitSplatReach, FMath::FRandRange(HitSplatSize.X, HitSplatSize.Y), this);
		}
	}

	// one spray and one sound per blast, not one per pellet
	if (LastHitFrame == GFrameCounter)
	{
		return;
	}

	LastHitFrame = GFrameCounter;

	if (HitSpray)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitSpray, Hit.ImpactPoint, ShotDirection.Rotation());
	}

	if (HitSounds.Num() > 0)
	{
		UGameplayStatics::PlaySoundAtLocation(this, HitSounds[FMath::RandRange(0, HitSounds.Num() - 1)], Hit.ImpactPoint, 1.0f, FMath::FRandRange(0.9f, 1.15f));
	}
}

void ACubeEnemy::Die(const FVector& ShotDirection)
{
	CancelAttack();
	bDead = true;

	UWorld* World = GetWorld();
	const FVector Center = GetActorLocation();

	Body->SetVisibility(false, true);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (DeathBurst)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DeathBurst, Center, ShotDirection.Rotation());
	}

	if (DeathSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DeathSound, Center, 1.0f, FMath::FRandRange(0.92f, 1.08f));
	}

	// blood all around, more of it along the shot, and a pool right below
	if (UBloodSubsystem* Blood = World->GetSubsystem<UBloodSubsystem>())
	{
		for (int32 Index = 0; Index < DeathSplats; ++Index)
		{
			const FVector Direction = FMath::VRand() + ShotDirection * 0.9f;
			Blood->SplatAlong(PickSplat(), Center, Direction, DeathSplatReach, FMath::FRandRange(DeathSplatSize.X, DeathSplatSize.Y), this);
		}

		Blood->SplatAlong(PickSplat(), Center, FVector::DownVector, DeathSplatReach * 2.0f, DeathSplatSize.Y * 1.3f, this);

		Blood->OnKill.Broadcast(Center, Size);
		Blood->OnBloodEarned.Broadcast(BloodValue);
	}

	if (ChunkClass)
	{
		ThrowWings(ShotDirection);

		if (GibPieces.Num() > 0)
		{
			ThrowPieces(ShotDirection);
		}
		else
		{
			ThrowCubeGrid(ShotDirection);
		}
	}

	// hit stop: the world almost freezes for a moment. Timers run on game time, so the wait is scaled down too.
	// Not after the player died: the death slow motion owns the clock then
	auto RunIsOver = [](const UWorld* InWorld)
	{
		const ARecoilCharacter* Runner = Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(InWorld, 0));
		return Runner && Runner->IsRunOver();
	};

	if (HitStopTime > 0.0f && !RunIsOver(World))
	{
		UGameplayStatics::SetGlobalTimeDilation(this, HitStopSpeed);

		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(World, [World, RunIsOver]()
		{
			if (!RunIsOver(World))
			{
				UGameplayStatics::SetGlobalTimeDilation(World, 1.0f);
			}
		}), HitStopTime * HitStopSpeed, false);
	}

	SetLifeSpan(0.5f);
}

UMaterialInterface* ACubeEnemy::PickSplat() const
{
	return BloodDecals.Num() > 0 ? BloodDecals[FMath::RandRange(0, BloodDecals.Num() - 1)].Get() : nullptr;
}

void ACubeEnemy::ThrowCubeGrid(const FVector& ShotDirection)
{
	// a grid of chunks, each flying out from the middle and along the shot
	UWorld* World = GetWorld();
	const FVector Center = GetActorLocation();
	const FTransform CubeTransform = GetActorTransform();

	const float Step = Size / ChunksPerSide;

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (int32 X = 0; X < ChunksPerSide; ++X)
	{
		for (int32 Y = 0; Y < ChunksPerSide; ++Y)
		{
			for (int32 Z = 0; Z < ChunksPerSide; ++Z)
			{
				const FVector Local = (FVector(X, Y, Z) + 0.5f) * Step - Size * 0.5f;
				const FVector Location = CubeTransform.TransformPositionNoScale(Local);

				ACubeChunk* Chunk = World->SpawnActor<ACubeChunk>(ChunkClass, Location, GetActorRotation(), SpawnParams);

				if (!Chunk)
				{
					continue;
				}

				// inner pieces are rawer than the skin
				const bool bInner = X > 0 && Y > 0 && Z > 0 && X < ChunksPerSide - 1 && Y < ChunksPerSide - 1 && Z < ChunksPerSide - 1;
				const float Flesh = bInner ? 1.0f : FMath::FRandRange(0.3f, 0.75f);

				Chunk->Init(Step * FMath::FRandRange(0.75f, 1.0f), Body->GetMaterial(0), Flesh, EnemyStencil, BloodDecals, ChunkSounds);

				const FVector Out = (Location - Center).GetSafeNormal();
				UStaticMeshComponent* ChunkMesh = Chunk->GetMesh();
				ChunkMesh->SetPhysicsLinearVelocity(Velocity * 0.5f + Out * ChunkBurstSpeed * FMath::FRandRange(0.6f, 1.4f)
					+ ShotDirection * ChunkShotPush * FMath::FRandRange(0.4f, 1.1f) + FVector(0.0f, 0.0f, 250.0f));
				ChunkMesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(200.0f, 900.0f));
			}
		}
	}
}

void ACubeEnemy::ThrowWings(const FVector& ShotDirection)
{
	if (!WingMesh)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (UStaticMeshComponent* Wing : { WingRight.Get(), WingLeft.Get() })
	{
		const FTransform WingTransform = Wing->GetComponentTransform();
		ACubeChunk* Chunk = GetWorld()->SpawnActor<ACubeChunk>(ChunkClass, WingTransform.GetLocation(), WingTransform.Rotator(), SpawnParams);

		if (!Chunk)
		{
			continue;
		}

		Chunk->InitPiece(WingMesh, WingTransform.GetScale3D(), Wing->GetMaterial(0), nullptr, 0.0f, EnemyStencil, BloodDecals, ChunkSounds);

		// torn off sideways, tumbling like a leaf
		const FVector Out = (Wing->Bounds.Origin - GetActorLocation()).GetSafeNormal();
		UStaticMeshComponent* ChunkMesh = Chunk->GetMesh();
		ChunkMesh->SetPhysicsLinearVelocity(Velocity * 0.5f + Out * ChunkBurstSpeed * 0.8f + ShotDirection * ChunkShotPush * 0.5f + FVector(0.0f, 0.0f, 300.0f));
		ChunkMesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(300.0f, 700.0f));
		ChunkMesh->SetLinearDamping(1.5f);
	}
}

void ACubeEnemy::ThrowPieces(const FVector& ShotDirection)
{
	// the shards start exactly where they were in the body and fly out from its middle, and along the shot
	UWorld* World = GetWorld();
	const FVector Center = GetActorLocation();
	const FTransform BodyTransform = GetActorTransform();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for (UStaticMesh* Piece : GibPieces)
	{
		if (!Piece)
		{
			continue;
		}

		ACubeChunk* Chunk = World->SpawnActor<ACubeChunk>(ChunkClass, BodyTransform.GetLocation(), BodyTransform.Rotator(), SpawnParams);

		if (!Chunk)
		{
			continue;
		}

		Chunk->InitPiece(Piece, BodyTransform.GetScale3D(), Body->GetMaterial(0), GibCutMaterial, FMath::FRandRange(0.2f, 0.55f), EnemyStencil, BloodDecals, ChunkSounds);

		// where this shard sits in the body decides which way it flies
		const FVector PieceCenter = BodyTransform.TransformPosition(Piece->GetBounds().Origin);
		const FVector Out = (PieceCenter - Center).GetSafeNormal();

		UStaticMeshComponent* ChunkMesh = Chunk->GetMesh();
		ChunkMesh->SetPhysicsLinearVelocity(Velocity * 0.5f + Out * ChunkBurstSpeed * FMath::FRandRange(0.7f, 1.4f)
			+ ShotDirection * ChunkShotPush * FMath::FRandRange(0.4f, 1.1f) + FVector(0.0f, 0.0f, 250.0f));
		ChunkMesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(200.0f, 900.0f));
	}
}

// Both Barrels

#include "GlassWidow.h"
#include "BloodClot.h"
#include "BloodSubsystem.h"
#include "BossTitle.h"
#include "CreatureEffects.h"
#include "RecoilCharacter.h"
#include "TowerZone.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "NiagaraFunctionLibrary.h"

namespace WidowFeel
{
	// coming out of the window: it pushes through the wall into the shaft
	constexpr float EntranceTime = 1.2f;
	constexpr float ScreechDelay = 0.35f;

	// the entrance shot, in real seconds: slow, then back to speed; the view leans to the window for the first part
	constexpr float ShotSlow = 0.35f;
	constexpr float ShotHold = 0.8f;
	constexpr float ShotRamp = 0.6f;
	constexpr float ShotLean = 1.1f;
	constexpr float LeanSpeed = 5.0f;

	// falling down the shaft when it dies
	constexpr float FallGravity = 1800.0f;
	constexpr float FallPush = 180.0f;

	// a lost leg falls like this
	constexpr float PieceGravity = 1500.0f;
	constexpr float PieceLife = 6.0f;

	// it shakes a little while it winds up
	constexpr float WindUpTremble = 18.0f;

	// reaching a crawl target, giving up on one
	constexpr float ArriveDistance = 120.0f;
	constexpr float CrawlGiveUp = 4.0f;
}

AGlassWidow::AGlassWidow()
{
	PrimaryActorTick.bCanEverTick = true;

	Center = CreateDefaultSubobject<USceneComponent>(TEXT("Center"));
	RootComponent = Center;

	// shots trace by object type: everything is a query-only WorldDynamic the player flies through.
	// Tagged Flesh so the shotgun leaves no holes or sparks on it: the glass makes its own
	auto MakePart = [this](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Center);
		Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Part->SetCollisionObjectType(ECC_WorldDynamic);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->ComponentTags.Add(TEXT("Flesh"));
		return Part;
	};

	Body = MakePart(TEXT("Body"));
	Rose = MakePart(TEXT("Rose"));
	Mask = MakePart(TEXT("Mask"));

	Effects = CreateDefaultSubobject<UCreatureEffects>(TEXT("Effects"));
	Effects->bEnemy = true;
	Effects->FreezeScale = 0.5f;
	Effects->ThawImmunity = 5.0f;

	for (int32 Leg = 0; Leg < 8; ++Leg)
	{
		Femurs.Add(MakePart(*FString::Printf(TEXT("Femur%d"), Leg)));
		Tibias.Add(MakePart(*FString::Printf(TEXT("Tibia%d"), Leg)));
	}

	Web = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Web"));
	Web->SetupAttachment(Center);
	Web->SetUsingAbsoluteLocation(true);
	Web->SetUsingAbsoluteRotation(true);
	Web->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Web->SetCastShadow(false);

	WindowWeb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WindowWeb"));
	WindowWeb->SetupAttachment(Center);
	WindowWeb->SetUsingAbsoluteLocation(true);
	WindowWeb->SetUsingAbsoluteRotation(true);
	WindowWeb->SetUsingAbsoluteScale(true);
	WindowWeb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WindowWeb->SetCastShadow(false);

	WindowBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("WindowBlock"));
	WindowBlock->SetupAttachment(Center);
	WindowBlock->SetUsingAbsoluteLocation(true);
	WindowBlock->SetUsingAbsoluteRotation(true);
	WindowBlock->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	WindowBlock->SetCollisionObjectType(ECC_Destructible);
	WindowBlock->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	WindowBlock->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	WindowBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WebBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("WebBlock"));
	WebBlock->SetupAttachment(Center);
	WebBlock->SetUsingAbsoluteLocation(true);
	WebBlock->SetUsingAbsoluteRotation(true);
	WebBlock->SetBoxExtent(FVector(1450.0f, 1450.0f, 40.0f));
	WebBlock->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	WebBlock->SetCollisionObjectType(ECC_Destructible);
	WebBlock->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	WebBlock->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// left side front to back, then the right side: from the model (widow.json)
	for (const float Side : { -1.0f, 1.0f })
	{
		for (int32 Index = 0; Index < 4; ++Index)
		{
			LegRoots.Add(FVector(90.0f - Index * 60.0f, Side * 80.0f, 60.0f));
		}
	}
}

void AGlassWidow::BeginPlay()
{
	Super::BeginPlay();

	Health = MaxHealth;

	// the body burns and freezes, the webs don't
	TArray<UPrimitiveComponent*> EffectParts = { Body, Rose, Mask };

	for (int32 Leg = 0; Leg < Femurs.Num(); ++Leg)
	{
		EffectParts.Add(Femurs[Leg]);
		EffectParts.Add(Tibias[Leg]);
	}

	Effects->SetParts(EffectParts);

	// behind its window it is out of reach of fire, ice and bolts until it comes out
	Effects->SetReachable(false);

	RoseGlass = Rose->CreateDynamicMaterialInstance(0);
	MaskGlass = Mask->CreateDynamicMaterialInstance(0);

	if (RoseGlass)
	{
		RoseGlass->SetScalarParameterValue(TEXT("Broken"), 0.0f);
	}

	// the web sits in the hole of the ring above
	Web->SetWorldLocationAndRotation(FVector(0.0f, 0.0f, FloorTop - 60.0f), FRotator::ZeroRotator);
	WebBlock->SetWorldLocationAndRotation(FVector(0.0f, 0.0f, FloorTop - 60.0f), FRotator::ZeroRotator);

	// the nest: in the middle of its window, up the wall
	if (EntranceWindow)
	{
		const FVector Window = EntranceWindow->GetActorLocation();
		NestPhi = FMath::Atan2(Window.Y, Window.X);
		NestHeight_ = Window.Z + NestHeight;

		// the same web as over the hole above, squeezed into the window's shape, just inside the glass
		FVector Origin, Extent;
		EntranceWindow->GetActorBounds(false, Origin, Extent);

		FVector Point, Normal;
		WallAt(NestPhi, Origin.Z, Point, Normal);

		const FVector Along = FVector::CrossProduct(FVector::UpVector, Normal).GetSafeNormal();
		const float HalfWidth = FMath::Abs(FVector::DotProduct(Extent, Along.GetAbs()));
		const FRotator Facing = FRotationMatrix::MakeFromZX(Normal, FVector::UpVector).Rotator();
		const FVector Where = FVector(Origin.X, Origin.Y, Origin.Z) + Normal * 40.0f;
		const float WebSize = FMath::Max(WebRadius, 1.0f);

		if (!WindowWeb->GetStaticMesh())
		{
			WindowWeb->SetStaticMesh(Web->GetStaticMesh());
		}

		WindowWeb->SetWorldLocationAndRotation(Where, Facing);
		WindowWeb->SetWorldScale3D(FVector(Extent.Z * 1.15f / WebSize, HalfWidth * 1.25f / WebSize, 1.0f));
		WindowBlock->SetWorldLocationAndRotation(Where, Facing);
		WindowBlock->SetBoxExtent(FVector(Extent.Z + 50.0f, HalfWidth + 50.0f, 40.0f));
	}
	else
	{
		NestPhi = FMath::Atan2(GetActorLocation().Y, GetActorLocation().X);
		NestHeight_ = GetActorLocation().Z;
	}

	Phi = NestPhi;
	Height = NestHeight_;
	Heading = 0.0f;
	Hover = -BodyHover;

	Planted.Init(FVector::ZeroVector, 8);
	StepFrom.Init(FVector::ZeroVector, 8);
	StepAlpha.Init(-1.0f, 8);
	LegLost.Init(false, 8);

	SetActorTransform(BodyTransform(Hover));
	PlantAllFeet();

	// behind its window it can't be seen or shot. Only the spider hides: the web over the shaft is there from the start
	Center->SetHiddenInGame(true, true);
	SetBodyShootable(false);
	WebBlock->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Web->SetHiddenInGame(false);
	WindowWeb->SetHiddenInGame(true);
}

// ---------- the wall ----------

float AGlassWidow::WallDistance(float InPhi) const
{
	// an octagon: the faces look along 0, 45, 90... degrees
	const float Step = PI / 4.0f;
	const float Face = FMath::RoundToFloat(InPhi / Step) * Step;
	return TowerApothem / FMath::Max(FMath::Cos(InPhi - Face), 0.5f);
}

void AGlassWidow::WallAt(float InPhi, float Z, FVector& OutPoint, FVector& OutNormal) const
{
	const FVector Radial(FMath::Cos(InPhi), FMath::Sin(InPhi), 0.0f);
	OutPoint = Radial * WallDistance(InPhi) + FVector(0.0f, 0.0f, Z);
	OutNormal = -Radial;
}

FTransform AGlassWidow::BodyTransform(float InHover) const
{
	FVector Point, Normal;
	WallAt(Phi, Height, Point, Normal);

	// heading 0 = up the wall, turning towards the tangent round the tower
	const FVector Tangent(-FMath::Sin(Phi), FMath::Cos(Phi), 0.0f);
	const FVector Forward = FVector::UpVector * FMath::Cos(Heading) + Tangent * FMath::Sin(Heading);

	return FTransform(FRotationMatrix::MakeFromZX(Normal, Forward).Rotator(), Point + Normal * InHover);
}

void AGlassWidow::PickCrawlTarget()
{
	const ARecoilCharacter* Player = GetPlayer();
	const float PlayerZ = Player ? Player->GetActorLocation().Z : Height;

	// somewhere along the wall near the player's height, never in the same place twice
	const float Swing = FMath::FRandRange(0.4f, 1.1f) * (FMath::RandBool() ? 1.0f : -1.0f);
	TargetPhi = FMath::UnwindRadians(Phi + Swing);
	TargetHeight = FMath::Clamp(PlayerZ + FMath::FRandRange(-1300.0f, 1300.0f), FloorBottom + 700.0f, FloorTop - 900.0f);
	CrawlTime = 0.0f;
}

bool AGlassWidow::CrawlTowards(float DeltaSeconds)
{
	const float Speed = CrawlSpeed * (Phase >= 3 ? LastPhaseSpeed : 1.0f);

	// distances on the wall: round the tower in cm of arc, and up
	const float Round = FMath::FindDeltaAngleRadians(Phi, TargetPhi) * WallDistance(Phi);
	const float Up = TargetHeight - Height;
	const float Left = FMath::Sqrt(Round * Round + Up * Up);

	CrawlTime += DeltaSeconds;

	if (Left < WidowFeel::ArriveDistance || CrawlTime > WidowFeel::CrawlGiveUp)
	{
		return true;
	}

	const float Move = FMath::Min(Speed * DeltaSeconds, Left);
	Phi = FMath::UnwindRadians(Phi + Round / Left * Move / WallDistance(Phi));
	Height += Up / Left * Move;

	// turn the head where it goes
	const float Want = FMath::Atan2(Round, Up);
	Heading += FMath::FindDeltaAngleRadians(Heading, Want) * FMath::Min(DeltaSeconds * 4.0f, 1.0f);
	return false;
}

// ---------- legs ----------

FVector AGlassWidow::FootTarget(const FTransform& BodyTM, int32 Leg, bool bTucked) const
{
	const float Side = Leg < 4 ? -1.0f : 1.0f;
	const int32 Index = Leg % 4;

	// the legs fan from front to back
	const float Angle = FMath::DegreesToRadians(52.0f - Index * 35.0f);
	const FVector Out(FMath::Sin(Angle), Side * FMath::Cos(Angle), 0.0f);
	const FVector Root = LegRoots.IsValidIndex(Leg) ? LegRoots[Leg] : FVector::ZeroVector;

	if (bTucked)
	{
		// in the air the legs fold in under the body
		return BodyTM.TransformPosition(Root + Out * FootSpread * 0.45f + FVector(0.0f, 0.0f, -120.0f));
	}

	const FVector Wanted = BodyTM.TransformPosition(Root + Out * FootSpread + FVector(0.0f, 0.0f, -BodyHover - Root.Z));
	const FVector Normal = BodyTM.GetUnitAxis(EAxis::Z);

	// feel for the wall: from in front of it, back into it
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WidowFoot), false, this);

	if (GetWorld()->LineTraceSingleByObjectType(Hit, Wanted + Normal * 400.0f, Wanted - Normal * 500.0f, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return Hit.ImpactPoint;
	}

	return Wanted;
}

void AGlassWidow::SetBodyShootable(bool bShootable)
{
	const ECollisionEnabled::Type Mode = bShootable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision;

	for (UStaticMeshComponent* Part : { Body.Get(), Rose.Get(), Mask.Get() })
	{
		Part->SetCollisionEnabled(Mode);
	}

	for (int32 Leg = 0; Leg < 8; ++Leg)
	{
		// a lost leg lies where it fell and stays out of the fight
		if (!LegLost.IsValidIndex(Leg) || !LegLost[Leg])
		{
			Femurs[Leg]->SetCollisionEnabled(Mode);
			Tibias[Leg]->SetCollisionEnabled(Mode);
		}
	}
}

void AGlassWidow::PlantAllFeet()
{
	const FTransform BodyTM = GetActorTransform();

	for (int32 Leg = 0; Leg < 8; ++Leg)
	{
		Planted[Leg] = FootTarget(BodyTM, Leg, false);
		StepAlpha[Leg] = -1.0f;
	}
}

void AGlassWidow::UpdateLegs(float DeltaSeconds, bool bAirborne)
{
	const FTransform BodyTM = GetActorTransform();
	const FVector Normal = BodyTM.GetUnitAxis(EAxis::Z);
	const float Speed = Phase >= 3 ? LastPhaseSpeed : 1.0f;

	// two groups take turns, like a real spider: never both stepping at once
	auto Group = [](int32 Leg) { return (Leg + Leg / 4) % 2; };
	bool bGroupStepping[2] = { false, false };

	for (int32 Leg = 0; Leg < 8; ++Leg)
	{
		if (StepAlpha[Leg] >= 0.0f)
		{
			bGroupStepping[Group(Leg)] = true;
		}
	}

	for (int32 Leg = 0; Leg < 8; ++Leg)
	{
		if (LegLost[Leg])
		{
			continue;
		}

		FVector Foot;

		if (bAirborne)
		{
			Foot = FootTarget(BodyTM, Leg, true);
			Planted[Leg] = Foot;
			StepAlpha[Leg] = -1.0f;
		}
		else
		{
			const FVector Target = FootTarget(BodyTM, Leg, false);

			if (StepAlpha[Leg] < 0.0f && FVector::Dist(Planted[Leg], Target) > StepDistance && !bGroupStepping[1 - Group(Leg)])
			{
				StepFrom[Leg] = Planted[Leg];
				StepAlpha[Leg] = 0.0f;
				bGroupStepping[Group(Leg)] = true;
			}

			if (StepAlpha[Leg] >= 0.0f)
			{
				StepAlpha[Leg] = FMath::Min(StepAlpha[Leg] + DeltaSeconds * Speed / StepTime, 1.0f);
				Foot = FMath::Lerp(StepFrom[Leg], Target, StepAlpha[Leg]) + Normal * FMath::Sin(StepAlpha[Leg] * PI) * StepLift;

				if (StepAlpha[Leg] >= 1.0f)
				{
					Planted[Leg] = Target;
					StepAlpha[Leg] = -1.0f;

					// iron tapping on glass, not every step
					if (Leg % 3 == 0)
					{
						Play(StepSound, Target, 0.8f, 0.15f);
					}
				}
			}
			else
			{
				Foot = Planted[Leg];
			}
		}

		const FVector Root = BodyTM.TransformPosition(LegRoots.IsValidIndex(Leg) ? LegRoots[Leg] : FVector::ZeroVector);
		const FVector Outward = (Root - BodyTM.GetLocation()).GetSafeNormal();
		SolveLeg(Leg, Root, Foot, (Normal + Outward * 0.35f).GetSafeNormal());
	}
}

void AGlassWidow::SolveLeg(int32 Leg, const FVector& Root, const FVector& Foot, const FVector& Away)
{
	const FVector ToFoot = Foot - Root;
	const float Reach = FemurLength + TibiaLength;
	const float Distance = FMath::Clamp(ToFoot.Size(), FMath::Abs(FemurLength - TibiaLength) + 1.0f, Reach - 1.0f);
	const FVector Direction = ToFoot.GetSafeNormal();

	// two-bone IK: the knee on the circle where both bones meet, on the side away from the wall
	const float Along = (FemurLength * FemurLength - TibiaLength * TibiaLength + Distance * Distance) / (2.0f * Distance);
	const float Up = FMath::Sqrt(FMath::Max(FemurLength * FemurLength - Along * Along, 0.0f));

	FVector Bend = Away - Direction * FVector::DotProduct(Away, Direction);
	Bend = Bend.IsNearlyZero() ? FVector::UpVector : Bend.GetSafeNormal();

	const FVector Knee = Root + Direction * Along + Bend * Up;

	Femurs[Leg]->SetWorldLocationAndRotation(Root, FRotationMatrix::MakeFromXZ(Knee - Root, Bend).Rotator());
	Tibias[Leg]->SetWorldLocationAndRotation(Knee, FRotationMatrix::MakeFromXZ(Foot - Knee, Bend).Rotator());
}

// ---------- fight ----------

ARecoilCharacter* AGlassWidow::GetPlayer() const
{
	return Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

bool AGlassWidow::IsPlayerOnFloor(const ARecoilCharacter* Player) const
{
	if (!Player || Player->IsRunOver())
	{
		return false;
	}

	const float Z = Player->GetActorLocation().Z;
	return Z > FloorBottom + 100.0f && Z < FloorTop + 200.0f;
}

void AGlassWidow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	StateTime += DeltaSeconds;
	UpdateFalling(DeltaSeconds);

	ARecoilCharacter* Player = GetPlayer();
	const bool bPlayerHere = IsPlayerOnFloor(Player);

	UpdateEntranceShot(Player);

	switch (State)
	{
	case EWidowState::Dormant:
		if (bPlayerHere)
		{
			StartEntrance();
		}
		return;

	case EWidowState::Dead:
		return;

	case EWidowState::Dying:
	{
		// off the wall and down the shaft, raining glass
		FallVelocity.Z -= WidowFeel::FallGravity * DeltaSeconds;
		const FVector From = GetActorLocation();
		const FVector To = From + FallVelocity * DeltaSeconds;

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(WidowFall), false, this);

		if (GetWorld()->LineTraceSingleByObjectType(Hit, From, To - FVector(0.0f, 0.0f, 150.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Params) && Hit.ImpactNormal.Z > 0.5f)
		{
			Land(Hit);
			return;
		}

		SetActorLocationAndRotation(To, GetActorRotation() + FallSpin * DeltaSeconds);
		UpdateLegs(DeltaSeconds, true);

		FallBurstClock -= DeltaSeconds;

		if (FallBurstClock <= 0.0f && HitBursts.Num() > 0)
		{
			FallBurstClock = 0.08f;
			Burst(HitBursts[FMath::RandRange(0, HitBursts.Num() - 1)], GetActorLocation() + FMath::VRand() * 300.0f);
		}
		return;
	}

	default:
		break;
	}

	UpdateThreads(DeltaSeconds);

	// the player went back down: the fight waits, the spider goes back to its window
	if (!bPlayerHere && State != EWidowState::Entrance && State != EWidowState::Waiting && State != EWidowState::Leap)
	{
		State = EWidowState::Waiting;
		StateTime = 0.0f;
		Phi = NestPhi;
		Height = NestHeight_;
		Heading = 0.0f;
		Hover = BodyHover;
		SetActorTransform(BodyTransform(Hover));
		PlantAllFeet();

		for (FWidowThread& Thread : Threads)
		{
			Thread.Age = ThreadLife;
		}
	}

	// frozen to the wall: it doesn't crawl, and an attack it was gathering waits for the thaw
	if (Effects->IsFrozen() && (State == EWidowState::Crawl || State == EWidowState::WindUp))
	{
		StateTime -= DeltaSeconds;
		return;
	}

	switch (State)
	{
	case EWidowState::Entrance:
	{
		// pushes in from behind the glass
		const float Alpha = FMath::Clamp(StateTime / WidowFeel::EntranceTime, 0.0f, 1.0f);
		Hover = FMath::Lerp(-BodyHover, BodyHover, FMath::InterpEaseOut(0.0f, 1.0f, Alpha, 2.0f));
		SetActorTransform(BodyTransform(Hover));
		UpdateLegs(DeltaSeconds, Alpha < 0.6f);

		if (StateTime - DeltaSeconds < WidowFeel::ScreechDelay && StateTime >= WidowFeel::ScreechDelay)
		{
			Play(ScreechSound, GetActorLocation(), LoudVolume, 0.0f);
		}

		if (Alpha >= 1.0f)
		{
			// out, and it spins the hole shut behind it
			if (EntranceWindow)
			{
				WindowWeb->SetHiddenInGame(false);
				WindowBlock->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			}

			State = EWidowState::Crawl;
			StateTime = 0.0f;
			PlantAllFeet();
			PickCrawlTarget();
			AttackCooldown = 2.0f;
			Effects->SetReachable(true);
		}
		break;
	}

	case EWidowState::Waiting:
		UpdateLegs(DeltaSeconds, false);

		if (bPlayerHere)
		{
			State = EWidowState::Crawl;
			StateTime = 0.0f;
			PickCrawlTarget();
			AttackCooldown = 2.0f;
		}
		break;

	case EWidowState::Crawl:
		if (CrawlTowards(DeltaSeconds))
		{
			PickCrawlTarget();
		}

		SetActorTransform(BodyTransform(Hover));
		UpdateLegs(DeltaSeconds, false);

		AttackCooldown -= DeltaSeconds * (Phase >= 3 ? LastPhaseSpeed : 1.0f);

		if (AttackCooldown <= 0.0f)
		{
			StartAttack();
		}
		break;

	case EWidowState::WindUp:
	{
		const float WindUp = Attack == EWidowAttack::Leap ? LeapWindUp : FanWindUp;
		const float Alpha = FMath::Clamp(StateTime / (WindUp / (Phase >= 3 ? LastPhaseSpeed : 1.0f)), 0.0f, 1.0f);

		WarnPlayer(Alpha);

		// it presses down against the wall and trembles; for a leap it sinks lower
		Hover = BodyHover * (1.0f - (Attack == EWidowAttack::Leap ? 0.45f : 0.2f) * Alpha);
		FTransform TM = BodyTransform(Hover);
		TM.AddToTranslation(FMath::VRand() * WidowFeel::WindUpTremble * Alpha);
		SetActorTransform(TM);
		UpdateLegs(DeltaSeconds, false);

		// turn the face to the player
		if (Player)
		{
			const FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
			const FVector Tangent(-FMath::Sin(Phi), FMath::Cos(Phi), 0.0f);
			const float Want = FMath::Atan2(FVector::DotProduct(ToPlayer, Tangent), ToPlayer.Z);
			Heading += FMath::FindDeltaAngleRadians(Heading, Want) * FMath::Min(DeltaSeconds * 6.0f, 1.0f);
		}

		if (Alpha >= 1.0f)
		{
			Hover = BodyHover;

			switch (Attack)
			{
			case EWidowAttack::Fan:
				DoFan();
				break;
			case EWidowAttack::Threads:
				DoThreads();
				break;
			case EWidowAttack::Leap:
				StartLeap();
				return;
			}

			State = EWidowState::Crawl;
			StateTime = 0.0f;
			AttackCooldown = FMath::FRandRange(AttackInterval.X, AttackInterval.Y);
			PickCrawlTarget();
		}
		break;
	}

	case EWidowState::Leap:
	{
		const float Alpha = FMath::Clamp(StateTime / LeapDuration, 0.0f, 1.0f);
		const FVector Location = FMath::Lerp(LeapFrom.GetLocation(), LeapTo.GetLocation(), Alpha) + FVector(0.0f, 0.0f, FMath::Sin(Alpha * PI) * LeapArc);
		const FQuat Rotation = FQuat::Slerp(LeapFrom.GetRotation(), LeapTo.GetRotation(), FMath::SmoothStep(0.2f, 0.8f, Alpha));
		SetActorLocationAndRotation(Location, Rotation);
		UpdateLegs(DeltaSeconds, Alpha < 0.85f);

		if (!bLeapHit && Player && FVector::DotProduct(Player->GetActorLocation() - Location, LeapTo.GetLocation() - LeapFrom.GetLocation()) > 0.0f)
		{
			WarnPlayer(1.0f);
		}

		// it flies through the player: one candle
		if (!bLeapHit && Player && FVector::Dist(Player->GetActorLocation(), Location) < LeapHitRadius)
		{
			bLeapHit = true;
			UGameplayStatics::ApplyDamage(Player, 1.0f, nullptr, this, nullptr);
		}

		if (Alpha >= 1.0f)
		{
			Phi = LeapEndPhi;
			Height = LeapEndHeight;
			Hover = BodyHover;
			SetActorTransform(BodyTransform(Hover));
			PlantAllFeet();
			Play(LandSound, GetActorLocation(), LoudVolume);
			Burst(BigBurst, GetActorLocation(), 0.6f);

			State = EWidowState::Crawl;
			StateTime = 0.0f;
			AttackCooldown = FMath::FRandRange(AttackInterval.X, AttackInterval.Y);
			PickCrawlTarget();
		}
		break;
	}

	default:
		break;
	}
}

void AGlassWidow::StartEntrance()
{
	State = EWidowState::Entrance;
	StateTime = 0.0f;
	bEntered = true;

	Center->SetHiddenInGame(false, true);
	WindowWeb->SetHiddenInGame(true);
	SetBodyShootable(true);
	WebBlock->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	// the picture window bursts: the glass is gone, a hole is left
	if (EntranceWindow)
	{
		const FVector Window = EntranceWindow->GetActorLocation();
		EntranceWindow->SetActorHiddenInGame(true);
		EntranceWindow->SetActorEnableCollision(false);

		FVector Point, Normal;
		WallAt(NestPhi, Window.Z, Point, Normal);

		for (int32 Piece = 0; Piece < 6; ++Piece)
		{
			Burst(BigBurst, Point + Normal * 100.0f + FVector(0.0f, 0.0f, 300.0f + Piece * 450.0f));
		}

		Play(WindowSound, Point + FVector(0.0f, 0.0f, NestHeight), LoudVolume * 1.5f, 0.0f);
	}

	// the player is usually looking down at the floor they shoot: the entrance must not happen behind their back
	FVector Point, Normal;
	WallAt(NestPhi, GetActorLocation().Z, Point, Normal);
	FocusPoint = Point + Normal * 200.0f;
	EntranceShotStart = FPlatformTime::Seconds();

	HoldZones(true);

	if (ARecoilCharacter* Player = GetPlayer())
	{
		if (APlayerController* PlayerController = Cast<APlayerController>(Player->GetController()))
		{
			UBossTitle* Title = CreateWidget<UBossTitle>(PlayerController, UBossTitle::StaticClass());
			Title->Open(Player->GetMenuArt(), BossName);
			Title->AddToViewport(5);
		}
	}
}

void AGlassWidow::UpdateEntranceShot(ARecoilCharacter* Player)
{
	using namespace WidowFeel;

	if (EntranceShotStart < 0.0)
	{
		return;
	}

	const float Since = static_cast<float>(FPlatformTime::Seconds() - EntranceShotStart);
	const bool bRunOver = !Player || Player->IsRunOver();

	// done, or the player died (the death slow motion owns the clock then)
	if (Since >= ShotHold + ShotRamp || bRunOver)
	{
		EntranceShotStart = -1.0;

		if (!bRunOver)
		{
			UGameplayStatics::SetGlobalTimeDilation(this, 1.0f);
		}

		return;
	}

	// set every frame: a hit stop in the middle would otherwise snap the world back to full speed
	const float Ramp = FMath::Clamp((Since - ShotHold) / ShotRamp, 0.0f, 1.0f);
	UGameplayStatics::SetGlobalTimeDilation(this, FMath::Lerp(ShotSlow, 1.0f, FMath::InterpEaseIn(0.0f, 1.0f, Ramp, 2.0f)));

	// the view leans to the window, softly: the mouse still turns it, it just gets pulled
	if (Since < ShotLean && !Player->IsChoosingUpgrade())
	{
		if (AController* Controller = Player->GetController())
		{
			const FRotator Current = Controller->GetControlRotation();
			const FRotator Wanted = (FocusPoint - Player->GetPawnViewLocation()).Rotation();
			const float Pull = LeanSpeed * (1.0f - Since / ShotLean);
			Controller->SetControlRotation(FMath::RInterpTo(Current, FRotator(Wanted.Pitch, Wanted.Yaw, Current.Roll), FApp::GetDeltaTime(), Pull));
		}
	}
}

void AGlassWidow::WarnPlayer(float Charge) const
{
	if (UBloodSubsystem* Blood = GetWorld()->GetSubsystem<UBloodSubsystem>())
	{
		Blood->Threaten(this, Charge);
	}
}

void AGlassWidow::StartAttack()
{
	// threads only at the end; a leap needs the player away from the wall it is on
	TArray<EWidowAttack> Options = { EWidowAttack::Fan, EWidowAttack::Fan, EWidowAttack::Leap };

	if (Phase >= 3)
	{
		Options.Add(EWidowAttack::Threads);
		Options.Add(EWidowAttack::Leap);
	}

	Attack = Options[FMath::RandRange(0, Options.Num() - 1)];
	State = EWidowState::WindUp;
	StateTime = 0.0f;

	Play(WindUpSound, GetActorLocation(), LoudVolume * 0.7f);
}

void AGlassWidow::DoFan()
{
	const ARecoilCharacter* Player = GetPlayer();

	if (!ShotClass || !Player)
	{
		return;
	}

	// out of the saint's mouth: the front of the mask
	const FVector Muzzle = GetActorTransform().TransformPosition(FVector(500.0f, 0.0f, 120.0f));
	const FVector Aim = (Player->GetActorLocation() + Player->GetVelocity() * 0.25f - Muzzle).GetSafeNormal();

	// the fan opens sideways; in the last phase a second row above and below
	const int32 Rows = Phase >= 3 ? 2 : 1;

	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const float Pitch = Rows > 1 ? (Row == 0 ? -8.0f : 8.0f) : 0.0f;
		const FVector RowAim = Aim.RotateAngleAxis(Pitch, FVector::CrossProduct(Aim, FVector::UpVector).GetSafeNormal());

		for (int32 Shot = 0; Shot < FanCount; ++Shot)
		{
			const float Yaw = FanCount > 1 ? FMath::Lerp(-FanSpread * 0.5f, FanSpread * 0.5f, Shot / float(FanCount - 1)) : 0.0f;
			const FVector Direction = RowAim.RotateAngleAxis(Yaw + (Row ? FanSpread / FanCount * 0.5f : 0.0f), FVector::UpVector);

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			if (ABloodClot* ShotActor = GetWorld()->SpawnActor<ABloodClot>(ShotClass, Muzzle, Direction.Rotation(), SpawnParams))
			{
				ShotActor->Launch(Direction * ShotSpeed);
			}
		}
	}

	Play(SpitSound, Muzzle, LoudVolume);
}

void AGlassWidow::StartLeap()
{
	const ARecoilCharacter* Player = GetPlayer();
	const FVector From = GetActorLocation();

	// through the player and on to the wall behind him
	FVector Through = Player ? Player->GetActorLocation() : FVector(0.0f, 0.0f, Height);
	FVector Direction = (Through - From).GetSafeNormal();

	// where the ray meets the tower's wall again: a circle a bit inside the octagon
	const float Radius = TowerApothem - BodyHover;
	const FVector2D P(From.X, From.Y);
	const FVector2D D(Direction.X, Direction.Y);
	const float A = D.SizeSquared();
	const float B = 2.0f * FVector2D::DotProduct(P, D);
	const float C = P.SizeSquared() - Radius * Radius;
	const float Disc = B * B - 4.0f * A * C;
	float Travel = 2.0f * Radius;

	if (A > KINDA_SMALL_NUMBER && Disc >= 0.0f)
	{
		Travel = (-B + FMath::Sqrt(Disc)) / (2.0f * A);
	}

	const FVector End = From + Direction * Travel;
	LeapEndPhi = FMath::Atan2(End.Y, End.X);
	LeapEndHeight = FMath::Clamp(End.Z, FloorBottom + 700.0f, FloorTop - 900.0f);

	LeapFrom = GetActorTransform();

	// land facing back the way it came, head up the wall
	const float SavedPhi = Phi, SavedHeight = Height;
	Phi = LeapEndPhi;
	Height = LeapEndHeight;
	LeapTo = BodyTransform(BodyHover);
	Phi = SavedPhi;
	Height = SavedHeight;

	LeapDuration = FVector::Dist(From, LeapTo.GetLocation()) / (LeapSpeed * (Phase >= 3 ? LastPhaseSpeed : 1.0f));
	bLeapHit = false;

	State = EWidowState::Leap;
	StateTime = 0.0f;
	Play(LeapSound, From, LoudVolume);
}

void AGlassWidow::DoThreads()
{
	const ARecoilCharacter* Player = GetPlayer();

	if (!ThreadMesh || !Player)
	{
		return;
	}

	for (int32 Index = 0; Index < ThreadsPerAttack; ++Index)
	{
		// a chord across the shaft, passing close to the player
		const FVector Near = Player->GetActorLocation() + FVector(FMath::FRandRange(-350.0f, 350.0f), FMath::FRandRange(-350.0f, 350.0f), FMath::FRandRange(-250.0f, 250.0f));
		const float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		const FVector Along(FMath::Cos(Angle), FMath::Sin(Angle), FMath::FRandRange(-0.15f, 0.15f));

		auto ToWall = [this, &Near](const FVector& Direction)
		{
			const FVector2D P(Near.X, Near.Y);
			const FVector2D D(Direction.X, Direction.Y);
			const float A = D.SizeSquared();
			const float B = 2.0f * FVector2D::DotProduct(P, D);
			const float C = P.SizeSquared() - TowerApothem * TowerApothem;
			const float Disc = FMath::Max(B * B - 4.0f * A * C, 0.0f);
			return Near + Direction * ((-B + FMath::Sqrt(Disc)) / (2.0f * FMath::Max(A, KINDA_SMALL_NUMBER)));
		};

		FWidowThread Thread;
		Thread.A = ToWall(Along);
		Thread.B = ToWall(-Along);

		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetStaticMesh(ThreadMesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetUsingAbsoluteScale(true);
		Mesh->SetupAttachment(Center);
		Mesh->RegisterComponent();
		Mesh->SetWorldLocationAndRotation(Thread.A, (Thread.B - Thread.A).Rotation());
		Mesh->SetWorldScale3D(FVector(FVector::Dist(Thread.A, Thread.B) / 100.0f, 1.0f, 1.0f));

		Thread.Mesh = Mesh;
		Threads.Add(Thread);
	}

	Play(ThreadSound, GetActorLocation(), LoudVolume);
}

void AGlassWidow::UpdateThreads(float DeltaSeconds)
{
	ARecoilCharacter* Player = GetPlayer();

	for (int32 Index = Threads.Num() - 1; Index >= 0; --Index)
	{
		FWidowThread& Thread = Threads[Index];
		Thread.Age += DeltaSeconds;

		bool bSnap = Thread.Age >= ThreadLife;

		// caught: the thread yanks you to a stop and snaps
		if (!bSnap && Player && FMath::PointDistToSegment(Player->GetActorLocation(), Thread.A, Thread.B) < ThreadGrabRadius)
		{
			UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
			Movement->Velocity = Movement->Velocity.GetSafeNormal() * ThreadCatchSpeed;
			bSnap = true;
			Play(SnapSound, Player->GetActorLocation(), 1.2f);
		}

		if (bSnap)
		{
			if (Thread.Mesh)
			{
				Thread.Mesh->DestroyComponent();
			}

			Threads.RemoveAt(Index);
		}
	}
}

void AGlassWidow::UpdateFalling(float DeltaSeconds)
{
	for (int32 Index = Falling.Num() - 1; Index >= 0; --Index)
	{
		FWidowFalling& Piece = Falling[Index];
		Piece.Age += DeltaSeconds;
		Piece.Velocity.Z -= WidowFeel::PieceGravity * DeltaSeconds;

		if (Piece.Mesh)
		{
			Piece.Mesh->SetWorldLocationAndRotation(Piece.Mesh->GetComponentLocation() + Piece.Velocity * DeltaSeconds, Piece.Mesh->GetComponentRotation() + Piece.Spin * DeltaSeconds);
		}

		if (Piece.Age > WidowFeel::PieceLife)
		{
			if (Piece.Mesh)
			{
				Piece.Mesh->SetVisibility(false);
			}

			Falling.RemoveAt(Index);
		}
	}
}

// ---------- damage ----------

float AGlassWidow::TakeDamage(float Damage, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// waiting in the nest for you to come back up it is out of the fight: no shooting it from below
	if (State == EWidowState::Dormant || State == EWidowState::Waiting || State == EWidowState::Dying || State == EWidowState::Dead || Damage <= 0.0f)
	{
		return 0.0f;
	}

	FVector Where = GetActorLocation();
	bool bEye = false;

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FHitResult& Hit = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo;
		Where = Hit.ImpactPoint;

		// the eye in the middle of the rose
		const FVector Eye = GetActorTransform().TransformPosition(EyeLocal);
		bEye = Hit.GetComponent() == Rose && FVector::Dist(Hit.ImpactPoint, Eye) < RoseRadius * EyeShare;
	}

	const float Dealt = Damage * (bEye ? EyeMultiplier : 1.0f);
	Health = FMath::Max(Health - Dealt, 0.0f);

	// glass flies off where it was hit
	if (HitBursts.Num() > 0)
	{
		Burst(HitBursts[FMath::RandRange(0, HitBursts.Num() - 1)], Where, bEye ? 1.6f : 1.0f);
	}

	if (bEye)
	{
		Play(EyeHitSound, Where, 1.4f);
	}
	else if (HitSounds.Num() > 0)
	{
		Play(HitSounds[FMath::RandRange(0, HitSounds.Num() - 1)], Where, 1.0f, 0.2f);
	}

	if (RoseGlass)
	{
		RoseGlass->SetScalarParameterValue(TEXT("Broken"), (1.0f - Health / MaxHealth) * MaxBrokenWhileAlive);
	}

	CheckPhase();

	if (Health <= 0.0f)
	{
		Die();
	}

	return Dealt;
}

void AGlassWidow::CheckPhase()
{
	if (Phase == 1 && Health <= MaxHealth * 2.0f / 3.0f)
	{
		// the saint's face cracks
		Phase = 2;

		if (MaskGlass)
		{
			MaskGlass->SetScalarParameterValue(TEXT("Crack"), 1.0f);
		}

		Burst(BigBurst, Mask->GetComponentLocation(), 0.7f);
		Play(CrackSound, Mask->GetComponentLocation(), LoudVolume);
	}

	if (Phase == 2 && Health <= MaxHealth / 3.0f)
	{
		// a leg snaps off; it gets faster and starts stringing threads
		Phase = 3;
		LoseLeg(LegToLose);
		Play(ScreechSound, GetActorLocation(), LoudVolume, 0.0f);
	}
}

void AGlassWidow::LoseLeg(int32 Leg)
{
	if (!LegLost.IsValidIndex(Leg) || LegLost[Leg])
	{
		return;
	}

	LegLost[Leg] = true;
	Play(CrackSound, Femurs[Leg]->GetComponentLocation(), LoudVolume);

	for (UStaticMeshComponent* Piece : { Femurs[Leg].Get(), Tibias[Leg].Get() })
	{
		Burst(BigBurst, Piece->GetComponentLocation(), 0.5f);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);

		FWidowFalling Fall;
		Fall.Mesh = Piece;
		Fall.Velocity = GetActorUpVector() * 400.0f + FMath::VRand() * 200.0f;
		Fall.Spin = FRotator(FMath::FRandRange(-200.0f, 200.0f), FMath::FRandRange(-200.0f, 200.0f), FMath::FRandRange(-200.0f, 200.0f));
		Falling.Add(Fall);
	}
}

void AGlassWidow::Die()
{
	State = EWidowState::Dying;
	StateTime = 0.0f;
	Effects->SetReachable(false);

	// the eye bursts, the rest of the rose with it
	const FVector Eye = GetActorTransform().TransformPosition(EyeLocal);
	Burst(BigBurst, Eye, 1.2f);
	Play(DeathSound, Eye, LoudVolume * 1.5f, 0.0f);

	if (RoseGlass)
	{
		RoseGlass->SetScalarParameterValue(TEXT("Broken"), 1.0f);
	}

	// it lets go of the wall
	FallVelocity = GetActorUpVector() * WidowFeel::FallPush + FVector(0.0f, 0.0f, 400.0f);
	FallSpin = FRotator(FMath::FRandRange(40.0f, 90.0f), FMath::FRandRange(-60.0f, 60.0f), FMath::FRandRange(30.0f, 80.0f));

	for (FWidowThread& Thread : Threads)
	{
		Thread.Age = ThreadLife;
	}

	UpdateThreads(0.0f);

	// the way up opens: the web tears
	Burst(BigBurst, Web->GetComponentLocation(), 1.5f);
	Play(SnapSound, Web->GetComponentLocation(), LoudVolume);
	Web->SetHiddenInGame(true);
	WebBlock->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	SetBodyShootable(false);
	HoldZones(false);

	if (ARecoilCharacter* Player = GetPlayer())
	{
		Player->GrantBossReward(RewardFlames);
	}
}

void AGlassWidow::Land(const FHitResult& Hit)
{
	State = EWidowState::Dead;

	// a heap: the body lies on its back on the ring, the legs are scattered glass
	SetActorLocationAndRotation(Hit.ImpactPoint + FVector(0.0f, 0.0f, 120.0f), FRotator(FMath::FRandRange(-20.0f, 20.0f), FMath::FRandRange(0.0f, 360.0f), FMath::FRandRange(-15.0f, 15.0f)));

	for (int32 Leg = 0; Leg < 8; ++Leg)
	{
		if (!LegLost[Leg])
		{
			Burst(BigBurst, Femurs[Leg]->GetComponentLocation(), 0.4f);
			Femurs[Leg]->SetVisibility(false);
			Tibias[Leg]->SetVisibility(false);
		}
	}

	Burst(BigBurst, Hit.ImpactPoint, 2.0f);
	Play(LandSound, Hit.ImpactPoint, LoudVolume * 1.5f, 0.0f);
	Play(DeathSound, Hit.ImpactPoint, LoudVolume, 0.0f);
}

void AGlassWidow::HoldZones(bool bHold)
{
	if (bHold)
	{
		// the zones of this floor stop sending skulls, the ones flying go away
		HeldZones.Reset();

		for (TActorIterator<ATowerZone> It(GetWorld()); It; ++It)
		{
			if (It->IsInside(FVector(0.0f, 0.0f, (FloorBottom + FloorTop) * 0.5f)))
			{
				It->SetHeld(true);
				HeldZones.Add(*It);
			}
		}
	}
	else
	{
		for (ATowerZone* Zone : HeldZones)
		{
			if (Zone)
			{
				Zone->SetHeld(false);
			}
		}

		HeldZones.Reset();
	}
}

void AGlassWidow::Burst(UNiagaraSystem* System, const FVector& Where, float Scale) const
{
	if (System)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, Where, FRotator::ZeroRotator, FVector(Scale));
	}
}

void AGlassWidow::Play(USoundBase* Sound, const FVector& Where, float Volume, float PitchSpread) const
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Where, Volume, 1.0f + FMath::FRandRange(-PitchSpread, PitchSpread));
	}
}

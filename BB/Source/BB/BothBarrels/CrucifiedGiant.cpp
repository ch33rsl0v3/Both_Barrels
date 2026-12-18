// Both Barrels

#include "CrucifiedGiant.h"
#include "BloodSubsystem.h"
#include "CreatureEffects.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "PhysicsEngine/PhysicsConstraintComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

ACrucifiedGiant::ACrucifiedGiant()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->ComponentTags.Add(TEXT("Flesh"));

	Cross = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cross"));
	Cross->SetupAttachment(Root);

	Effects = CreateDefaultSubobject<UCreatureEffects>(TEXT("Effects"));

	// thin wrapped chains: shots hit them, but pawns slide past instead of snagging
	ChainWraps = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ChainWraps"));
	ChainWraps->SetupAttachment(Root);
	ChainWraps->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void ACrucifiedGiant::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// links made here are thrown away and made again every time the actor is rebuilt
	ChainLinks.Reset();

	if (!ChainLinkMesh)
	{
		return;
	}

	for (const FVector& Anchor : ChainAnchors)
	{
		for (int32 Index = 0; Index < LinksPerChain; ++Index)
		{
			UStaticMeshComponent* Link = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transactional);
			Link->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			Link->SetupAttachment(Root);
			Link->SetStaticMesh(ChainLinkMesh);

			// straight down from the anchor, every other link turned a quarter round so they interlock
			Link->SetRelativeLocation(Anchor - FVector(0.0f, 0.0f, (Index + 0.5f) * LinkStep));
			Link->SetRelativeRotation(FRotator(0.0f, (Index % 2) * 90.0f, 0.0f));

			Link->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
			Link->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Link->ComponentTags.Add(TEXT("ChainLink"));
			Link->ComponentTags.Add(FName(*FString::Printf(TEXT("Link%d"), ChainLinks.Num())));
			Link->RegisterComponent();

			ChainLinks.Add(Link);
		}
	}
}

void ACrucifiedGiant::BeginPlay()
{
	Super::BeginPlay();

	// the body burns and freezes, the cross and chains stay as they are
	Effects->SetParts({ Body });

	// a copy of the level (play in editor) keeps the links but not this list: find them again by their number
	if (ChainLinks.Num() == 0)
	{
		TInlineComponentArray<UStaticMeshComponent*> Components(this);

		for (UStaticMeshComponent* Component : Components)
		{
			for (const FName& Tag : Component->ComponentTags)
			{
				const FString Name = Tag.ToString();
				int32 Number = 0;

				if (Name.StartsWith(TEXT("Link")) && LexTryParseString(Number, *Name.RightChop(4)))
				{
					if (ChainLinks.Num() <= Number)
					{
						ChainLinks.SetNum(Number + 1);
					}

					ChainLinks[Number] = Component;
				}
			}
		}
	}

	// the first link of each chain stays where it is chained, the rest hang from it link by link
	for (int32 Index = 0; Index < ChainLinks.Num(); ++Index)
	{
		if (Index % LinksPerChain == 0)
		{
			continue;
		}

		UStaticMeshComponent* Above = ChainLinks[Index - 1];
		UStaticMeshComponent* Link = ChainLinks[Index];

		if (!Above || !Link)
		{
			continue;
		}

		Link->SetSimulatePhysics(true);
		Link->SetLinearDamping(0.3f);
		Link->SetAngularDamping(1.5f);

		UPhysicsConstraintComponent* Joint = NewObject<UPhysicsConstraintComponent>(this);
		Joint->SetupAttachment(Root);
		Joint->SetWorldLocation((Above->GetComponentLocation() + Link->GetComponentLocation()) * 0.5f);
		Joint->RegisterComponent();
		Joint->SetDisableCollision(true);
		Joint->SetAngularSwing1Limit(EAngularConstraintMotion::ACM_Limited, ChainSwingLimit);
		Joint->SetAngularSwing2Limit(EAngularConstraintMotion::ACM_Limited, ChainSwingLimit);
		Joint->SetAngularTwistLimit(EAngularConstraintMotion::ACM_Limited, 30.0f);
		Joint->SetConstrainedComponents(Above, NAME_None, Link, NAME_None);
	}
}

float ACrucifiedGiant::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		return 0.0f;
	}

	const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
	const FHitResult& Hit = Point.HitInfo;
	const FVector ShotDirection = Point.ShotDirection.GetSafeNormal();
	UPrimitiveComponent* HitComponent = Hit.GetComponent();

	if (HitComponent == Body)
	{
		Bleed(Hit, ShotDirection);
	}
	else if (HitComponent && HitComponent->ComponentHasTag(TEXT("ChainLink")) && HitComponent->IsSimulatingPhysics())
	{
		// a kick of speed, whatever the link weighs at this size
		HitComponent->AddImpulse(ShotDirection * ChainShotPush, NAME_None, true);
	}

	return Damage;
}

void ACrucifiedGiant::Bleed(const FHitResult& Hit, const FVector& ShotDirection)
{
	UWorld* World = GetWorld();
	UBloodSubsystem* Blood = World->GetSubsystem<UBloodSubsystem>();
	const bool bFirstPelletThisShot = LastBleedFrame != GFrameCounter;
	LastBleedFrame = GFrameCounter;

	if (bFirstPelletThisShot)
	{
		if (HitSpray)
		{
			// blood bursts back out along the shot's way in
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitSpray, Hit.ImpactPoint, (-ShotDirection + Hit.ImpactNormal).Rotation(), FVector(SpraySize));
		}

		if (HitSounds.Num() > 0)
		{
			UGameplayStatics::PlaySoundAtLocation(this, HitSounds[FMath::RandRange(0, HitSounds.Num() - 1)], Hit.ImpactPoint, 1.0f, FMath::FRandRange(0.6f, 0.75f));
		}
	}

	if (!Blood || BloodDecals.Num() == 0)
	{
		return;
	}

	if (FMath::FRand() < WoundChance)
	{
		Blood->SplatOnSurface(PickSplat(), Hit, FMath::FRandRange(WoundSize.X, WoundSize.Y));
	}

	// runs down: whatever is straight below the wound gets a splat (the cross, the feet, the floor)
	if (FMath::FRand() < DripChance)
	{
		const FVector Start = Hit.ImpactPoint + Hit.ImpactNormal * 15.0f;
		Blood->SplatAlong(PickSplat(), Start, FVector::DownVector + FMath::VRand() * 0.08f, DripReach, FMath::FRandRange(DripSize.X, DripSize.Y), nullptr);
	}
}

UMaterialInterface* ACrucifiedGiant::PickSplat() const
{
	return BloodDecals[FMath::RandRange(0, BloodDecals.Num() - 1)];
}

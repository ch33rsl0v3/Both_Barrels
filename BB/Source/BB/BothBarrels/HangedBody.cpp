// Both Barrels

#include "HangedBody.h"
#include "BloodSubsystem.h"
#include "CreatureEffects.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"

AHangedBody::AHangedBody()
{
	Effects = CreateDefaultSubobject<UCreatureEffects>(TEXT("Effects"));
}

void AHangedBody::BeginPlay()
{
	Super::BeginPlay();

	// only the body burns and freezes, not the chain it hangs on
	Effects->SetParts({ GetHoop() });
}

bool AHangedBody::IsHeldStill() const
{
	return Effects && Effects->IsFrozen();
}

float AHangedBody::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// the swing first: the chandelier listens to its own damage events
	const float Taken = Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		if (Point.HitInfo.GetComponent() == GetHoop())
		{
			Bleed(Point.HitInfo, Point.ShotDirection.GetSafeNormal());
		}
	}

	return Taken;
}

void AHangedBody::Bleed(const FHitResult& Hit, const FVector& ShotDirection)
{
	UWorld* World = GetWorld();
	UBloodSubsystem* Blood = World->GetSubsystem<UBloodSubsystem>();
	const bool bFirstPelletThisShot = LastBleedFrame != GFrameCounter;
	LastBleedFrame = GFrameCounter;

	if (bFirstPelletThisShot)
	{
		if (HitSpray)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, HitSpray, Hit.ImpactPoint, (-ShotDirection + Hit.ImpactNormal).Rotation(), FVector(SpraySize));
		}

		if (HitSounds.Num() > 0)
		{
			UGameplayStatics::PlaySoundAtLocation(this, HitSounds[FMath::RandRange(0, HitSounds.Num() - 1)], Hit.ImpactPoint, 0.8f, FMath::FRandRange(0.9f, 1.1f));
		}
	}

	if (!Blood || BloodDecals.Num() == 0)
	{
		return;
	}

	auto PickSplat = [this]() { return BloodDecals[FMath::RandRange(0, BloodDecals.Num() - 1)].Get(); };

	if (FMath::FRand() < WoundChance)
	{
		Blood->SplatOnSurface(PickSplat(), Hit, FMath::FRandRange(WoundSize.X, WoundSize.Y));
	}

	// upside down, the blood runs to the head and falls from there: start under the body, not at the wound
	if (FMath::FRand() < DripChance)
	{
		const FVector Bottom = GetHoop()->Bounds.Origin - FVector(0.0f, 0.0f, GetHoop()->Bounds.BoxExtent.Z + 10.0f);
		Blood->SplatAlong(PickSplat(), Bottom, FVector::DownVector + FMath::VRand() * 0.05f, DripReach, FMath::FRandRange(DripSize.X, DripSize.Y), this);
	}
}

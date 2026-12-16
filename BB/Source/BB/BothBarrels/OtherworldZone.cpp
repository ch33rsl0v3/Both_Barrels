// Copyright Epic Games, Inc. All Rights Reserved.

#include "OtherworldZone.h"
#include "RecoilCharacter.h"
#include "Components/BoxComponent.h"
#include "Kismet/GameplayStatics.h"

AOtherworldZone::AOtherworldZone()
{
	PrimaryActorTick.bCanEverTick = true;

	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	RootComponent = Zone;
	Zone->SetBoxExtent(FVector(500.0f));
	Zone->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Zone->SetHiddenInGame(true);
}

void AOtherworldZone::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ARecoilCharacter* Player = Cast<ARecoilCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));

	if (!Player)
	{
		return;
	}

	// inside the box: a plain point-in-box test, the zone needs no collision
	const FVector Local = Zone->GetComponentTransform().InverseTransformPosition(Player->GetActorLocation());
	const bool bNowInside = FBox(-Zone->GetUnscaledBoxExtent(), Zone->GetUnscaledBoxExtent()).IsInside(Local);

	if (bNowInside)
	{
		// how far along from Start to Full, eased so the rust creeps in and then swallows everything
		const FVector Along = Full - Start;
		const float Progress = FMath::Clamp(FVector::DotProduct(Local - Start, Along) / FMath::Max(Along.SizeSquared(), 1.0f), 0.0f, 1.0f);
		Player->SetOtherworld(FMath::Lerp(Range.X, Range.Y, Progress * Progress * (3.0f - 2.0f * Progress)), 0.0f);
	}
	else if (bInside)
	{
		Player->SetOtherworld(0.0f, FadeOutTime);
	}

	bInside = bNowInside;
}

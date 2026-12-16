// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OtherworldZone.generated.h"

class UBoxComponent;

/**
 *  Inside the box the picture slides into the rusted otherworld, by how far the player has come from Start toward Full:
 *  a staircase that rusts step by step, a cellar that is all rust. Leaving the box fades back to the comic look.
 */
UCLASS()
class AOtherworldZone : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Zone;

protected:

	/** Here the rust starts, in the actor's space */
	UPROPERTY(EditAnywhere, Category="Otherworld", meta = (MakeEditWidget))
	FVector Start = FVector::ZeroVector;

	/** Here and beyond it is full rust, in the actor's space */
	UPROPERTY(EditAnywhere, Category="Otherworld", meta = (MakeEditWidget))
	FVector Full = FVector(1000.0f, 0.0f, 0.0f);

	/** Rust at Start and at Full: the curve in between eases in, the first steps barely change */
	UPROPERTY(EditAnywhere, Category="Otherworld", meta = (ClampMin = 0, ClampMax = 1))
	FVector2D Range = FVector2D(0.0f, 1.0f);

	/** Back to the comic look after leaving */
	UPROPERTY(EditAnywhere, Category="Otherworld", meta = (ClampMin = 0, Units = "Seconds"))
	float FadeOutTime = 1.0f;

public:

	AOtherworldZone();

	virtual void Tick(float DeltaSeconds) override;

protected:

	bool bInside = false;
};

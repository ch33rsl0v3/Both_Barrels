// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "PelletTracers.generated.h"

/** One flying pellet: the points it passes (muzzle, every bounce, where it stops) and how far along it is */
struct FPelletTrail
{
	TArray<FVector> Points;
	float Length = 0.0f;
	float Head = 0.0f;
};

/**
 *  Every pellet of a shot as a short bright streak racing from the muzzle to where it hit, and on along its bounces.
 *  The hit itself is instant, the streak only shows it: you see how many flew, where, and what bounced.
 *  All streaks are instances of one thin cylinder in world space. The style filter finds them by their stencil
 *  and paints them in its own colour over the ink, so they read on dark and light walls alike.
 */
UCLASS(ClassGroup=(BB), meta=(BlueprintSpawnableComponent))
class BB_API UPelletTracers : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:

	/** How fast a streak flies */
	UPROPERTY(EditAnywhere, Category="Tracers", meta = (ClampMin = 100, Units = "CentimetersPerSecond"))
	float Speed = 15000.0f;

	/** How long one streak is */
	UPROPERTY(EditAnywhere, Category="Tracers", meta = (ClampMin = 1, Units = "cm"))
	float StreakLength = 450.0f;

	/** How thick */
	UPROPERTY(EditAnywhere, Category="Tracers", meta = (ClampMin = 0.1, Units = "cm"))
	float Thickness = 5.0f;

	/** The style filter paints pixels with this stencil as tracers */
	UPROPERTY(EditAnywhere, Category="Tracers")
	int32 TracerStencil = 4;

	UPelletTracers();

	/** Starts one streak along these points */
	void Launch(const TArray<FVector>& Points);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

	/** Adds the visible part of a trail, the stretch between From and To along its points, one cylinder per straight piece, to Pieces */
	void AddStreak(const FPelletTrail& Trail, float From, float To);

	/** Puts Pieces on screen. With nothing left to show the component stops ticking until the next shot */
	void ShowPieces(bool bStillBusy);

	TArray<FPelletTrail> Trails;

	/** This frame's cylinders, kept so nothing is allocated every frame */
	TArray<FTransform> Pieces;
};

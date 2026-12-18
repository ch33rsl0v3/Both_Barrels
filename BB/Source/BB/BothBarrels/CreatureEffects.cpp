// Both Barrels

#include "CreatureEffects.h"
#include "BlastBalls.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"

UCreatureEffects::UCreatureEffects()
{
	// sleeps until it burns or freezes
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UCreatureEffects::SetReachable(bool bInReachable)
{
	bReachable = bInReachable;

	if (!bReachable)
	{
		// a dead boss stops burning and thaws at once
		BurnLeft = 0.0f;
		BurnDamage = 0.0f;

		if (FreezeLeft > 0.0f)
		{
			FreezeLeft = 0.0f;
			SetFrozenLook(false);
		}
	}
}

void UCreatureEffects::Ignite(float DamagePerSecond, float Duration, AController* By)
{
	if (!bReachable || FreezeLeft > 0.0f || DamagePerSecond <= 0.0f || Duration <= 0.0f)
	{
		return;
	}

	if (BurnLeft <= 0.0f && IgniteSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, IgniteSound, GetStrikePoint(), 0.8f, FMath::FRandRange(0.9f, 1.1f));
	}

	BurnLeft = FMath::Max(BurnLeft, Duration);
	BurnDamage = FMath::Max(BurnDamage, DamagePerSecond * BurnScale);
	BurnedBy = By;
	SetComponentTickEnabled(true);
}

void UCreatureEffects::Freeze(float Duration)
{
	Duration *= FreezeScale;

	if (!bReachable || !bFreezes || Duration <= 0.0f)
	{
		return;
	}

	// already frozen: more ice doesn't make it last longer. Just thawed: the ice doesn't take yet
	if (FreezeLeft > 0.0f || GetWorld()->GetTimeSeconds() < ImmuneUntil)
	{
		return;
	}

	// the ice puts the fire out
	BurnLeft = 0.0f;
	BurnDamage = 0.0f;

	SetFrozenLook(true);

	if (FreezeSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, FreezeSound, GetStrikePoint(), 0.9f, FMath::FRandRange(0.9f, 1.1f));
	}

	FreezeLeft = Duration;
	SetComponentTickEnabled(true);
}

void UCreatureEffects::SetParts(const TArray<UPrimitiveComponent*>& InParts)
{
	Parts.Reset();

	for (UPrimitiveComponent* Part : InParts)
	{
		if (Part)
		{
			Parts.Add(Part);
		}
	}

	bOwnParts = Parts.Num() > 0;
}

FVector UCreatureEffects::GetStrikePoint() const
{
	const AActor* Owner = GetOwner();

	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	if (bOwnParts)
	{
		if (const UPrimitiveComponent* Core = Parts[0].Get())
		{
			return Core->Bounds.Origin;
		}
	}

	// the middle of its first mesh: the body, not the middle of all the legs and chains around it
	if (const USceneComponent* Root = Owner->GetRootComponent())
	{
		if (const UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Root); Primitive && Primitive->IsVisible())
		{
			return Primitive->Bounds.Origin;
		}
	}

	TArray<UStaticMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);

	for (const UStaticMeshComponent* Mesh : Meshes)
	{
		if (Mesh->IsVisible() && !Mesh->IsA<UInstancedStaticMeshComponent>() && Mesh->GetStaticMesh())
		{
			return Mesh->Bounds.Origin;
		}
	}

	return Owner->GetActorLocation();
}

void UCreatureEffects::GatherParts()
{
	if (bOwnParts)
	{
		return;
	}

	Parts.Reset();

	TArray<UPrimitiveComponent*> Primitives;
	GetOwner()->GetComponents(Primitives);

	for (UPrimitiveComponent* Primitive : Primitives)
	{
		// its own meshes only: not the flames, not instanced bits, not invisible blockers
		const bool bMesh = (Primitive->IsA<UStaticMeshComponent>() && !Primitive->IsA<UInstancedStaticMeshComponent>()) || Primitive->IsA<USkeletalMeshComponent>();

		if (bMesh && Primitive->IsVisible() && !Primitive->bHiddenInGame)
		{
			Parts.Add(Primitive);
		}
	}
}

void UCreatureEffects::SetFrozenLook(bool bFrozen)
{
	if (bFrozen)
	{
		GatherParts();
		SavedLooks.Reset();

		for (const TWeakObjectPtr<UPrimitiveComponent>& Weak : Parts)
		{
			if (UPrimitiveComponent* Part = Weak.Get())
			{
				SavedLooks.Add({ Part, Part->bRenderCustomDepth != 0, Part->CustomDepthStencilValue });
				Part->SetRenderCustomDepth(true);
				Part->SetCustomDepthStencilValue(IceStencil);
			}
		}

		return;
	}

	for (const FPartLook& Look : SavedLooks)
	{
		if (UPrimitiveComponent* Part = Look.Part.Get())
		{
			Part->SetCustomDepthStencilValue(Look.Stencil);
			Part->SetRenderCustomDepth(Look.bRenderCustomDepth);
		}
	}

	SavedLooks.Reset();
}

void UCreatureEffects::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (FreezeLeft > 0.0f)
	{
		FreezeLeft -= DeltaTime;

		if (FreezeLeft <= 0.0f)
		{
			FreezeLeft = 0.0f;
			ImmuneUntil = GetWorld()->GetTimeSeconds() + ThawImmunity;
			SetFrozenLook(false);

			if (ThawSound)
			{
				UGameplayStatics::PlaySoundAtLocation(this, ThawSound, GetStrikePoint(), 0.9f, FMath::FRandRange(0.9f, 1.1f));
			}
		}
	}

	if (BurnLeft > 0.0f)
	{
		BurnLeft -= DeltaTime;

		// flames are made the first time it burns: a hundred bodies that never burn carry none
		if (!Flames)
		{
			Flames = NewObject<UBlastBalls>(GetOwner(), TEXT("CreatureFlames"));
			Flames->RiseSpeed = 170.0f;
			Flames->MaxDelay = 0.0f;
			Flames->GrowTime = 0.06f;
			Flames->Life = 0.35f;

			if (FlameMaterial)
			{
				Flames->SetMaterial(0, FlameMaterial);
			}

			Flames->RegisterComponent();
		}

		if (Parts.Num() == 0)
		{
			GatherParts();
		}

		// a new flame somewhere on one of its parts
		FlameClock -= DeltaTime;

		while (FlameClock <= 0.0f && Parts.Num() > 0)
		{
			FlameClock += FlameEvery;

			// hidden parts (a lost leg, say) don't burn
			if (const UPrimitiveComponent* Part = Parts[FMath::RandRange(0, Parts.Num() - 1)].Get(); Part && Part->IsVisible() && !Part->bHiddenInGame)
			{
				const FBoxSphereBounds& Bounds = Part->Bounds;
				const FVector Where = Bounds.Origin + Bounds.BoxExtent * FVector(FMath::FRandRange(-0.6f, 0.6f), FMath::FRandRange(-0.6f, 0.6f), FMath::FRandRange(-0.6f, 0.6f));
				const float Size = FMath::Clamp(Bounds.SphereRadius * FMath::FRandRange(0.15f, 0.3f), FlameSize.X, FlameSize.Y);
				Flames->Pop(Where, Size);
			}
		}

		// the damage comes in small bites, twice a second
		BurnClock += DeltaTime;

		if (BurnClock >= 0.5f)
		{
			BurnClock -= 0.5f;
			AController* By = BurnedBy.Get();
			UGameplayStatics::ApplyDamage(GetOwner(), BurnDamage * 0.5f, By, By ? By->GetPawn() : nullptr, nullptr);
		}

		if (BurnLeft <= 0.0f)
		{
			BurnDamage = 0.0f;
		}
	}

	if (FreezeLeft <= 0.0f && BurnLeft <= 0.0f)
	{
		SetComponentTickEnabled(false);
	}
}

void UCreatureEffects::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetFrozenLook(false);
	Super::EndPlay(EndPlayReason);
}

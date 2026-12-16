// Both Barrels

#include "UpgradeWindow.h"
#include "RecoilCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AUpgradeWindow::AUpgradeWindow()
{
	// a flat card: the engine plane, turned to face along the actor's X
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));

	// the glass can't be the root: the root's turn is the actor's turn, and the plane has to be stood up inside it
	USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetMobility(EComponentMobility::Movable);
	RootComponent = Pivot;

	Glass->SetupAttachment(Pivot);
	Glass->SetStaticMesh(Plane.Object);
	Glass->SetMobility(EComponentMobility::Movable);

	// drawn as painted, the comic filter would eat the text
	Glass->SetRenderCustomDepth(true);
	Glass->SetCustomDepthStencilValue(1);

	// pellets hit it, the player flies through it
	Glass->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Glass->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Glass->SetCollisionObjectType(ECC_WorldDynamic);
	Glass->SetCollisionResponseToAllChannels(ECR_Block);
	Glass->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Glass->SetCastShadow(false);

	ShardCount = 30;
}

void AUpgradeWindow::Setup(UMaterialInterface* Material, UTexture2D* InPicture, const FVector2D& Size, int32 InCardIndex)
{
	CardIndex = InCardIndex;

	// the plane is 100 x 100 cm and faces up (Z), the picture's top is its -Y.
	// Stand it up: its face to the actor's X (towards the player), picture top up, picture right to the player's right
	Glass->SetRelativeRotation(FRotationMatrix::MakeFromXY(FVector(0.0f, -1.0f, 0.0f), FVector(0.0f, 0.0f, -1.0f)).Rotator());
	Glass->SetRelativeScale3D(FVector(Size.X / 100.0f, Size.Y / 100.0f, 1.0f));

	if (Material)
	{
		Picture = Glass->CreateDynamicMaterialInstance(0, Material);

		if (Picture && InPicture)
		{
			Picture->SetTextureParameterValue(TEXT("Picture"), InPicture);
		}
	}

	SetHighlight(0.0f);
}

void AUpgradeWindow::SetHighlight(float Alpha)
{
	Highlight = Alpha;

	if (Picture)
	{
		Picture->SetScalarParameterValue(TEXT("Glow"), Alpha);
	}
}

float AUpgradeWindow::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// every pellet calls this. Only the first one of the shot picks, the window is broken after it
	if (IsBroken())
	{
		return 0.0f;
	}

	FVector ShotDirection = GetActorForwardVector() * -1.0f;

	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		ShotDirection = static_cast<const FPointDamageEvent&>(DamageEvent).ShotDirection.GetSafeNormal();
	}

	if (ARecoilCharacter* Player = Cast<ARecoilCharacter>(GetOwner()))
	{
		Player->PickWindow(this, ShotDirection);
	}

	return DamageAmount;
}

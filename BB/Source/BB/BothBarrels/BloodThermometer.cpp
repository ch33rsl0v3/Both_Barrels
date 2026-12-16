// Both Barrels

#include "BloodThermometer.h"
#include "RecoilCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

TSharedRef<SWidget> UBloodThermometer::RebuildWidget()
{
	// no widget blueprint: make the tree here the first time. A full screen canvas with one image at the bottom centre
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;

		Bar = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Bar"));

		UCanvasPanelSlot* BarSlot = Root->AddChildToCanvas(Bar);
		BarSlot->SetAnchors(FAnchors(0.5f, 1.0f));
		BarSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		BarSlot->SetPosition(FVector2D(0.0f, -BottomGap));
		BarSlot->SetSize(BarSize);

		if (BarMaterial)
		{
			BarInstance = UMaterialInstanceDynamic::Create(BarMaterial, this);
			Bar->SetBrushFromMaterial(BarInstance);
		}
	}

	return Super::RebuildWidget();
}

void UBloodThermometer::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const ARecoilCharacter* Player = Cast<ARecoilCharacter>(GetOwningPlayerPawn());

	if (!Player || !BarInstance)
	{
		return;
	}

	BarInstance->SetScalarParameterValue(TEXT("Fill"), Player->GetShownBlood());
	BarInstance->SetScalarParameterValue(TEXT("Lag"), Player->GetSloshLag());
	BarInstance->SetScalarParameterValue(TEXT("Wave"), Player->GetSloshWave());
	BarInstance->SetScalarParameterValue(TEXT("Phase"), Player->GetSloshPhase());
	BarInstance->SetScalarParameterValue(TEXT("Level"), Player->GetBloodLevel());
	BarInstance->SetScalarParameterValue(TEXT("Glow"), Player->IsChoosingUpgrade() ? 1.0f : 0.0f);
}

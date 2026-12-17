// Both Barrels

#include "BBGameUserSettings.h"
#include "Engine/Engine.h"

UBBGameUserSettings* UBBGameUserSettings::Get()
{
	return GEngine ? Cast<UBBGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UBBGameUserSettings::SetToDefaults()
{
	Super::SetToDefaults();

	// the class defaults are the shipped values
	const UBBGameUserSettings* Defaults = GetDefault<UBBGameUserSettings>();

	MasterVolume = Defaults->MasterVolume;
	MusicVolume = Defaults->MusicVolume;
	EffectsVolume = Defaults->EffectsVolume;
	MouseSensitivity = Defaults->MouseSensitivity;
	bInvertMouseY = Defaults->bInvertMouseY;
	FieldOfView = Defaults->FieldOfView;
}

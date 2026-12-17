// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "BBGameUserSettings.generated.h"

/**
 *  The player's settings, kept between runs in GameUserSettings.ini.
 *  The engine part (window mode, quality, vsync, frame limit) comes from UGameUserSettings,
 *  ours (volumes, mouse, field of view) sits next to it in the same file.
 *  The engine makes this class instead of the plain one because DefaultEngine.ini names it in GameUserSettingsClassName.
 */
UCLASS(Config=GameUserSettings, configdonotcheckdefaults)
class BB_API UBBGameUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:

	/** The settings object the engine made, or null if the ini doesn't point at this class */
	static UBBGameUserSettings* Get();

	/** Everything, all sounds together, 0 to 1 */
	UPROPERTY(Config)
	float MasterVolume = 1.0f;

	UPROPERTY(Config)
	float MusicVolume = 1.0f;

	/** Every sound that isn't music: the gun, the enemies, the menu */
	UPROPERTY(Config)
	float EffectsVolume = 1.0f;

	/** Multiplies the mouse look */
	UPROPERTY(Config)
	float MouseSensitivity = 1.0f;

	UPROPERTY(Config)
	bool bInvertMouseY = false;

	/** Horizontal field of view of the world camera. The gun keeps its own, so it doesn't stretch */
	UPROPERTY(Config)
	float FieldOfView = 90.0f;

	/** Back to how the game ships: ours and the engine's */
	virtual void SetToDefaults() override;
};

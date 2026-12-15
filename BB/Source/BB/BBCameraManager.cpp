// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.


#include "BBCameraManager.h"

ABBCameraManager::ABBCameraManager()
{
	// set the min/max pitch
	// almost straight down and up: recoil jumps need to aim right under your feet
	ViewPitchMin = -89.0f;
	ViewPitchMax = 89.0f;
}

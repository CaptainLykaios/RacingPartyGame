// Copyright Epic Games, Inc. All Rights Reserved.

#include "RacingPartyGameCplusGameMode.h"
#include "RacingPartyGameCplusPlayerController.h"

ARacingPartyGameCplusGameMode::ARacingPartyGameCplusGameMode()
{
	PlayerControllerClass = ARacingPartyGameCplusPlayerController::StaticClass();
}

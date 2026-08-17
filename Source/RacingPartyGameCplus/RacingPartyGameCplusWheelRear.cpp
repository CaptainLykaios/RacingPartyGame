// Copyright Epic Games, Inc. All Rights Reserved.

#include "RacingPartyGameCplusWheelRear.h"
#include "UObject/ConstructorHelpers.h"

URacingPartyGameCplusWheelRear::URacingPartyGameCplusWheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
}
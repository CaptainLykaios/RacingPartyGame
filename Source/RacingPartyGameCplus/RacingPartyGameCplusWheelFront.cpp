// Copyright Epic Games, Inc. All Rights Reserved.

#include "RacingPartyGameCplusWheelFront.h"
#include "UObject/ConstructorHelpers.h"

URacingPartyGameCplusWheelFront::URacingPartyGameCplusWheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	MaxSteerAngle = 40.f;
}
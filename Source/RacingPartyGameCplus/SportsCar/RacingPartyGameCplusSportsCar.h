// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "RacingPartyGameCplusPawn.h"
#include "RacingPartyGameCplusSportsCar.generated.h"

/**
 *  Sports car wheeled vehicle implementation
 */
UCLASS(abstract)
class ARacingPartyGameCplusSportsCar : public ARacingPartyGameCplusPawn
{
	GENERATED_BODY()
	
public:

	ARacingPartyGameCplusSportsCar();
};

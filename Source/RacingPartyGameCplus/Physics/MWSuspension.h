// Original arcade vehicle physics for RacingPartyGame.
// Raycast suspension force model.

#pragma once

#include "CoreMinimal.h"
#include "MWVehicleTypes.h"
#include "MWVehicleTuning.h"

/**
 *  Spring, damper, bump stop and anti-roll forces for a raycast suspension.
 *
 *  Each corner is a single downward trace from the wheel's rest position. The
 *  distance to the ground gives a compression value, and the spring pushes the
 *  chassis back up in proportion to it. This is deliberately simpler than a
 *  jointed suspension: it never fights the constraint solver, it costs four
 *  traces a frame, and for an arcade handling model it produces the same weight
 *  transfer behaviour that actually matters to how the car feels.
 */
namespace MWSuspension
{
	/** Spring rate for a corner, in N/cm. */
	FORCEINLINE float GetSpringRate(const FMWSuspensionSetup& Setup, bool bIsFront)
	{
		return bIsFront ? Setup.FrontSpringRate : Setup.RearSpringRate;
	}

	/** Anti-roll bar rate for an axle, in N/cm of left-right compression difference. */
	FORCEINLINE float GetAntiRollRate(const FMWSuspensionSetup& Setup, bool bIsFront)
	{
		return bIsFront ? Setup.FrontAntiRollBar : Setup.RearAntiRollBar;
	}

	/**
	 *  Total suspension force at one corner, in newtons along the chassis up axis.
	 *
	 *  @param Compression         0 fully extended, 1 bottomed out.
	 *  @param CompressionVelocity cm/s, positive while compressing.
	 */
	FORCEINLINE float ComputeForce(const FMWSuspensionSetup& Setup, float Compression, float CompressionVelocity, bool bIsFront)
	{
		Compression = FMath::Clamp(Compression, 0.f, 1.f);

		const float SpringForce = GetSpringRate(Setup, bIsFront) * Compression * Setup.TravelLength;

		// Rebound is usually damped harder than compression: the spring should
		// absorb a bump quickly but extend back slowly, or the car pogos.
		const float DampingRate = CompressionVelocity > 0.f ? Setup.CompressionDamping : Setup.ReboundDamping;
		const float DampingForce = DampingRate * CompressionVelocity;

		float Total = SpringForce + DampingForce;

		// The bump stop catches the chassis before it punches through the travel
		// limit on a hard landing.
		if (Compression > Setup.BumpStopThreshold)
		{
			const float Overtravel = (Compression - Setup.BumpStopThreshold) * Setup.TravelLength;
			Total += Setup.BumpStopRate * Overtravel;
		}

		// Suspension can push the chassis up but never pull it down.
		return FMath::Max(Total, 0.f);
	}

	/**
	 *  Anti-roll force for one wheel, in newtons.
	 *  Positive pushes this corner up. The opposite wheel receives the negation,
	 *  which is what resists body roll without stiffening the springs themselves.
	 */
	FORCEINLINE float ComputeAntiRollForce(const FMWSuspensionSetup& Setup, float ThisCompression, float OppositeCompression, bool bIsFront)
	{
		const float Difference = OppositeCompression - ThisCompression;
		return GetAntiRollRate(Setup, bIsFront) * Difference * Setup.TravelLength;
	}

	/**
	 *  Converts a trace result into a compression value.
	 *
	 *  @param HitDistance Distance from the trace start to the ground, cm.
	 *  @param WheelRadius Tire radius, cm.
	 */
	FORCEINLINE float ComputeCompression(const FMWSuspensionSetup& Setup, float HitDistance, float WheelRadius)
	{
		const float RestDistance = Setup.TravelLength + WheelRadius;
		const float Travel = FMath::Max(Setup.TravelLength, KINDA_SMALL_NUMBER);
		return FMath::Clamp((RestDistance - HitDistance) / Travel, 0.f, 1.f);
	}
}

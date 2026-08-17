// Original arcade vehicle physics for RacingPartyGame.
// Engine, forced induction and nitrous.

#pragma once

#include "CoreMinimal.h"
#include "MWVehicleTuning.h"

/**
 *  Crank-side of the powertrain.
 *
 *  RPM is driven two ways: while the clutch is engaged the engine is dragged
 *  along by the driven wheels through the gearing, and while the clutch is open
 *  (mid-shift, neutral, or airborne with no load) it free-revs against its own
 *  inertia. Blending between those two by clutch engagement is what produces
 *  the flare on an upshift and the bog on a bad launch.
 */
struct FMWEngine
{
	/** Current crank speed in RPM */
	float CurrentRPM = 0.f;

	/** Boost pressure, 0..1, where 1 is MaxBoostMultiplier */
	float BoostLevel = 0.f;

	/** Remaining nitrous as a fraction of a full bottle, 0..1 */
	float NitrousLevel = 1.f;

	/** True while nitrous is actually being consumed */
	bool bNitrousActive = false;

	/** Torque produced at the crank this substep, in N*m */
	float OutputTorqueNm = 0.f;

	/** True while the rev limiter is cutting torque */
	bool bRevLimiterActive = false;

	/** Resets to a cold, idling state. */
	void Initialise(const FMWEngineSetup& Setup)
	{
		CurrentRPM = Setup.IdleRPM;
		BoostLevel = 0.f;
		NitrousLevel = 1.f;
		bNitrousActive = false;
		OutputTorqueNm = 0.f;
		bRevLimiterActive = false;
	}

	/**
	 *  Advances the engine one substep.
	 *
	 *  @param DrivetrainRPM   Crank RPM implied by the driven wheels through the current gearing.
	 *  @param ClutchEngagement 0 = fully open, 1 = fully locked to the drivetrain.
	 *  @param bInGear         False in neutral or mid-shift; the engine free-revs.
	 */
	void Update(const FMWEngineSetup& Setup, float DeltaTime, float Throttle, float DrivetrainRPM, float ClutchEngagement, bool bInGear);

	/** Handles the nitrous bottle: draw while held and available, otherwise recharge. */
	void UpdateNitrous(const FMWEngineSetup& Setup, float DeltaTime, bool bNitrousRequested);

	/** Fraction of redline, useful for shift logic, UI needles and engine audio pitch. */
	FORCEINLINE float GetRPMFraction(const FMWEngineSetup& Setup) const
	{
		return Setup.RedlineRPM > KINDA_SMALL_NUMBER ? CurrentRPM / Setup.RedlineRPM : 0.f;
	}

private:
	/** Samples the torque curve and applies boost, nitrous and the rev limiter. */
	float ComputeTorqueNm(const FMWEngineSetup& Setup, float Throttle) const;

	/** Spools boost while on throttle above the threshold RPM, bleeds it otherwise. */
	void UpdateBoost(const FMWEngineSetup& Setup, float DeltaTime, float Throttle);
};

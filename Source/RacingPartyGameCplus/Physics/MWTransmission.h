// Original arcade vehicle physics for RacingPartyGame.
// Gearbox, clutch and differential.

#pragma once

#include "CoreMinimal.h"
#include "MWVehicleTypes.h"
#include "MWVehicleTuning.h"

/**
 *  Gearbox between the crank and the driven wheels.
 *
 *  Handles automatic shift scheduling, the torque cut during a shift, clutch
 *  engagement, and splitting the resulting axle torque across the driven wheels
 *  according to the differential setting.
 */
struct FMWTransmission
{
	/** -1 reverse, 0 neutral, 1..N forward gears */
	int32 CurrentGear = 1;

	/** Gear being shifted into while State is Shifting */
	int32 TargetGear = 1;

	EMWTransmissionState State = EMWTransmissionState::Engaged;

	/** 0 = clutch fully open, 1 = fully locked */
	float ClutchEngagement = 1.f;

	/** Seconds remaining in the current shift */
	float ShiftTimer = 0.f;

	/** Seconds until another shift is permitted */
	float CooldownTimer = 0.f;

	/** Seconds remaining on the post-shift torque bonus */
	float ShiftBoostTimer = 0.f;

	void Initialise(const FMWTransmissionSetup& Setup)
	{
		CurrentGear = 1;
		TargetGear = 1;
		State = EMWTransmissionState::Engaged;
		ClutchEngagement = 1.f;
		ShiftTimer = 0.f;
		CooldownTimer = 0.f;
		ShiftBoostTimer = 0.f;
	}

	/**
	 *  Advances shift timers and runs the automatic shift scheduler.
	 *
	 *  @param RPMFraction  Engine RPM as a fraction of redline.
	 *  @param ForwardSpeed Chassis forward speed in cm/s; sign selects reverse.
	 */
	void Update(const FMWTransmissionSetup& Setup, float DeltaTime, float RPMFraction, float ForwardSpeed, float Throttle, float Brake, bool bAutomatic);

	/** Requests a shift. Ignored if already shifting, cooling down, or out of range. */
	void RequestShift(const FMWTransmissionSetup& Setup, int32 Direction);

	/** Combined gear and final drive ratio. Zero in neutral. */
	float GetTotalRatio(const FMWTransmissionSetup& Setup) const;

	/** Crank RPM implied by a driven-wheel speed in rad/s. */
	float GetEngineRPMFromWheelSpeed(const FMWTransmissionSetup& Setup, float WheelAngularVelocity) const;

	/**
	 *  Converts crank torque into torque at the driven wheels, in N*m.
	 *  Returns zero during the shift cut.
	 */
	float GetWheelTorqueNm(const FMWTransmissionSetup& Setup, float EngineTorqueNm) const;

	/**
	 *  Splits axle torque between the two wheels on an axle.
	 *  An open diff sends torque to whichever wheel spins easiest, which is why a
	 *  car with one wheel in the air goes nowhere; an LSD claws that back.
	 *
	 *  @param LeftSpeed  Left wheel angular velocity in rad/s.
	 *  @param RightSpeed Right wheel angular velocity in rad/s.
	 */
	void SplitAxleTorque(const FMWTransmissionSetup& Setup, float AxleTorque, float LeftSpeed, float RightSpeed, float& OutLeftTorque, float& OutRightTorque) const;

	FORCEINLINE bool IsInNeutral() const { return CurrentGear == 0; }
	FORCEINLINE bool IsInReverse() const { return CurrentGear < 0; }
	FORCEINLINE bool IsShifting() const { return State == EMWTransmissionState::Shifting; }

private:
	/** Chooses whether to shift up, down, or into reverse this frame. */
	void UpdateAutomaticShifting(const FMWTransmissionSetup& Setup, float RPMFraction, float ForwardSpeed, float Throttle, float Brake);
};

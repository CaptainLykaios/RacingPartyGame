// Original arcade vehicle physics for RacingPartyGame.
// Drift state machine, yaw assist and drift scoring.

#pragma once

#include "CoreMinimal.h"
#include "MWVehicleTypes.h"
#include "MWVehicleTuning.h"

/** Values the drift system feeds back into the tire and chassis solvers each substep. */
struct FMWDriftOutput
{
	/** Multiplier applied to front tire lateral grip */
	float FrontGripMultiplier = 1.f;

	/** Multiplier applied to rear tire lateral grip */
	float RearGripMultiplier = 1.f;

	/** Yaw torque in N*m rotating the car toward the steered direction */
	float YawAssistTorque = 0.f;

	/** Forward force in newtons that stops a slide scrubbing off all the speed */
	float ForwardThrust = 0.f;

	/** Extra steering angle in degrees added by the countersteer helper */
	float CountersteerAngle = 0.f;
};

/**
 *  Turns a measured chassis slip angle into a drift.
 *
 *  A pure force model will happily let a car spin: once the rear tires are past
 *  their grip peak nothing brings the nose back. This controller is the arcade
 *  layer on top. It watches slip angle, decides when the car is deliberately
 *  sliding, then does three things while that lasts:
 *
 *    - reduces rear lateral grip and raises front grip so the slide holds,
 *    - adds yaw torque toward wherever the player is steering,
 *    - pushes the car along its own heading so drifting is not a speed penalty.
 *
 *  Past SpinoutAngle the assist reverses and actively straightens the car, which
 *  is what stops a player who overcooks it from simply spinning out.
 */
struct FMWDriftController
{
	FMWDriftInfo Info;

	/** Slip angle from the previous substep, used to detect a collapsing slide */
	float PreviousSlipAngle = 0.f;

	/** Seconds spent below the exit threshold; the drift ends once this matures */
	float ExitTimer = 0.f;

	void Initialise()
	{
		Info = FMWDriftInfo();
		PreviousSlipAngle = 0.f;
		ExitTimer = 0.f;
	}

	/**
	 *  Advances the state machine and produces this substep's assist values.
	 *
	 *  @param LocalVelocity   Chassis velocity in body space, cm/s.
	 *  @param SteeringInput   Raw steering input, -1..1.
	 *  @param Handbrake       Handbrake input, 0..1.
	 *  @param bAnyWheelGrounded Assists are suppressed entirely while airborne.
	 */
	FMWDriftOutput Update(const FMWDriftSetup& Setup, float DeltaTime, const FVector& LocalVelocity, float SteeringInput, float Throttle, float Handbrake, bool bAnyWheelGrounded);

	/** Ends the current drift and banks its score. Call on collision or on reset. */
	void CancelDrift();

private:
	void UpdateState(const FMWDriftSetup& Setup, float DeltaTime, float SlipAngle, float SpeedKph, float Handbrake, bool bGrounded);
	void UpdateScoring(const FMWDriftSetup& Setup, float DeltaTime, float SlipAngle);
};

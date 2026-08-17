// Original arcade vehicle physics for RacingPartyGame.
// Slip-curve tire force model.

#pragma once

#include "CoreMinimal.h"
#include "MWVehicleTypes.h"
#include "MWVehicleTuning.h"

/** Inputs describing the contact patch of one tire for a single substep. */
struct FMWTireContact
{
	/** Ground-relative velocity of the contact patch along the wheel's heading, cm/s */
	float ForwardSpeed = 0.f;

	/** Ground-relative velocity of the contact patch across the wheel's heading, cm/s */
	float LateralSpeed = 0.f;

	/** Wheel spin speed in rad/s */
	float AngularVelocity = 0.f;

	/** Vertical load on the tire in newtons */
	float NormalLoad = 0.f;

	/** Friction scale from the surface under the wheel */
	float SurfaceFriction = 1.f;

	/** Peak friction coefficient for this axle */
	float PeakFriction = 1.85f;

	/** Extra multiplier on lateral grip only, used by the handbrake and drift assist */
	float LateralGripScale = 1.f;

	/** Extra multiplier on longitudinal grip only */
	float LongitudinalGripScale = 1.f;
};

/** Forces produced by one tire, in newtons, in the wheel's own frame. */
struct FMWTireForces
{
	float Longitudinal = 0.f;
	float Lateral = 0.f;

	/** Slip ratio used to produce these forces */
	float SlipRatio = 0.f;

	/** Slip angle in degrees used to produce these forces */
	float SlipAngle = 0.f;

	/** 0..1 how far past the grip peak the tire is; drives smoke, skids and audio */
	float SlipMagnitude = 0.f;
};

/**
 *  Arcade tire model.
 *
 *  Longitudinal and lateral forces are looked up from normalised grip curves and
 *  then clipped to a shared friction circle, so a tire that is already fighting
 *  for grip under braking has less left to give for cornering. The curves decay
 *  to a plateau rather than falling to nothing past the peak, which is the main
 *  difference between an arcade model and a simulation one: the car keeps
 *  responding to input while sliding instead of snapping away from the player.
 */
namespace MWTireModel
{
	/**
	 *  Longitudinal slip ratio.
	 *  Positive means the tire is spinning faster than the ground (wheelspin),
	 *  negative means it is turning slower (lockup under braking).
	 */
	float ComputeSlipRatio(const FMWTireContact& Contact, float WheelRadius);

	/** Slip angle in degrees between where the wheel points and where it is travelling. */
	float ComputeSlipAngle(const FMWTireContact& Contact);

	/**
	 *  Peak force this tire can transmit before sliding, in newtons.
	 *  Load sensitivity makes a heavily loaded tire less efficient per newton,
	 *  which is what makes weight transfer matter.
	 */
	float ComputeMaxFriction(const FMWTireSetup& Setup, const FMWTireContact& Contact, float NominalLoad);

	/** Evaluates both axes and clips the result to the friction circle. */
	FMWTireForces ComputeForces(const FMWTireSetup& Setup, const FMWTireContact& Contact, float NominalLoad);

	/**
	 *  Integrates wheel spin for one substep.
	 *
	 *  @param AngularVelocity   In/out wheel speed in rad/s.
	 *  @param DriveTorqueNm     Torque from the drivetrain.
	 *  @param BrakeTorqueNm     Always-positive brake torque; applied against the spin direction.
	 *  @param TireForceN        Longitudinal force the tire actually put down.
	 */
	void IntegrateWheelSpin(const FMWTireSetup& Setup, float& AngularVelocity, float DriveTorqueNm, float BrakeTorqueNm, float TireForceN, float DeltaTime);
}

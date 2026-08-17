// Original arcade vehicle physics for RacingPartyGame.

#include "MWTireModel.h"

using namespace MWVehicleMath;

namespace
{
	/** Evaluates a normalised grip curve, falling back to a smooth analytic shape. */
	float EvaluateGripCurve(const FRuntimeFloatCurve& RuntimeCurve, float NormalisedSlip, float SaturatedFraction)
	{
		const FRichCurve* Curve = RuntimeCurve.GetRichCurveConst();
		if (Curve && Curve->GetNumKeys() > 0)
		{
			return FMath::Max(Curve->Eval(NormalisedSlip), 0.f);
		}

		// Fallback: rises to 1 at the peak then decays toward the plateau.
		if (NormalisedSlip <= 1.f)
		{
			return FMath::Sin(NormalisedSlip * HALF_PI);
		}

		const float Decay = FMath::Exp(-(NormalisedSlip - 1.f) * 0.35f);
		return FMath::Lerp(SaturatedFraction, 1.f, Decay);
	}
}

float MWTireModel::ComputeSlipRatio(const FMWTireContact& Contact, float WheelRadius)
{
	const float WheelSurfaceSpeed = Contact.AngularVelocity * WheelRadius;
	const float GroundSpeed = Contact.ForwardSpeed;

	// The denominator is floored so a stationary wheel produces a bounded slip
	// ratio instead of dividing by zero on launch.
	const float Denominator = FMath::Max(FMath::Abs(GroundSpeed), 150.f);
	const float SlipRatio = (WheelSurfaceSpeed - GroundSpeed) / Denominator;

	return FMath::Clamp(SlipRatio, -4.f, 4.f);
}

float MWTireModel::ComputeSlipAngle(const FMWTireContact& Contact)
{
	if (FMath::Abs(Contact.ForwardSpeed) < 20.f && FMath::Abs(Contact.LateralSpeed) < 20.f)
	{
		return 0.f;
	}

	// Using the absolute forward speed keeps the sign of the angle tied to the
	// direction of lateral drift, whether the car is going forwards or backwards.
	return FMath::RadiansToDegrees(FMath::Atan2(Contact.LateralSpeed, FMath::Max(FMath::Abs(Contact.ForwardSpeed), 30.f)));
}

float MWTireModel::ComputeMaxFriction(const FMWTireSetup& Setup, const FMWTireContact& Contact, float NominalLoad)
{
	if (Contact.NormalLoad <= KINDA_SMALL_NUMBER)
	{
		return 0.f;
	}

	// Grip per newton falls as the tire is loaded past its nominal share of the
	// car's weight, and rises as it unloads.
	const float LoadRatio = Contact.NormalLoad / FMath::Max(NominalLoad, 1.f);
	const float LoadFactor = FMath::Max(1.f - Setup.LoadSensitivity * (LoadRatio - 1.f), 0.25f);

	return Contact.NormalLoad * Contact.PeakFriction * Contact.SurfaceFriction * LoadFactor;
}

FMWTireForces MWTireModel::ComputeForces(const FMWTireSetup& Setup, const FMWTireContact& Contact, float NominalLoad)
{
	FMWTireForces Result;

	Result.SlipRatio = ComputeSlipRatio(Contact, Setup.WheelRadius);
	Result.SlipAngle = ComputeSlipAngle(Contact);

	if (Contact.NormalLoad <= KINDA_SMALL_NUMBER)
	{
		return Result;
	}

	const float MaxForce = ComputeMaxFriction(Setup, Contact, NominalLoad);

	const float NormalisedSlipRatio = FMath::Abs(Result.SlipRatio) / FMath::Max(Setup.PeakSlipRatio, KINDA_SMALL_NUMBER);
	const float NormalisedSlipAngle = FMath::Abs(Result.SlipAngle) / FMath::Max(Setup.PeakSlipAngle, KINDA_SMALL_NUMBER);

	const float LongitudinalGrip = EvaluateGripCurve(Setup.LongitudinalGripCurve, NormalisedSlipRatio, Setup.SaturatedGripFraction);
	const float LateralGrip = EvaluateGripCurve(Setup.LateralGripCurve, NormalisedSlipAngle, Setup.SaturatedGripFraction);

	// Forces oppose the slip that produced them.
	Result.Longitudinal = FMath::Sign(Result.SlipRatio) * LongitudinalGrip * MaxForce * Contact.LongitudinalGripScale;
	Result.Lateral = -FMath::Sign(Result.SlipAngle) * LateralGrip * MaxForce * Contact.LateralGripScale;

	// A tire has one contact patch: braking hard leaves little grip for steering.
	ClampToFrictionCircle(Result.Longitudinal, Result.Lateral, MaxForce);

	// Rolling resistance always drags against the direction of travel.
	if (FMath::Abs(Contact.ForwardSpeed) > 5.f)
	{
		Result.Longitudinal -= FMath::Sign(Contact.ForwardSpeed) * Contact.NormalLoad * Setup.RollingResistance;
	}

	const float CombinedSlip = FMath::Sqrt(NormalisedSlipRatio * NormalisedSlipRatio + NormalisedSlipAngle * NormalisedSlipAngle);
	Result.SlipMagnitude = FMath::Clamp((CombinedSlip - 1.f) / 2.f, 0.f, 1.f);

	return Result;
}

void MWTireModel::IntegrateWheelSpin(const FMWTireSetup& Setup, float& AngularVelocity, float DriveTorqueNm, float BrakeTorqueNm, float TireForceN, float DeltaTime)
{
	const float RadiusM = Setup.WheelRadius * CmToM;
	const float Inertia = FMath::Max(Setup.WheelInertia, 0.01f);

	// The tire force the wheel put into the ground pushes back on the wheel.
	const float ReactionTorque = -TireForceN * RadiusM;
	float NetTorque = DriveTorqueNm + ReactionTorque;

	// Brake torque opposes rotation, and must not drive the wheel backwards. Solve
	// for the torque that would stop the wheel exactly and clamp to that, which
	// keeps the wheel locked cleanly instead of chattering around zero.
	if (BrakeTorqueNm > KINDA_SMALL_NUMBER)
	{
		const float StoppingTorque = FMath::Abs(AngularVelocity) * Inertia / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER);
		const float AppliedBrake = FMath::Min(BrakeTorqueNm, StoppingTorque + FMath::Abs(NetTorque));
		NetTorque -= FMath::Sign(AngularVelocity) * AppliedBrake;

		const float Candidate = AngularVelocity + (NetTorque / Inertia) * DeltaTime;
		if (Candidate * AngularVelocity < 0.f)
		{
			AngularVelocity = 0.f;
			return;
		}
	}

	AngularVelocity += (NetTorque / Inertia) * DeltaTime;
}

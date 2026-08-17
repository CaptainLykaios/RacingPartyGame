// Original arcade vehicle physics for RacingPartyGame.

#include "MWTransmission.h"

using namespace MWVehicleMath;

void FMWTransmission::Update(const FMWTransmissionSetup& Setup, float DeltaTime, float RPMFraction, float ForwardSpeed, float Throttle, float Brake, bool bAutomatic)
{
	CooldownTimer = FMath::Max(CooldownTimer - DeltaTime, 0.f);
	ShiftBoostTimer = FMath::Max(ShiftBoostTimer - DeltaTime, 0.f);

	if (State == EMWTransmissionState::Shifting)
	{
		ShiftTimer -= DeltaTime;

		// The clutch drops out for the first half of the shift and comes back in
		// over the second half, which is what gives the shift its punch.
		const float ShiftProgress = 1.f - FMath::Clamp(ShiftTimer / FMath::Max(Setup.ShiftTime, 0.01f), 0.f, 1.f);
		ClutchEngagement = FMath::Clamp((ShiftProgress - 0.5f) * 2.f, 0.f, 1.f);

		if (ShiftTimer <= 0.f)
		{
			CurrentGear = TargetGear;
			State = EMWTransmissionState::Slipping;
			ShiftTimer = 0.f;
			ShiftBoostTimer = Setup.ShiftBoostDuration;
		}
	}
	else if (State == EMWTransmissionState::Slipping)
	{
		const float EngageRate = 1.f / FMath::Max(Setup.ClutchEngageTime, 0.01f);
		ClutchEngagement = FMath::Min(ClutchEngagement + EngageRate * DeltaTime, 1.f);

		if (ClutchEngagement >= 1.f)
		{
			State = EMWTransmissionState::Engaged;
		}
	}
	else
	{
		ClutchEngagement = IsInNeutral() ? 0.f : 1.f;
	}

	if (bAutomatic)
	{
		UpdateAutomaticShifting(Setup, RPMFraction, ForwardSpeed, Throttle, Brake);
	}
}

void FMWTransmission::UpdateAutomaticShifting(const FMWTransmissionSetup& Setup, float RPMFraction, float ForwardSpeed, float Throttle, float Brake)
{
	if (State == EMWTransmissionState::Shifting || CooldownTimer > 0.f)
	{
		return;
	}

	const float SpeedKph = ForwardSpeed * CmsToKph;
	constexpr float DirectionChangeSpeed = 3.f;

	// Direction changes: brake held at a standstill selects reverse, throttle
	// from a standstill in reverse selects first.
	if (IsInReverse())
	{
		if (Throttle > 0.1f && SpeedKph > -DirectionChangeSpeed)
		{
			RequestShift(Setup, 1);
		}
		return;
	}

	if (Brake > 0.5f && SpeedKph < DirectionChangeSpeed && CurrentGear <= 1)
	{
		CurrentGear = -1;
		TargetGear = -1;
		CooldownTimer = Setup.ShiftCooldown;
		return;
	}

	if (RPMFraction >= Setup.UpshiftRPMFraction && CurrentGear < Setup.ForwardGearRatios.Num())
	{
		RequestShift(Setup, 1);
	}
	else if (RPMFraction <= Setup.DownshiftRPMFraction && CurrentGear > 1)
	{
		RequestShift(Setup, -1);
	}
}

void FMWTransmission::RequestShift(const FMWTransmissionSetup& Setup, int32 Direction)
{
	if (State == EMWTransmissionState::Shifting || CooldownTimer > 0.f || Direction == 0)
	{
		return;
	}

	const int32 Desired = (IsInReverse() && Direction > 0) ? 1 : CurrentGear + FMath::Sign(Direction);

	if (Desired < 1 || Desired > Setup.ForwardGearRatios.Num())
	{
		return;
	}

	TargetGear = Desired;
	State = EMWTransmissionState::Shifting;
	ShiftTimer = Setup.ShiftTime;
	CooldownTimer = Setup.ShiftTime + Setup.ShiftCooldown;
}

float FMWTransmission::GetTotalRatio(const FMWTransmissionSetup& Setup) const
{
	if (IsInNeutral())
	{
		return 0.f;
	}

	if (IsInReverse())
	{
		return -Setup.ReverseGearRatio * Setup.FinalDriveRatio;
	}

	const int32 Index = CurrentGear - 1;
	if (!Setup.ForwardGearRatios.IsValidIndex(Index))
	{
		return 0.f;
	}

	return Setup.ForwardGearRatios[Index] * Setup.FinalDriveRatio;
}

float FMWTransmission::GetEngineRPMFromWheelSpeed(const FMWTransmissionSetup& Setup, float WheelAngularVelocity) const
{
	const float Ratio = GetTotalRatio(Setup);
	if (FMath::IsNearlyZero(Ratio))
	{
		return 0.f;
	}

	return FMath::Abs(WheelAngularVelocity * Ratio * RadsToRpm);
}

float FMWTransmission::GetWheelTorqueNm(const FMWTransmissionSetup& Setup, float EngineTorqueNm) const
{
	const float Ratio = GetTotalRatio(Setup);
	if (FMath::IsNearlyZero(Ratio))
	{
		return 0.f;
	}

	float Torque = EngineTorqueNm * Ratio * Setup.DrivetrainEfficiency * ClutchEngagement;

	if (ShiftBoostTimer > 0.f && Setup.ShiftBoostDuration > KINDA_SMALL_NUMBER)
	{
		const float BoostAlpha = ShiftBoostTimer / Setup.ShiftBoostDuration;
		Torque *= FMath::Lerp(1.f, Setup.ShiftBoostMultiplier, BoostAlpha);
	}

	return Torque;
}

void FMWTransmission::SplitAxleTorque(const FMWTransmissionSetup& Setup, float AxleTorque, float LeftSpeed, float RightSpeed, float& OutLeftTorque, float& OutRightTorque) const
{
	switch (Setup.DifferentialType)
	{
	case EMWDifferentialType::Locked:
	{
		OutLeftTorque = AxleTorque * 0.5f;
		OutRightTorque = AxleTorque * 0.5f;
		break;
	}

	case EMWDifferentialType::LimitedSlip:
	{
		// Bias torque toward the slower wheel, which is the one still finding grip.
		const float SpeedDelta = LeftSpeed - RightSpeed;
		const float Reference = FMath::Max(FMath::Abs(LeftSpeed) + FMath::Abs(RightSpeed), 1.f);
		const float NormalisedDelta = FMath::Clamp(SpeedDelta / Reference, -1.f, 1.f);

		const float Bias = NormalisedDelta * Setup.LimitedSlipBias * 0.5f;
		OutLeftTorque = AxleTorque * (0.5f - Bias);
		OutRightTorque = AxleTorque * (0.5f + Bias);
		break;
	}

	case EMWDifferentialType::Open:
	default:
	{
		// An open diff can only apply as much torque as the easier wheel accepts,
		// so a spinning inside wheel starves the loaded one.
		const float SpeedDelta = FMath::Abs(LeftSpeed - RightSpeed);
		const float Reference = FMath::Max(FMath::Abs(LeftSpeed) + FMath::Abs(RightSpeed), 1.f);
		const float Loss = FMath::Clamp(SpeedDelta / Reference, 0.f, 0.85f);

		const float Available = AxleTorque * (1.f - Loss);
		OutLeftTorque = Available * 0.5f;
		OutRightTorque = Available * 0.5f;
		break;
	}
	}
}

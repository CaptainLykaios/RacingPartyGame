// Original arcade vehicle physics for RacingPartyGame.

#include "MWDriftController.h"

using namespace MWVehicleMath;

FMWDriftOutput FMWDriftController::Update(const FMWDriftSetup& Setup, float DeltaTime, const FVector& LocalVelocity, float SteeringInput, float Throttle, float Handbrake, bool bAnyWheelGrounded)
{
	FMWDriftOutput Output;

	const float SlipAngle = ComputeSlipAngleDegrees(LocalVelocity);
	const float SpeedKph = LocalVelocity.Size() * CmsToKph;

	Info.SlipAngle = SlipAngle;

	if (!Setup.bEnableDriftAssist)
	{
		Info.State = EMWDriftState::None;
		Info.Intensity = 0.f;
		PreviousSlipAngle = SlipAngle;
		return Output;
	}

	UpdateState(Setup, DeltaTime, SlipAngle, SpeedKph, Handbrake, bAnyWheelGrounded);
	UpdateScoring(Setup, DeltaTime, SlipAngle);

	// Intensity ramps from the entry threshold up to the fully-sideways angle and
	// scales every assist below, so grip and yaw help fade in rather than snap on.
	const float AbsSlip = FMath::Abs(SlipAngle);
	const float RawIntensity = FMath::GetRangePct(Setup.EntryAngle, Setup.FullIntensityAngle, AbsSlip);
	const float TargetIntensity = (Info.State == EMWDriftState::None) ? 0.f : FMath::Clamp(RawIntensity, 0.f, 1.f);
	Info.Intensity = Approach(Info.Intensity, TargetIntensity, 9.f, DeltaTime);

	if (!bAnyWheelGrounded || Info.Intensity <= KINDA_SMALL_NUMBER)
	{
		PreviousSlipAngle = SlipAngle;
		return Output;
	}

	// Blend grip toward the drift values by intensity: the rear lets go so the
	// slide sustains, the front bites harder so steering still does something.
	Output.RearGripMultiplier = FMath::Lerp(1.f, Setup.DriftRearGrip, Info.Intensity);
	Output.FrontGripMultiplier = FMath::Lerp(1.f, Setup.DriftFrontGrip, Info.Intensity);

	const float DriftSign = FMath::Sign(SlipAngle);

	if (AbsSlip > Setup.SpinoutAngle)
	{
		// Past the spinout limit the assist stops helping the slide and starts
		// recovering it, pulling the nose back in line before the car swaps ends.
		const float Excess = FMath::Clamp((AbsSlip - Setup.SpinoutAngle) / 30.f, 0.f, 1.f);
		Output.YawAssistTorque = -DriftSign * Setup.YawAssistTorque * Excess * 1.4f;
		Output.CountersteerAngle = 0.f;
	}
	else
	{
		// Yaw assist follows the player: steering into the slide holds or deepens
		// it, steering out of it helps the car straighten.
		const float SteerAlignment = FMath::Clamp(SteeringInput * DriftSign, -1.f, 1.f);
		const float ThrottleFactor = FMath::Lerp(0.55f, 1.f, FMath::Clamp(Throttle, 0.f, 1.f));

		Output.YawAssistTorque = DriftSign * Setup.YawAssistTorque * SteerAlignment * Info.Intensity * ThrottleFactor;

		// Automatic countersteer nudges the wheels back toward the slide direction
		// so the player is not fighting the whole correction themselves.
		Output.CountersteerAngle = -DriftSign * Info.Intensity;
	}

	// Without a push along the heading, a slide bleeds speed fast enough that
	// drifting is never the quick way round a corner.
	Output.ForwardThrust = Setup.DriftThrustN * Info.Intensity * FMath::Clamp(Throttle, 0.f, 1.f);

	PreviousSlipAngle = SlipAngle;
	return Output;
}

void FMWDriftController::UpdateState(const FMWDriftSetup& Setup, float DeltaTime, float SlipAngle, float SpeedKph, float Handbrake, bool bGrounded)
{
	const float AbsSlip = FMath::Abs(SlipAngle);
	const bool bFastEnough = SpeedKph >= Setup.MinimumSpeedKph;

	if (!bGrounded || !bFastEnough)
	{
		// Airborne or crawling: no drift, but keep any banked score.
		if (Info.State != EMWDriftState::None)
		{
			Info.State = EMWDriftState::Exiting;
			ExitTimer += DeltaTime;
			if (ExitTimer > 0.4f)
			{
				CancelDrift();
			}
		}
		return;
	}

	switch (Info.State)
	{
	case EMWDriftState::None:
	{
		// The handbrake is a deliberate drift request, so it lowers the bar for entry.
		const float EntryThreshold = Handbrake > 0.2f ? Setup.EntryAngle * 0.55f : Setup.EntryAngle;
		if (AbsSlip >= EntryThreshold)
		{
			Info.State = EMWDriftState::Entering;
			Info.Duration = 0.f;
			ExitTimer = 0.f;
		}
		break;
	}

	case EMWDriftState::Entering:
	{
		Info.Duration += DeltaTime;

		// Commit once the slide is clearly building rather than a twitch of the wheel.
		if (AbsSlip >= Setup.EntryAngle && AbsSlip > FMath::Abs(PreviousSlipAngle) - 0.5f)
		{
			if (Info.Duration > 0.12f)
			{
				Info.State = EMWDriftState::Drifting;
			}
		}
		else if (AbsSlip < Setup.ExitAngle)
		{
			CancelDrift();
		}
		break;
	}

	case EMWDriftState::Drifting:
	{
		Info.Duration += DeltaTime;

		if (AbsSlip < Setup.ExitAngle)
		{
			Info.State = EMWDriftState::Exiting;
			ExitTimer = 0.f;
		}
		break;
	}

	case EMWDriftState::Exiting:
	{
		Info.Duration += DeltaTime;
		ExitTimer += DeltaTime;

		if (AbsSlip >= Setup.EntryAngle)
		{
			// Caught it: fall straight back into the drift without losing the chain.
			Info.State = EMWDriftState::Drifting;
			ExitTimer = 0.f;
		}
		else if (ExitTimer > 0.35f)
		{
			CancelDrift();
		}
		break;
	}
	}
}

void FMWDriftController::UpdateScoring(const FMWDriftSetup& Setup, float DeltaTime, float SlipAngle)
{
	if (Info.State == EMWDriftState::Drifting)
	{
		Info.Multiplier = FMath::Min(Info.Multiplier + Setup.MultiplierGainRate * DeltaTime, Setup.MaxMultiplier);
		Info.Score += FMath::Abs(SlipAngle) * Setup.ScoreRate * Info.Multiplier * DeltaTime;
	}
}

void FMWDriftController::CancelDrift()
{
	Info.State = EMWDriftState::None;
	Info.Intensity = 0.f;
	Info.Duration = 0.f;
	Info.Score = 0.f;
	Info.Multiplier = 1.f;
	ExitTimer = 0.f;
}

// Original arcade vehicle physics for RacingPartyGame.

#include "MWEngine.h"
#include "MWVehicleTypes.h"

using namespace MWVehicleMath;

void FMWEngine::Update(const FMWEngineSetup& Setup, float DeltaTime, float Throttle, float DrivetrainRPM, float ClutchEngagement, bool bInGear)
{
	Throttle = FMath::Clamp(Throttle, 0.f, 1.f);
	ClutchEngagement = FMath::Clamp(ClutchEngagement, 0.f, 1.f);

	// Free-revving target: the crank accelerates on throttle and decays on its own
	// inertia otherwise. Heavier flywheels (higher EngineInertia) rev more lazily.
	const float InertiaScale = 1.f / FMath::Max(Setup.EngineInertia, 0.01f);
	const float RevTarget = FMath::Lerp(Setup.IdleRPM, Setup.RevLimiterRPM, Throttle);
	const float RevRate = Setup.FreeRevRate * InertiaScale * (Throttle > 0.05f ? 1.f : 0.55f);

	float FreeRevRPM = CurrentRPM;
	FreeRevRPM += FMath::Sign(RevTarget - FreeRevRPM) * RevRate * DeltaTime;

	// Do not overshoot the target when stepping toward it.
	if ((RevTarget - CurrentRPM) * (RevTarget - FreeRevRPM) < 0.f)
	{
		FreeRevRPM = RevTarget;
	}

	// While in gear the wheels win in proportion to how locked the clutch is.
	const float TargetRPM = bInGear
		? FMath::Lerp(FreeRevRPM, DrivetrainRPM, ClutchEngagement)
		: FreeRevRPM;

	// A slipping clutch should not snap the crank instantly to drivetrain speed.
	const float BlendRate = FMath::Lerp(8.f, 30.f, ClutchEngagement);
	CurrentRPM = Approach(CurrentRPM, TargetRPM, BlendRate, DeltaTime);
	CurrentRPM = FMath::Clamp(CurrentRPM, Setup.IdleRPM, Setup.RevLimiterRPM);

	UpdateBoost(Setup, DeltaTime, Throttle);

	OutputTorqueNm = ComputeTorqueNm(Setup, Throttle);
}

void FMWEngine::UpdateBoost(const FMWEngineSetup& Setup, float DeltaTime, float Throttle)
{
	const bool bSpooling = Throttle > 0.4f && CurrentRPM > Setup.BoostThresholdRPM;

	if (bSpooling)
	{
		const float SpoolRate = 1.f / FMath::Max(Setup.BoostSpoolTime, 0.01f);
		BoostLevel = FMath::Min(BoostLevel + SpoolRate * DeltaTime * Throttle, 1.f);
	}
	else
	{
		const float DecayRate = 1.f / FMath::Max(Setup.BoostDecayTime, 0.01f);
		BoostLevel = FMath::Max(BoostLevel - DecayRate * DeltaTime, 0.f);
	}
}

float FMWEngine::ComputeTorqueNm(const FMWEngineSetup& Setup, float Throttle) const
{
	const FRichCurve* Curve = Setup.TorqueCurve.GetRichCurveConst();
	const float NormalisedTorque = (Curve && Curve->GetNumKeys() > 0)
		? FMath::Max(Curve->Eval(CurrentRPM), 0.f)
		: 1.f;

	float Torque = Setup.MaxTorqueNm * NormalisedTorque * Throttle;

	// Forced induction and nitrous stack multiplicatively on the curve output.
	Torque *= FMath::Lerp(1.f, Setup.MaxBoostMultiplier, BoostLevel);

	if (bNitrousActive)
	{
		Torque *= Setup.NitrousTorqueMultiplier;
	}

	// Engine braking scales with revs and only bites off throttle. This is what
	// makes lifting mid-corner rotate the car rather than coasting on forever.
	const float BrakingTorque = Setup.EngineBrakingNm * (CurrentRPM / 1000.f) * (1.f - Throttle);
	Torque -= BrakingTorque;

	// Soft cut approaching the limiter, hard cut past it.
	if (CurrentRPM >= Setup.RevLimiterRPM - KINDA_SMALL_NUMBER)
	{
		Torque = FMath::Min(Torque, 0.f);
	}
	else if (CurrentRPM > Setup.RedlineRPM)
	{
		const float OverRev = (CurrentRPM - Setup.RedlineRPM) / FMath::Max(Setup.RevLimiterRPM - Setup.RedlineRPM, 1.f);
		Torque *= FMath::Max(1.f - OverRev, 0.f);
	}

	return Torque;
}

void FMWEngine::UpdateNitrous(const FMWEngineSetup& Setup, float DeltaTime, bool bNitrousRequested)
{
	// Re-engaging requires more than a dribble left in the bottle, so tapping the
	// button on an almost-empty tank does nothing instead of stuttering.
	const float RequiredLevel = bNitrousActive ? 0.f : Setup.NitrousMinimumToEngage;
	const bool bCanUse = bNitrousRequested && NitrousLevel > RequiredLevel;

	if (bCanUse)
	{
		const float DrainRate = 1.f / FMath::Max(Setup.NitrousCapacity, 0.01f);
		NitrousLevel = FMath::Max(NitrousLevel - DrainRate * DeltaTime, 0.f);
		bNitrousActive = NitrousLevel > 0.f;
	}
	else
	{
		bNitrousActive = false;
		const float RechargeRate = 1.f / FMath::Max(Setup.NitrousRechargeTime, 0.01f);
		NitrousLevel = FMath::Min(NitrousLevel + RechargeRate * DeltaTime, 1.f);
	}
}

// Original arcade vehicle physics for RacingPartyGame.

#include "MWVehicleTuning.h"

namespace
{
	/**
	 *  Builds the default torque curve: a broad plateau between roughly half
	 *  revs and just past peak power, falling away toward the limiter.
	 *  X is a fraction of redline, remapped to real RPM by the caller.
	 */
	void BuildDefaultTorqueCurve(FRichCurve& Curve, float RedlineRPM)
	{
		const TArray<TPair<float, float>> Shape =
		{
			{ 0.00f, 0.35f },
			{ 0.12f, 0.58f },
			{ 0.28f, 0.80f },
			{ 0.45f, 0.93f },
			{ 0.62f, 1.00f },
			{ 0.78f, 0.98f },
			{ 0.90f, 0.88f },
			{ 1.00f, 0.74f },
			{ 1.10f, 0.52f }
		};

		Curve.Reset();
		for (const TPair<float, float>& Point : Shape)
		{
			const FKeyHandle Handle = Curve.AddKey(Point.Key * RedlineRPM, Point.Value);
			Curve.SetKeyInterpMode(Handle, RCIM_Cubic);
		}
	}

	/**
	 *  Normalised grip against normalised slip.
	 *  Rises steeply to 1 at the peak, then decays to the saturated plateau
	 *  rather than collapsing, which keeps slides catchable.
	 */
	void BuildDefaultGripCurve(FRichCurve& Curve, float SaturatedFraction)
	{
		const TArray<TPair<float, float>> Shape =
		{
			{ 0.00f, 0.00f },
			{ 0.35f, 0.55f },
			{ 0.70f, 0.90f },
			{ 1.00f, 1.00f },
			{ 1.50f, 0.96f },
			{ 2.50f, 0.90f },
			{ 4.00f, 0.84f },
			{ 8.00f, SaturatedFraction }
		};

		Curve.Reset();
		for (const TPair<float, float>& Point : Shape)
		{
			const FKeyHandle Handle = Curve.AddKey(Point.Key, Point.Value);
			Curve.SetKeyInterpMode(Handle, RCIM_Cubic);
		}
	}
}

UMWVehicleTuning::UMWVehicleTuning()
{
	EnsureDefaultCurves();
}

void UMWVehicleTuning::EnsureDefaultCurves()
{
	if (Engine.TorqueCurve.GetRichCurve()->GetNumKeys() == 0)
	{
		BuildDefaultTorqueCurve(*Engine.TorqueCurve.GetRichCurve(), Engine.RedlineRPM);
	}

	if (Tires.LongitudinalGripCurve.GetRichCurve()->GetNumKeys() == 0)
	{
		BuildDefaultGripCurve(*Tires.LongitudinalGripCurve.GetRichCurve(), Tires.SaturatedGripFraction);
	}

	if (Tires.LateralGripCurve.GetRichCurve()->GetNumKeys() == 0)
	{
		BuildDefaultGripCurve(*Tires.LateralGripCurve.GetRichCurve(), Tires.SaturatedGripFraction);
	}
}

void UMWVehicleTuning::PostLoad()
{
	Super::PostLoad();
	EnsureDefaultCurves();
}

#if WITH_EDITOR
void UMWVehicleTuning::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	EnsureDefaultCurves();
}
#endif

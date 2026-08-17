// Original arcade vehicle physics for RacingPartyGame.
// All tunable parameters for one car, authored as a data asset.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "MWVehicleTypes.h"
#include "MWVehicleTuning.generated.h"

/** Engine, induction and nitrous parameters. */
USTRUCT(BlueprintType)
struct FMWEngineSetup
{
	GENERATED_BODY()

	/** Peak crank torque in newton-metres before the torque curve is applied */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0"))
	float MaxTorqueNm = 420.f;

	/**
	 *  Normalised torque against RPM. X is engine RPM, Y is 0..1 scaling of MaxTorqueNm.
	 *  Leave empty to use a built-in curve that peaks around 70% of redline.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine")
	FRuntimeFloatCurve TorqueCurve;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0"))
	float IdleRPM = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0"))
	float RedlineRPM = 7200.f;

	/** Hard cut RPM; the limiter chops torque above this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0"))
	float RevLimiterRPM = 7600.f;

	/** Rotational inertia of the crank assembly in kg*m^2; higher revs more slowly */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0.01"))
	float EngineInertia = 0.4f;

	/** Retarding torque applied per 1000 RPM when off throttle, in Nm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0"))
	float EngineBrakingNm = 28.f;

	/** How quickly the free-revving engine climbs when out of gear, in RPM/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine", meta = (ClampMin = "0"))
	float FreeRevRate = 9000.f;

	/** Torque multiplier at full boost. 1 disables forced induction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Induction", meta = (ClampMin = "1"))
	float MaxBoostMultiplier = 1.25f;

	/** Seconds of sustained throttle to reach full boost */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Induction", meta = (ClampMin = "0"))
	float BoostSpoolTime = 1.1f;

	/** Seconds for boost to bleed off once off throttle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Induction", meta = (ClampMin = "0"))
	float BoostDecayTime = 0.45f;

	/** Boost only builds above this RPM */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Induction", meta = (ClampMin = "0"))
	float BoostThresholdRPM = 2600.f;

	/** Extra torque multiplier while nitrous is active */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nitrous", meta = (ClampMin = "1"))
	float NitrousTorqueMultiplier = 1.65f;

	/** Additional straight-line shove while nitrous is active, in newtons */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nitrous", meta = (ClampMin = "0"))
	float NitrousThrustN = 5200.f;

	/** Seconds of nitrous available from a full bottle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nitrous", meta = (ClampMin = "0"))
	float NitrousCapacity = 5.f;

	/** Seconds to refill an empty bottle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nitrous", meta = (ClampMin = "0.01"))
	float NitrousRechargeTime = 22.f;

	/** Nitrous cannot be re-engaged below this fraction of a full bottle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Nitrous", meta = (ClampMin = "0", ClampMax = "1"))
	float NitrousMinimumToEngage = 0.12f;
};

/** Gearbox and differential parameters. */
USTRUCT(BlueprintType)
struct FMWTransmissionSetup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission")
	EMWDriveType DriveType = EMWDriveType::RearWheelDrive;

	/** Forward gear ratios, first to top */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission")
	TArray<float> ForwardGearRatios = { 3.35f, 2.16f, 1.58f, 1.19f, 0.95f, 0.78f };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0.1"))
	float ReverseGearRatio = 3.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0.1"))
	float FinalDriveRatio = 3.7f;

	/** Drivetrain efficiency, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0.1", ClampMax = "1"))
	float DrivetrainEfficiency = 0.88f;

	/** Automatic upshift happens at this fraction of redline */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0.1", ClampMax = "1.2"))
	float UpshiftRPMFraction = 0.94f;

	/** Automatic downshift happens below this fraction of redline */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0.05", ClampMax = "1"))
	float DownshiftRPMFraction = 0.45f;

	/** Seconds of torque cut during a shift */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0"))
	float ShiftTime = 0.18f;

	/** Minimum seconds between shifts, prevents hunting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0"))
	float ShiftCooldown = 0.35f;

	/** Seconds for the clutch to fully engage after a shift or launch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0.01"))
	float ClutchEngageTime = 0.22f;

	/** Torque multiplier applied for a short window after an upshift, for arcade punch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "1"))
	float ShiftBoostMultiplier = 1.12f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Transmission", meta = (ClampMin = "0"))
	float ShiftBoostDuration = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Differential")
	EMWDifferentialType DifferentialType = EMWDifferentialType::LimitedSlip;

	/** How aggressively an LSD equalises the two wheels on an axle, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Differential", meta = (ClampMin = "0", ClampMax = "1"))
	float LimitedSlipBias = 0.65f;

	/** Fraction of torque sent to the front axle on AWD, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Differential", meta = (ClampMin = "0", ClampMax = "1"))
	float FrontTorqueSplit = 0.35f;
};

/** Raycast suspension parameters. */
USTRUCT(BlueprintType)
struct FMWSuspensionSetup
{
	GENERATED_BODY()

	/** Total suspension travel in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "1", Units = "cm"))
	float TravelLength = 22.f;

	/** Spring rate in N/cm at the front axle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "1"))
	float FrontSpringRate = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "1"))
	float RearSpringRate = 850.f;

	/** Damper rate in N per cm/s, compression stroke */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0"))
	float CompressionDamping = 65.f;

	/** Damper rate in N per cm/s, rebound stroke. Usually stiffer than compression */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0"))
	float ReboundDamping = 95.f;

	/** Anti-roll stiffness in N/cm of left-right compression difference, front axle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0"))
	float FrontAntiRollBar = 420.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0"))
	float RearAntiRollBar = 300.f;

	/** Extra force applied when the suspension bottoms out, in N/cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0"))
	float BumpStopRate = 4200.f;

	/** Compression above which the bump stop engages, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension", meta = (ClampMin = "0.5", ClampMax = "1"))
	float BumpStopThreshold = 0.9f;
};

/** Tire grip curves and load sensitivity. */
USTRUCT(BlueprintType)
struct FMWTireSetup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "1", Units = "cm"))
	float WheelRadius = 34.f;

	/** Wheel plus tire rotational inertia in kg*m^2 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.1"))
	float WheelInertia = 1.6f;

	/** Peak friction coefficient of the front tires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.1"))
	float FrontPeakFriction = 1.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.1"))
	float RearPeakFriction = 1.9f;

	/** Slip ratio at which longitudinal grip peaks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.01"))
	float PeakSlipRatio = 0.16f;

	/** Slip angle in degrees at which lateral grip peaks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.5"))
	float PeakSlipAngle = 8.5f;

	/**
	 *  Fraction of peak grip retained once fully saturated past the peak.
	 *  High values (0.7+) keep slides controllable, which is what makes an arcade
	 *  handling model forgiving rather than snappy.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.1", ClampMax = "1"))
	float SaturatedGripFraction = 0.78f;

	/**
	 *  How much grip falls off as load increases.
	 *  0 means grip scales linearly with load; 0.3 is a realistic road tire.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0", ClampMax = "0.8"))
	float LoadSensitivity = 0.22f;

	/** Optional override of the normalised longitudinal grip curve (X = slip ratio / peak, Y = 0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire")
	FRuntimeFloatCurve LongitudinalGripCurve;

	/** Optional override of the normalised lateral grip curve (X = slip angle / peak, Y = 0..1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire")
	FRuntimeFloatCurve LateralGripCurve;

	/** Rolling resistance as a fraction of normal load */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0", ClampMax = "0.1"))
	float RollingResistance = 0.014f;
};

/** Steering feel, including the speed-sensitive falloff. */
USTRUCT(BlueprintType)
struct FMWSteeringSetup
{
	GENERATED_BODY()

	/** Maximum steer angle in degrees at a standstill */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "1", ClampMax = "75"))
	float MaxSteerAngle = 38.f;

	/** Steer angle in degrees at and above SteerFalloffSpeed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "1", ClampMax = "75"))
	float MinSteerAngle = 11.f;

	/** Speed in km/h at which the steer angle has fully fallen off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "10"))
	float SteerFalloffSpeed = 220.f;

	/** Degrees per second the steering rack can move toward the target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "1"))
	float SteerRate = 320.f;

	/** Degrees per second the rack returns to centre when input is released */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "1"))
	float SteerReturnRate = 420.f;

	/**
	 *  Automatic countersteer applied during a slide, 0..1.
	 *  This is the single biggest contributor to a car feeling arcade-friendly.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "0", ClampMax = "1"))
	float CountersteerAssist = 0.55f;

	/** Maximum degrees of assist the countersteer helper may add */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "0"))
	float MaxCountersteerAngle = 22.f;

	/** Ackermann geometry factor, 0 = parallel steering, 1 = full Ackermann */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Steering", meta = (ClampMin = "0", ClampMax = "1"))
	float AckermannFactor = 0.6f;
};

/** Braking, including handbrake and the arcade ABS helper. */
USTRUCT(BlueprintType)
struct FMWBrakeSetup
{
	GENERATED_BODY()

	/** Total brake torque in N*m at full pedal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes", meta = (ClampMin = "0"))
	float MaxBrakeTorqueNm = 3400.f;

	/** Fraction of brake torque sent to the front axle, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes", meta = (ClampMin = "0", ClampMax = "1"))
	float FrontBrakeBias = 0.62f;

	/** Handbrake torque in N*m applied to the rear axle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes", meta = (ClampMin = "0"))
	float HandbrakeTorqueNm = 4200.f;

	/**
	 *  Rear lateral grip multiplier while the handbrake is pulled.
	 *  Low values make the back step out instantly, which is how arcade racers
	 *  let players trigger a drift on demand.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes", meta = (ClampMin = "0.05", ClampMax = "1"))
	float HandbrakeGripMultiplier = 0.35f;

	/** Enables the slip-limiting ABS helper */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes")
	bool bEnableABS = true;

	/** ABS releases brake torque once slip ratio passes this magnitude */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes", meta = (ClampMin = "0.05", ClampMax = "1"))
	float ABSSlipThreshold = 0.28f;

	/** Extra deceleration applied when brake and throttle are both released, in N */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Brakes", meta = (ClampMin = "0"))
	float CoastBrakeN = 800.f;
};

/** Drag, downforce and the arcade handling assists. */
USTRUCT(BlueprintType)
struct FMWAeroSetup
{
	GENERATED_BODY()

	/** Drag coefficient times frontal area; ~0.8 for a saloon, ~0.6 for a coupe */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aero", meta = (ClampMin = "0"))
	float DragCoefficient = 0.72f;

	/** Downforce in newtons generated at 100 km/h, front axle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aero", meta = (ClampMin = "0"))
	float FrontDownforceAt100 = 380.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aero", meta = (ClampMin = "0"))
	float RearDownforceAt100 = 520.f;

	/** Hard speed cap in km/h; drag is boosted sharply above it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Aero", meta = (ClampMin = "10"))
	float TopSpeedKph = 305.f;
};

/** Airborne behaviour and general stability helpers. */
USTRUCT(BlueprintType)
struct FMWStabilitySetup
{
	GENERATED_BODY()

	/** Torque that levels the car toward horizontal while airborne, in N*m per radian */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air Control", meta = (ClampMin = "0"))
	float AirLevelingTorque = 5200.f;

	/** Damping applied to airborne angular velocity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air Control", meta = (ClampMin = "0"))
	float AirAngularDamping = 1.8f;

	/** Player pitch/roll authority while airborne, in N*m */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air Control", meta = (ClampMin = "0"))
	float AirControlTorque = 2600.f;

	/** Downward force applied while airborne to shorten jumps, in N */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Air Control", meta = (ClampMin = "0"))
	float AirGravityBoost = 3200.f;

	/**
	 *  Extra yaw damping applied when grounded and not drifting.
	 *  Kills the twitchy oscillation a pure force model produces at speed.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stability", meta = (ClampMin = "0"))
	float YawDamping = 0.35f;

	/** Fraction of the roll moment fed back as chassis stabilisation, 0..1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stability", meta = (ClampMin = "0", ClampMax = "1"))
	float RollStabilisation = 0.25f;

	/** Vertical offset in cm applied to the centre of mass; negative lowers it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stability", meta = (Units = "cm"))
	float CentreOfMassHeightOffset = -18.f;

	/** Longitudinal offset in cm applied to the centre of mass; positive moves it forward */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stability", meta = (Units = "cm"))
	float CentreOfMassForwardOffset = 0.f;
};

/** Drift state machine tuning. */
USTRUCT(BlueprintType)
struct FMWDriftSetup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift")
	bool bEnableDriftAssist = true;

	/** Slip angle in degrees at which a drift begins */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "1"))
	float EntryAngle = 12.f;

	/** Slip angle in degrees below which the drift ends */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0.5"))
	float ExitAngle = 6.f;

	/** Slip angle in degrees at which drift intensity reaches 1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "5"))
	float FullIntensityAngle = 34.f;

	/** Drifts only start above this speed in km/h */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float MinimumSpeedKph = 35.f;

	/** Slip angle in degrees beyond which the assist actively pulls the car straight */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "10"))
	float SpinoutAngle = 78.f;

	/** Yaw torque in N*m that rotates the car into the steered direction while drifting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float YawAssistTorque = 9000.f;

	/** Rear lateral grip multiplier at full drift intensity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0.1", ClampMax = "1"))
	float DriftRearGrip = 0.62f;

	/** Front lateral grip multiplier at full drift intensity; above 1 sharpens turn-in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0.5", ClampMax = "2"))
	float DriftFrontGrip = 1.15f;

	/**
	 *  Forward force in newtons applied along the chassis while drifting.
	 *  Without this a slide scrubs off all speed and drifting is never worth doing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift", meta = (ClampMin = "0"))
	float DriftThrustN = 4200.f;

	/** Points per second per degree of slip angle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift Scoring", meta = (ClampMin = "0"))
	float ScoreRate = 2.6f;

	/** Multiplier gained per second of held drift */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift Scoring", meta = (ClampMin = "0"))
	float MultiplierGainRate = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drift Scoring", meta = (ClampMin = "1"))
	float MaxMultiplier = 6.f;
};

/**
 *  Complete tuning set for one car.
 *  Create one asset per vehicle and assign it on the chassis component.
 */
UCLASS(BlueprintType)
class RACINGPARTYGAMECPLUS_API UMWVehicleTuning : public UDataAsset
{
	GENERATED_BODY()

public:
	UMWVehicleTuning();

	/** Display name shown in the garage UI */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	FText DisplayName;

	/** Chassis mass in kg. Applied to the body on startup */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle", meta = (ClampMin = "100"))
	float MassKg = 1480.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWEngineSetup Engine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWTransmissionSetup Transmission;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWSuspensionSetup Suspension;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWTireSetup Tires;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWSteeringSetup Steering;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWBrakeSetup Brakes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWAeroSetup Aero;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWStabilitySetup Stability;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FMWDriftSetup Drift;

	/** Fills any empty curve with a sensible default shape. Called on load and on edit. */
	void EnsureDefaultCurves();

	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};

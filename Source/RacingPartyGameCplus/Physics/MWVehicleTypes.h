// Original arcade vehicle physics for RacingPartyGame.
// Models the behaviour of mid-2000s arcade racers (torque-curve powertrain,
// raycast suspension, slip-curve tires, explicit drift state machine).

#pragma once

#include "CoreMinimal.h"
#include "MWVehicleTypes.generated.h"

/** Which corner of the car a wheel sits on. */
UENUM(BlueprintType)
enum class EMWWheelPosition : uint8
{
	FrontLeft	UMETA(DisplayName = "Front Left"),
	FrontRight	UMETA(DisplayName = "Front Right"),
	RearLeft	UMETA(DisplayName = "Rear Left"),
	RearRight	UMETA(DisplayName = "Rear Right"),
	MAX			UMETA(Hidden)
};

/** How engine torque is split across the axles. */
UENUM(BlueprintType)
enum class EMWDriveType : uint8
{
	RearWheelDrive	UMETA(DisplayName = "RWD"),
	FrontWheelDrive	UMETA(DisplayName = "FWD"),
	AllWheelDrive	UMETA(DisplayName = "AWD")
};

/** Differential behaviour used when splitting torque between the two wheels on an axle. */
UENUM(BlueprintType)
enum class EMWDifferentialType : uint8
{
	/** Torque splits evenly; the unloaded wheel spins freely. */
	Open			UMETA(DisplayName = "Open"),
	/** Torque biases toward the wheel with grip. */
	LimitedSlip		UMETA(DisplayName = "Limited Slip"),
	/** Both wheels are forced to the same speed. */
	Locked			UMETA(DisplayName = "Locked")
};

/** Stage of the drift state machine. */
UENUM(BlueprintType)
enum class EMWDriftState : uint8
{
	/** Not sliding; full grip model. */
	None		UMETA(DisplayName = "None"),
	/** Slip angle has crossed the entry threshold but the drift is not yet committed. */
	Entering	UMETA(DisplayName = "Entering"),
	/** Committed slide; rear grip is reduced and yaw assist is active. */
	Drifting	UMETA(DisplayName = "Drifting"),
	/** Slip is collapsing back toward zero; grip blends back in. */
	Exiting		UMETA(DisplayName = "Exiting")
};

/** State of the automatic gearbox. */
UENUM(BlueprintType)
enum class EMWTransmissionState : uint8
{
	/** Clutch engaged, torque flowing. */
	Engaged		UMETA(DisplayName = "Engaged"),
	/** Mid-shift: torque is cut while the next gear is selected. */
	Shifting	UMETA(DisplayName = "Shifting"),
	/** Clutch slipping, typically just after a launch or a shift. */
	Slipping	UMETA(DisplayName = "Slipping")
};

/**
 *  Per-frame driver input, normalised.
 *  Kept as a plain struct so the simulation is independent of any input system.
 */
USTRUCT(BlueprintType)
struct FMWVehicleInput
{
	GENERATED_BODY()

	/** Throttle, 0..1 */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Throttle = 0.f;

	/** Foot brake, 0..1 */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Brake = 0.f;

	/** Steering, -1 (left) .. 1 (right) */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Steering = 0.f;

	/** Handbrake, 0..1 */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Handbrake = 0.f;

	/** Nitrous held this frame */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	bool bNitrous = false;

	/** Speedbreaker held this frame */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	bool bSpeedbreaker = false;

	/** Requests a manual upshift (consumed on read) */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	bool bShiftUp = false;

	/** Requests a manual downshift (consumed on read) */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	bool bShiftDown = false;

	void Reset()
	{
		Throttle = 0.f;
		Brake = 0.f;
		Steering = 0.f;
		Handbrake = 0.f;
		bNitrous = false;
		bSpeedbreaker = false;
		bShiftUp = false;
		bShiftDown = false;
	}
};

/**
 *  Everything the simulation tracks for a single wheel.
 *  Read this on the game thread to drive wheel meshes, tire smoke and skid decals.
 */
USTRUCT(BlueprintType)
struct FMWWheelState
{
	GENERATED_BODY()

	/** Which corner this is */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	EMWWheelPosition Position = EMWWheelPosition::FrontLeft;

	/** Resting attach point in body space (suspension top mount) */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	FVector LocalRestPosition = FVector::ZeroVector;

	/** World position of the wheel centre after suspension compression */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	FVector WorldPosition = FVector::ZeroVector;

	/** Contact point on the ground, valid when bGrounded */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	FVector ContactPoint = FVector::ZeroVector;

	/** Ground normal at the contact point, valid when bGrounded */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	FVector ContactNormal = FVector::UpVector;

	/** True when the suspension raycast found ground within travel */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	bool bGrounded = false;

	/** Suspension compression, 0 (fully extended) .. 1 (bottomed out) */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float Compression = 0.f;

	/** Compression from the previous substep, used for damper velocity */
	float PreviousCompression = 0.f;

	/** Rate of change of compression in cm/s (positive = compressing) */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float CompressionVelocity = 0.f;

	/** Vertical load carried by this tire in newtons */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float NormalLoad = 0.f;

	/** Current steer angle in degrees (front wheels only) */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float SteerAngle = 0.f;

	/** Wheel spin speed in radians/second */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float AngularVelocity = 0.f;

	/** Accumulated spin angle in degrees, for mesh rotation */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float RotationAngle = 0.f;

	/** Longitudinal slip ratio; positive is wheelspin, negative is lockup */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float SlipRatio = 0.f;

	/** Lateral slip angle in degrees */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float SlipAngle = 0.f;

	/** Drive torque delivered to this wheel this substep, in N*cm */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float DriveTorque = 0.f;

	/** Brake torque applied to this wheel this substep, in N*cm */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float BrakeTorque = 0.f;

	/** Longitudinal tire force in newtons (forward positive) */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float LongitudinalForce = 0.f;

	/** Lateral tire force in newtons (right positive) */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float LateralForce = 0.f;

	/** 0..1 measure of how far past the grip peak this tire is; drives smoke and skids */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float SlipMagnitude = 0.f;

	/** Physical material friction scale sampled from the surface under the wheel */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	float SurfaceFriction = 1.f;

	/** True when this wheel receives engine torque */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	bool bIsDriven = false;

	/** True when this wheel steers */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	bool bIsSteered = false;

	/** True when the handbrake acts on this wheel */
	UPROPERTY(BlueprintReadOnly, Category = "Wheel")
	bool bHandbrakeAffected = false;

	FORCEINLINE bool IsFront() const
	{
		return Position == EMWWheelPosition::FrontLeft || Position == EMWWheelPosition::FrontRight;
	}

	FORCEINLINE bool IsLeft() const
	{
		return Position == EMWWheelPosition::FrontLeft || Position == EMWWheelPosition::RearLeft;
	}
};

/** Snapshot of the drift system, useful for scoring UI and camera shake. */
USTRUCT(BlueprintType)
struct FMWDriftInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Drift")
	EMWDriftState State = EMWDriftState::None;

	/** Chassis slip angle in degrees; sign matches drift direction */
	UPROPERTY(BlueprintReadOnly, Category = "Drift")
	float SlipAngle = 0.f;

	/** 0..1 blend of how committed the drift is; scales grip loss and yaw assist */
	UPROPERTY(BlueprintReadOnly, Category = "Drift")
	float Intensity = 0.f;

	/** Seconds the current drift has been held */
	UPROPERTY(BlueprintReadOnly, Category = "Drift")
	float Duration = 0.f;

	/** Score accumulated during the current drift */
	UPROPERTY(BlueprintReadOnly, Category = "Drift")
	float Score = 0.f;

	/** Chained multiplier that grows the longer a drift is held */
	UPROPERTY(BlueprintReadOnly, Category = "Drift")
	float Multiplier = 1.f;
};

/** Shared math helpers for the vehicle simulation. */
namespace MWVehicleMath
{
	/** Unreal works in cm; most tuning values read better in metres. */
	static constexpr float CmToM = 0.01f;
	static constexpr float MToCm = 100.f;

	/** Speed conversions for UI and speed-sensitive curves. */
	static constexpr float CmsToKph = 0.036f;
	static constexpr float CmsToMph = 0.0223694f;
	static constexpr float KphToCms = 27.7778f;

	static constexpr float RadsToRpm = 9.5492966f;
	static constexpr float RpmToRads = 0.1047198f;

	/**
	 *  Frame-rate independent exponential approach.
	 *  Rate is "fraction remaining after one second", so higher is snappier.
	 */
	FORCEINLINE float Approach(float Current, float Target, float Rate, float DeltaTime)
	{
		return FMath::Lerp(Current, Target, 1.f - FMath::Exp(-Rate * DeltaTime));
	}

	/** Clamps a 2D force vector to lie inside the friction circle of radius MaxForce. */
	FORCEINLINE void ClampToFrictionCircle(float& Longitudinal, float& Lateral, float MaxForce)
	{
		const float Magnitude = FMath::Sqrt(Longitudinal * Longitudinal + Lateral * Lateral);
		if (Magnitude > MaxForce && Magnitude > KINDA_SMALL_NUMBER)
		{
			const float Scale = MaxForce / Magnitude;
			Longitudinal *= Scale;
			Lateral *= Scale;
		}
	}

	/** Signed angle in degrees between the chassis forward vector and its velocity. */
	FORCEINLINE float ComputeSlipAngleDegrees(const FVector& LocalVelocity)
	{
		if (FMath::Abs(LocalVelocity.X) < KINDA_SMALL_NUMBER && FMath::Abs(LocalVelocity.Y) < KINDA_SMALL_NUMBER)
		{
			return 0.f;
		}
		return FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, FMath::Abs(LocalVelocity.X)));
	}
}

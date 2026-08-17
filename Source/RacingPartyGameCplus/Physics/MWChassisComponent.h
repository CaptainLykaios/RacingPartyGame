// Original arcade vehicle physics for RacingPartyGame.
// Main simulation: suspension, tires, aero and force integration.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MWVehicleTypes.h"
#include "MWEngine.h"
#include "MWTransmission.h"
#include "MWDriftController.h"
#include "MWChassisComponent.generated.h"

class UMWVehicleTuning;
class UPrimitiveComponent;

/** Placement and role of one wheel. */
USTRUCT(BlueprintType)
struct FMWWheelConfig
{
	GENERATED_BODY()

	/** Rest position of the wheel centre in body space, in cm */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FVector RestPosition = FVector::ZeroVector;

	/** Bone or socket on the vehicle mesh this wheel drives, for visual placement */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FName BoneName = NAME_None;

	/** Whether this wheel turns with the steering rack */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bSteering = false;

	/** Whether the handbrake locks this wheel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bHandbrake = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMWGearChangedSignature, int32, PreviousGear, int32, NewGear);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMWDriftStateChangedSignature, EMWDriftState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMWLandedSignature, float, ImpactSpeed);

/**
 *  Arcade vehicle simulation driven entirely by forces on a single rigid body.
 *
 *  The component does not move the body itself. Each frame it traces four
 *  suspension rays, runs a fixed-timestep loop that predicts what the body's
 *  velocity would be under the suspension, tire, aero and assist forces, and
 *  then hands the resulting velocity change to the physics engine as one
 *  impulse. Collisions, gravity and contact resolution stay with Chaos.
 *
 *  Attach it to an actor whose root (or a nominated component) is a simulating
 *  primitive, assign a UMWVehicleTuning asset, and set four wheel positions.
 */
UCLASS(ClassGroup = (Vehicle), meta = (BlueprintSpawnableComponent))
class RACINGPARTYGAMECPLUS_API UMWChassisComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMWChassisComponent();

	// Begin UActorComponent interface
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	// End UActorComponent interface

	/** Tuning asset for this car. Required; the component disables itself without one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TObjectPtr<UMWVehicleTuning> Tuning;

	/**
	 *  Body the simulation drives. Leave empty to use the owner's root primitive.
	 *  Must have Simulate Physics enabled.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TObjectPtr<UPrimitiveComponent> VehicleBody;

	/** Wheel placements, in the order of EMWWheelPosition: FL, FR, RL, RR */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TArray<FMWWheelConfig> WheelConfigs;

	/** Physics substeps per second. 120 is stable; raise it for very high speeds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Simulation", meta = (ClampMin = "60", ClampMax = "480"))
	float SubstepFrequency = 120.f;

	/** Upper bound on substeps per frame, so a hitch cannot stall the game */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Simulation", meta = (ClampMin = "1", ClampMax = "32"))
	int32 MaxSubsteps = 8;

	/** Automatic gearbox. Turn off to drive the shift requests manually */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Simulation")
	bool bAutomaticTransmission = true;

	/** Trace channel used by the suspension rays */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Simulation")
	TEnumAsByte<ECollisionChannel> SuspensionTraceChannel = ECC_Visibility;

	/** Draws suspension rays, contact normals and tire force vectors */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Debug")
	bool bDrawDebug = false;

	/** Fired when the gearbox completes a shift */
	UPROPERTY(BlueprintAssignable, Category = "Vehicle|Events")
	FMWGearChangedSignature OnGearChanged;

	/** Fired when the drift state machine changes state */
	UPROPERTY(BlueprintAssignable, Category = "Vehicle|Events")
	FMWDriftStateChangedSignature OnDriftStateChanged;

	/** Fired when the car touches down after being fully airborne */
	UPROPERTY(BlueprintAssignable, Category = "Vehicle|Events")
	FMWLandedSignature OnLanded;

	// --- Input -----------------------------------------------------------

	/** Replaces the whole input state for this frame. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void SetVehicleInput(const FMWVehicleInput& NewInput) { Input = NewInput; }

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void SetThrottleInput(float Value) { Input.Throttle = FMath::Clamp(Value, 0.f, 1.f); }

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void SetBrakeInput(float Value) { Input.Brake = FMath::Clamp(Value, 0.f, 1.f); }

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void SetSteeringInput(float Value) { Input.Steering = FMath::Clamp(Value, -1.f, 1.f); }

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void SetHandbrakeInput(float Value) { Input.Handbrake = FMath::Clamp(Value, 0.f, 1.f); }

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void SetNitrousInput(bool bActive) { Input.bNitrous = bActive; }

	/** Requests a manual shift. Direction is +1 up, -1 down. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void RequestGearShift(int32 Direction);

	// --- State queries ---------------------------------------------------

	/** Forward speed in km/h; negative while reversing. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetForwardSpeedKph() const;

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetForwardSpeedMph() const;

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetEngineRPM() const { return Engine.CurrentRPM; }

	/** Engine RPM as a fraction of redline, for tachometer needles and audio pitch. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetEngineRPMFraction() const;

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	int32 GetCurrentGear() const { return Transmission.CurrentGear; }

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetNitrousLevel() const { return Engine.NitrousLevel; }

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	bool IsNitrousActive() const { return Engine.bNitrousActive; }

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetBoostLevel() const { return Engine.BoostLevel; }

	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	FMWDriftInfo GetDriftInfo() const { return DriftController.Info; }

	/** Direct access to wheel state for C++ callers, with no copy. */
	const TArray<FMWWheelState>& GetWheelStates() const { return Wheels; }

	/** Copy of all four wheel states, for Blueprint. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	TArray<FMWWheelState> GetAllWheelStates() const { return Wheels; }

	/** Wheel state for one corner. Returns an empty state if the index is invalid. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	FMWWheelState GetWheelState(EMWWheelPosition Position) const;

	/** True when at least one tire is on the ground. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	bool IsGrounded() const;

	/** Highest slip magnitude across all wheels, for tire smoke and skid audio. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetMaxSlipMagnitude() const;

	/** Current steering rack angle in degrees, including any countersteer assist. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|State")
	float GetSteeringAngle() const { return CurrentSteerAngle; }

	// --- Control ---------------------------------------------------------

	/** Clears velocity and drops the car upright at a transform. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void ResetVehicleTo(const FTransform& Transform);

	/** Uprights the car in place, keeping its position and heading. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void ResetVehicleInPlace();

	/** Re-reads the tuning asset. Call after changing tuning at runtime. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void ApplyTuning();

protected:
	/** Current driver input */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	FMWVehicleInput Input;

	/** Per-wheel simulation state */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	TArray<FMWWheelState> Wheels;

	FMWEngine Engine;
	FMWTransmission Transmission;
	FMWDriftController DriftController;

private:
	/** Cached body state for the current frame, in Unreal units (cm, kg, radians). */
	struct FBodyFrameState
	{
		FTransform Transform = FTransform::Identity;
		FVector LinearVelocity = FVector::ZeroVector;
		FVector AngularVelocity = FVector::ZeroVector;
		FVector CentreOfMass = FVector::ZeroVector;
		FVector InverseInertiaLocal = FVector::ZeroVector;
		float Mass = 1500.f;
		float InverseMass = 1.f / 1500.f;
	};

	FBodyFrameState Body;

	/** Predicted velocities advanced through the substep loop */
	FVector PredictedLinearVelocity = FVector::ZeroVector;
	FVector PredictedAngularVelocity = FVector::ZeroVector;

	/** Forces accumulated during a single substep, in Unreal force/torque units */
	FVector SubstepForce = FVector::ZeroVector;
	FVector SubstepTorque = FVector::ZeroVector;

	/** Steering rack angle in degrees, before Ackermann */
	float CurrentSteerAngle = 0.f;

	/** Normalised countersteer request produced by the drift controller, -1..1 */
	float CountersteerAngle = 0.f;

	/** Smoothed countersteer angle in degrees actually fed into the rack */
	float AppliedCountersteerAngle = 0.f;

	/** Load a single tire carries when the car sits level, in newtons */
	float NominalWheelLoad = 3600.f;

	/** Leftover time from the previous frame, kept so substeps stay fixed-rate */
	float SubstepAccumulator = 0.f;

	bool bWasAirborne = false;
	int32 LastReportedGear = 1;
	EMWDriftState LastReportedDriftState = EMWDriftState::None;

	/** Resolves the body, applies mass and centre of mass, and builds wheel state. */
	void InitialiseVehicle();

	/** Fills WheelConfigs with a sensible default layout if the designer left it empty. */
	void BuildDefaultWheelConfigs();

	/** Reads mass, inertia, transform and velocities from the physics body. */
	bool CacheBodyState();

	/** Traces one ray per wheel and refreshes contact data. Runs once per frame. */
	void UpdateSuspensionTraces();

	/** Advances the steering rack toward the input, applying the speed-sensitive limit. */
	void UpdateSteering(float DeltaTime);

	/** One fixed-timestep iteration of the force model. */
	void SimulateSubstep(float DeltaTime);

	/** Suspension spring, damper and anti-roll forces. Also refreshes normal loads. */
	void ApplySuspensionForces(float DeltaTime);

	/** Powertrain update and torque distribution to the driven wheels. */
	void ApplyDriveTorque(float DeltaTime);

	/** Brake and handbrake torques, including the ABS helper. */
	void ApplyBrakeTorque(float DeltaTime);

	/** Tire force evaluation, wheel spin integration and force accumulation. */
	void ApplyTireForces(float DeltaTime);

	/** Drag, downforce and the top speed limiter. */
	void ApplyAerodynamics(float DeltaTime);

	/** Drift assist forces, yaw damping and roll stabilisation. */
	void ApplyStabilityForces(float DeltaTime);

	/** Auto-levelling and player pitch/roll authority while airborne. */
	void ApplyAirControl(float DeltaTime);

	/** Writes the accumulated velocity change back to the physics body. */
	void ApplyAccumulatedVelocityChange(float DeltaTime, const FVector& InitialLinear, const FVector& InitialAngular);

	/** Advances wheel spin angles and interpolates visual positions. */
	void UpdateWheelVisuals(float DeltaTime);

	/** Fires the gear, drift and landing delegates. */
	void BroadcastStateEvents();

	/** Adds a force in newtons at a world position, converting to Unreal units. */
	void AddForceAtPosition(const FVector& ForceNewtons, const FVector& WorldPosition);

	/** Adds a torque in newton-metres about a world axis. */
	void AddTorqueNm(const FVector& TorqueNm);

	/** World-space angular acceleration produced by a torque, in rad/s^2. */
	FVector ComputeAngularAcceleration(const FVector& TorqueUnreal) const;

	/** Velocity of a point on the body, in cm/s, using the predicted velocities. */
	FVector GetPointVelocity(const FVector& WorldPosition) const;

	void DrawDebugVisualisation() const;
};

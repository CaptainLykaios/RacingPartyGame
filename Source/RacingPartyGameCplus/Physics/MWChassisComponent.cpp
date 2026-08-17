// Original arcade vehicle physics for RacingPartyGame.

#include "MWChassisComponent.h"

#include "MWVehicleTuning.h"
#include "MWSuspension.h"
#include "MWTireModel.h"

#include "Components/PrimitiveComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodyInstance.h"
#include "DrawDebugHelpers.h"

using namespace MWVehicleMath;

namespace
{
	/** Unreal force is kg*cm/s^2, so a newton is 100 of them. */
	constexpr float NewtonsToUnreal = 100.f;

	/** Unreal torque is kg*cm^2/s^2, so a newton-metre is 10000 of them. */
	constexpr float NmToUnreal = 10000.f;

	/** Sea-level air density in kg/m^3, used by the drag equation. */
	constexpr float AirDensity = 1.225f;

	/** Friction of the default physical material, used to normalise surface grip. */
	constexpr float ReferenceSurfaceFriction = 0.7f;
}

UMWChassisComponent::UMWChassisComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	bAutoActivate = true;
}

void UMWChassisComponent::BeginPlay()
{
	Super::BeginPlay();
	InitialiseVehicle();
}

void UMWChassisComponent::InitialiseVehicle()
{
	if (!Tuning)
	{
		UE_LOG(LogTemp, Error, TEXT("MWChassisComponent on %s has no Tuning asset assigned; simulation disabled."), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}

	if (!VehicleBody)
	{
		VehicleBody = Cast<UPrimitiveComponent>(GetOwner() ? GetOwner()->GetRootComponent() : nullptr);
	}

	if (!VehicleBody)
	{
		UE_LOG(LogTemp, Error, TEXT("MWChassisComponent on %s could not resolve a physics body; simulation disabled."), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}

	if (!VehicleBody->IsSimulatingPhysics())
	{
		UE_LOG(LogTemp, Warning, TEXT("MWChassisComponent on %s: body '%s' is not simulating physics. Enable Simulate Physics on it."),
			*GetNameSafe(GetOwner()), *GetNameSafe(VehicleBody));
	}

	if (WheelConfigs.Num() != static_cast<int32>(EMWWheelPosition::MAX))
	{
		BuildDefaultWheelConfigs();
	}

	ApplyTuning();

	Engine.Initialise(Tuning->Engine);
	Transmission.Initialise(Tuning->Transmission);
	DriftController.Initialise();

	// Build wheel state from the configured layout.
	Wheels.SetNum(static_cast<int32>(EMWWheelPosition::MAX));
	for (int32 Index = 0; Index < Wheels.Num(); ++Index)
	{
		FMWWheelState& Wheel = Wheels[Index];
		const FMWWheelConfig& Config = WheelConfigs[Index];

		Wheel.Position = static_cast<EMWWheelPosition>(Index);
		Wheel.LocalRestPosition = Config.RestPosition;
		Wheel.bIsSteered = Config.bSteering;
		Wheel.bHandbrakeAffected = Config.bHandbrake;

		switch (Tuning->Transmission.DriveType)
		{
		case EMWDriveType::FrontWheelDrive:
			Wheel.bIsDriven = Wheel.IsFront();
			break;
		case EMWDriveType::RearWheelDrive:
			Wheel.bIsDriven = !Wheel.IsFront();
			break;
		case EMWDriveType::AllWheelDrive:
		default:
			Wheel.bIsDriven = true;
			break;
		}
	}

	LastReportedGear = Transmission.CurrentGear;
	LastReportedDriftState = EMWDriftState::None;
}

void UMWChassisComponent::BuildDefaultWheelConfigs()
{
	// A generic saloon footprint, so the component does something sensible before
	// the designer has measured the actual mesh.
	constexpr float HalfTrack = 78.f;
	constexpr float FrontAxle = 135.f;
	constexpr float RearAxle = -130.f;
	constexpr float AxleHeight = -12.f;

	WheelConfigs.Reset();
	WheelConfigs.SetNum(static_cast<int32>(EMWWheelPosition::MAX));

	WheelConfigs[0].RestPosition = FVector(FrontAxle, -HalfTrack, AxleHeight);
	WheelConfigs[0].bSteering = true;
	WheelConfigs[0].BoneName = TEXT("Wheel_FL");

	WheelConfigs[1].RestPosition = FVector(FrontAxle, HalfTrack, AxleHeight);
	WheelConfigs[1].bSteering = true;
	WheelConfigs[1].BoneName = TEXT("Wheel_FR");

	WheelConfigs[2].RestPosition = FVector(RearAxle, -HalfTrack, AxleHeight);
	WheelConfigs[2].bHandbrake = true;
	WheelConfigs[2].BoneName = TEXT("Wheel_RL");

	WheelConfigs[3].RestPosition = FVector(RearAxle, HalfTrack, AxleHeight);
	WheelConfigs[3].bHandbrake = true;
	WheelConfigs[3].BoneName = TEXT("Wheel_RR");

	UE_LOG(LogTemp, Warning, TEXT("MWChassisComponent on %s had no wheel configs; using a default layout."), *GetNameSafe(GetOwner()));
}

void UMWChassisComponent::ApplyTuning()
{
	if (!Tuning || !VehicleBody)
	{
		return;
	}

	Tuning->EnsureDefaultCurves();

	VehicleBody->SetMassOverrideInKg(NAME_None, Tuning->MassKg, true);

	// Dropping the centre of mass is the cheapest way to stop an arcade car
	// rolling over under cornering load; nudging it forward adds understeer.
	if (FBodyInstance* Instance = VehicleBody->GetBodyInstance())
	{
		Instance->COMNudge = FVector(
			Tuning->Stability.CentreOfMassForwardOffset,
			0.f,
			Tuning->Stability.CentreOfMassHeightOffset);
		Instance->UpdateMassProperties();
	}

	const float Gravity = FMath::Abs(GetWorld() ? GetWorld()->GetGravityZ() : -980.f) * CmToM;
	NominalWheelLoad = (Tuning->MassKg * Gravity) / static_cast<int32>(EMWWheelPosition::MAX);
}

void UMWChassisComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Tuning || !VehicleBody || DeltaTime <= 0.f)
	{
		return;
	}

	if (!CacheBodyState())
	{
		return;
	}

	UpdateSuspensionTraces();
	UpdateSteering(DeltaTime);

	const FVector InitialLinear = Body.LinearVelocity;
	const FVector InitialAngular = Body.AngularVelocity;

	PredictedLinearVelocity = InitialLinear;
	PredictedAngularVelocity = InitialAngular;

	// Fixed-timestep loop. Leftover time carries into the next frame so the
	// simulation rate stays constant regardless of frame rate.
	const float FixedStep = 1.f / FMath::Max(SubstepFrequency, 1.f);
	SubstepAccumulator += DeltaTime;

	int32 StepsTaken = 0;
	float SimulatedTime = 0.f;

	while (SubstepAccumulator >= FixedStep && StepsTaken < MaxSubsteps)
	{
		SimulateSubstep(FixedStep);
		SubstepAccumulator -= FixedStep;
		SimulatedTime += FixedStep;
		++StepsTaken;
	}

	// Under a heavy hitch, drop the backlog rather than spiralling.
	if (StepsTaken >= MaxSubsteps)
	{
		SubstepAccumulator = 0.f;
	}

	if (SimulatedTime > 0.f)
	{
		ApplyAccumulatedVelocityChange(SimulatedTime, InitialLinear, InitialAngular);
	}

	UpdateWheelVisuals(DeltaTime);
	BroadcastStateEvents();

	// Manual shift requests are edge triggered.
	Input.bShiftUp = false;
	Input.bShiftDown = false;

	if (bDrawDebug)
	{
		DrawDebugVisualisation();
	}
}

bool UMWChassisComponent::CacheBodyState()
{
	FBodyInstance* Instance = VehicleBody->GetBodyInstance();
	if (!Instance || !Instance->IsValidBodyInstance())
	{
		return false;
	}

	Body.Transform = VehicleBody->GetComponentTransform();
	Body.LinearVelocity = VehicleBody->GetPhysicsLinearVelocity();
	Body.AngularVelocity = VehicleBody->GetPhysicsAngularVelocityInRadians();
	Body.CentreOfMass = VehicleBody->GetCenterOfMass();
	Body.Mass = FMath::Max(Instance->GetBodyMass(), 1.f);
	Body.InverseMass = 1.f / Body.Mass;

	// The inertia tensor comes back as the local-space diagonal.
	const FVector Inertia = Instance->GetBodyInertiaTensor();
	Body.InverseInertiaLocal = FVector(
		Inertia.X > KINDA_SMALL_NUMBER ? 1.f / Inertia.X : 0.f,
		Inertia.Y > KINDA_SMALL_NUMBER ? 1.f / Inertia.Y : 0.f,
		Inertia.Z > KINDA_SMALL_NUMBER ? 1.f / Inertia.Z : 0.f);

	return true;
}

void UMWChassisComponent::UpdateSuspensionTraces()
{
	const FMWSuspensionSetup& Setup = Tuning->Suspension;
	const float WheelRadius = Tuning->Tires.WheelRadius;

	const FVector Up = Body.Transform.GetUnitAxis(EAxis::Z);
	const float TraceLength = Setup.TravelLength + WheelRadius;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MWSuspension), false, GetOwner());
	Params.bReturnPhysicalMaterial = true;

	for (FMWWheelState& Wheel : Wheels)
	{
		const FVector TraceStart = Body.Transform.TransformPosition(Wheel.LocalRestPosition);
		const FVector TraceEnd = TraceStart - Up * TraceLength;

		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, SuspensionTraceChannel, Params);

		Wheel.PreviousCompression = Wheel.Compression;

		if (bHit)
		{
			Wheel.bGrounded = true;
			Wheel.ContactPoint = Hit.ImpactPoint;
			Wheel.ContactNormal = Hit.ImpactNormal;
			Wheel.Compression = MWSuspension::ComputeCompression(Setup, Hit.Distance, WheelRadius);
			Wheel.WorldPosition = TraceStart - Up * (Hit.Distance - WheelRadius);

			const UPhysicalMaterial* PhysMaterial = Hit.PhysMaterial.Get();
			Wheel.SurfaceFriction = PhysMaterial
				? FMath::Clamp(PhysMaterial->Friction / ReferenceSurfaceFriction, 0.1f, 2.f)
				: 1.f;
		}
		else
		{
			Wheel.bGrounded = false;
			Wheel.Compression = 0.f;
			Wheel.NormalLoad = 0.f;
			Wheel.ContactNormal = Up;
			Wheel.ContactPoint = TraceEnd;
			Wheel.WorldPosition = TraceStart - Up * Setup.TravelLength;
			Wheel.SurfaceFriction = 1.f;
		}
	}
}

void UMWChassisComponent::UpdateSteering(float DeltaTime)
{
	const FMWSteeringSetup& Setup = Tuning->Steering;

	// Steering authority falls off with speed. Without this a car is undriveable
	// at 250 km/h because full lock would instantly spin it.
	const float SpeedKph = FMath::Abs(GetForwardSpeedKph());
	const float SpeedAlpha = FMath::Clamp(SpeedKph / FMath::Max(Setup.SteerFalloffSpeed, 1.f), 0.f, 1.f);
	const float MaxAngle = FMath::Lerp(Setup.MaxSteerAngle, Setup.MinSteerAngle, SpeedAlpha);

	const float TargetAngle = Input.Steering * MaxAngle;

	// The rack returns to centre faster than it turns, which is what makes a car
	// feel like it self-centres rather than holding lock.
	const bool bReturning = FMath::Abs(TargetAngle) < FMath::Abs(CurrentSteerAngle);
	const float Rate = bReturning ? Setup.SteerReturnRate : Setup.SteerRate;

	CurrentSteerAngle = FMath::FInterpConstantTo(CurrentSteerAngle, TargetAngle, DeltaTime, Rate);

	// The drift controller asks for countersteer as a normalised amount; convert
	// it to degrees and ease toward it so the assist never snaps the wheels.
	const float AssistTarget = CountersteerAngle * Setup.MaxCountersteerAngle * Setup.CountersteerAssist;
	AppliedCountersteerAngle = Approach(AppliedCountersteerAngle, AssistTarget, 12.f, DeltaTime);

	const float FinalAngle = FMath::Clamp(
		CurrentSteerAngle + AppliedCountersteerAngle,
		-Setup.MaxSteerAngle,
		Setup.MaxSteerAngle);

	// Ackermann: the inside wheel turns more sharply than the outside one.
	for (FMWWheelState& Wheel : Wheels)
	{
		if (!Wheel.bIsSteered)
		{
			Wheel.SteerAngle = 0.f;
			continue;
		}

		const bool bIsInside = (FinalAngle > 0.f) == !Wheel.IsLeft();
		const float AckermannScale = bIsInside
			? 1.f + Setup.AckermannFactor * 0.25f
			: 1.f - Setup.AckermannFactor * 0.25f;

		Wheel.SteerAngle = FinalAngle * AckermannScale;
	}
}

void UMWChassisComponent::SimulateSubstep(float DeltaTime)
{
	SubstepForce = FVector::ZeroVector;
	SubstepTorque = FVector::ZeroVector;

	ApplySuspensionForces(DeltaTime);
	ApplyDriveTorque(DeltaTime);
	ApplyBrakeTorque(DeltaTime);
	ApplyTireForces(DeltaTime);
	ApplyAerodynamics(DeltaTime);
	ApplyStabilityForces(DeltaTime);
	ApplyAirControl(DeltaTime);

	// Integrate the predicted body state. Gravity is included here so damping and
	// load transfer see it, then removed again before the impulse is applied.
	const float GravityZ = GetWorld() ? GetWorld()->GetGravityZ() : -980.f;

	PredictedLinearVelocity += (SubstepForce * Body.InverseMass + FVector(0.f, 0.f, GravityZ)) * DeltaTime;
	PredictedAngularVelocity += ComputeAngularAcceleration(SubstepTorque) * DeltaTime;
}

void UMWChassisComponent::ApplySuspensionForces(float DeltaTime)
{
	const FMWSuspensionSetup& Setup = Tuning->Suspension;
	const FVector Up = Body.Transform.GetUnitAxis(EAxis::Z);

	for (int32 Index = 0; Index < Wheels.Num(); ++Index)
	{
		FMWWheelState& Wheel = Wheels[Index];

		if (!Wheel.bGrounded)
		{
			Wheel.NormalLoad = 0.f;
			Wheel.CompressionVelocity = 0.f;
			continue;
		}

		// Compression is re-anchored by the trace each frame, then advanced within
		// the frame from the predicted motion of this corner of the chassis.
		const FVector WheelVelocity = GetPointVelocity(Wheel.WorldPosition);
		Wheel.CompressionVelocity = -FVector::DotProduct(WheelVelocity, Up);
		Wheel.Compression = FMath::Clamp(
			Wheel.Compression + (Wheel.CompressionVelocity / FMath::Max(Setup.TravelLength, 1.f)) * DeltaTime,
			0.f, 1.f);

		float Force = MWSuspension::ComputeForce(Setup, Wheel.Compression, Wheel.CompressionVelocity, Wheel.IsFront());

		// Anti-roll ties the two wheels on an axle together.
		const int32 OppositeIndex = Wheel.IsLeft() ? Index + 1 : Index - 1;
		if (Wheels.IsValidIndex(OppositeIndex))
		{
			Force += MWSuspension::ComputeAntiRollForce(Setup, Wheel.Compression, Wheels[OppositeIndex].Compression, Wheel.IsFront());
			Force = FMath::Max(Force, 0.f);
		}

		Wheel.NormalLoad = Force;

		// Push along the chassis up axis rather than the ground normal: it keeps
		// the car stable on cambered and broken surfaces.
		AddForceAtPosition(Up * Force, Wheel.WorldPosition);
	}
}

void UMWChassisComponent::ApplyDriveTorque(float DeltaTime)
{
	const FMWTransmissionSetup& TransSetup = Tuning->Transmission;
	const FMWEngineSetup& EngineSetup = Tuning->Engine;

	// Average driven wheel speed drives the engine through the gearing.
	float DrivenSpeedSum = 0.f;
	int32 DrivenCount = 0;
	for (const FMWWheelState& Wheel : Wheels)
	{
		if (Wheel.bIsDriven)
		{
			DrivenSpeedSum += Wheel.AngularVelocity;
			++DrivenCount;
		}
	}

	const float AverageDrivenSpeed = DrivenCount > 0 ? DrivenSpeedSum / DrivenCount : 0.f;

	const float ForwardSpeed = FVector::DotProduct(PredictedLinearVelocity, Body.Transform.GetUnitAxis(EAxis::X));
	const float RPMFraction = Engine.GetRPMFraction(EngineSetup);

	// Manual shift requests are edge triggered, so consume them on the first
	// substep rather than re-requesting on every substep of the frame.
	if (Input.bShiftUp)
	{
		Transmission.RequestShift(TransSetup, 1);
		Input.bShiftUp = false;
	}
	else if (Input.bShiftDown)
	{
		Transmission.RequestShift(TransSetup, -1);
		Input.bShiftDown = false;
	}

	Transmission.Update(TransSetup, DeltaTime, RPMFraction, ForwardSpeed, Input.Throttle, Input.Brake, bAutomaticTransmission);

	Engine.UpdateNitrous(EngineSetup, DeltaTime, Input.bNitrous);

	const float DrivetrainRPM = Transmission.GetEngineRPMFromWheelSpeed(TransSetup, AverageDrivenSpeed);
	Engine.Update(EngineSetup, DeltaTime, Input.Throttle, DrivetrainRPM, Transmission.ClutchEngagement, !Transmission.IsInNeutral());

	const float TotalWheelTorque = Transmission.GetWheelTorqueNm(TransSetup, Engine.OutputTorqueNm);

	// Split the torque front to rear, then left to right through the diff.
	float FrontAxleTorque = 0.f;
	float RearAxleTorque = 0.f;

	switch (TransSetup.DriveType)
	{
	case EMWDriveType::FrontWheelDrive:
		FrontAxleTorque = TotalWheelTorque;
		break;
	case EMWDriveType::RearWheelDrive:
		RearAxleTorque = TotalWheelTorque;
		break;
	case EMWDriveType::AllWheelDrive:
	default:
		FrontAxleTorque = TotalWheelTorque * TransSetup.FrontTorqueSplit;
		RearAxleTorque = TotalWheelTorque * (1.f - TransSetup.FrontTorqueSplit);
		break;
	}

	for (FMWWheelState& Wheel : Wheels)
	{
		Wheel.DriveTorque = 0.f;
	}

	auto DistributeAxle = [this, &TransSetup](int32 LeftIndex, int32 RightIndex, float AxleTorque)
	{
		if (!Wheels.IsValidIndex(LeftIndex) || !Wheels.IsValidIndex(RightIndex) || FMath::IsNearlyZero(AxleTorque))
		{
			return;
		}

		float LeftTorque = 0.f;
		float RightTorque = 0.f;
		Transmission.SplitAxleTorque(TransSetup, AxleTorque, Wheels[LeftIndex].AngularVelocity, Wheels[RightIndex].AngularVelocity, LeftTorque, RightTorque);

		Wheels[LeftIndex].DriveTorque = LeftTorque;
		Wheels[RightIndex].DriveTorque = RightTorque;
	};

	DistributeAxle(0, 1, FrontAxleTorque);
	DistributeAxle(2, 3, RearAxleTorque);

	// Nitrous adds a straight shove on top of the extra crank torque, so it still
	// feels like a boost when the tires are already at their limit.
	if (Engine.bNitrousActive)
	{
		const FVector Forward = Body.Transform.GetUnitAxis(EAxis::X);
		AddForceAtPosition(Forward * EngineSetup.NitrousThrustN, Body.CentreOfMass);
	}
}

void UMWChassisComponent::ApplyBrakeTorque(float DeltaTime)
{
	const FMWBrakeSetup& Setup = Tuning->Brakes;

	const float BrakeInput = FMath::Clamp(Input.Brake, 0.f, 1.f);
	const float HandbrakeInput = FMath::Clamp(Input.Handbrake, 0.f, 1.f);

	for (FMWWheelState& Wheel : Wheels)
	{
		const float Bias = Wheel.IsFront() ? Setup.FrontBrakeBias : (1.f - Setup.FrontBrakeBias);
		float Torque = Setup.MaxBrakeTorqueNm * BrakeInput * Bias * 0.5f;

		if (Wheel.bHandbrakeAffected)
		{
			Torque += Setup.HandbrakeTorqueNm * HandbrakeInput * 0.5f;
		}

		// ABS bleeds pressure once the tire passes its lockup slip threshold, so
		// the player keeps steering authority under heavy braking.
		if (Setup.bEnableABS && BrakeInput > 0.f && Wheel.bGrounded)
		{
			if (Wheel.SlipRatio < -Setup.ABSSlipThreshold)
			{
				const float Excess = FMath::Clamp((-Wheel.SlipRatio - Setup.ABSSlipThreshold) / Setup.ABSSlipThreshold, 0.f, 1.f);
				Torque *= FMath::Lerp(1.f, 0.25f, Excess);
			}
		}

		Wheel.BrakeTorque = Torque;
	}

	// Coasting drag, so releasing the throttle actually slows the car down at low
	// speed instead of rolling forever.
	const bool bCoasting = Input.Throttle < 0.05f && BrakeInput < 0.05f;
	if (bCoasting && IsGrounded())
	{
		const FVector Forward = Body.Transform.GetUnitAxis(EAxis::X);
		const float ForwardSpeed = FVector::DotProduct(PredictedLinearVelocity, Forward);
		if (FMath::Abs(ForwardSpeed) > 10.f)
		{
			AddForceAtPosition(-Forward * FMath::Sign(ForwardSpeed) * Setup.CoastBrakeN, Body.CentreOfMass);
		}
	}
}

void UMWChassisComponent::ApplyTireForces(float DeltaTime)
{
	const FMWTireSetup& TireSetup = Tuning->Tires;
	const FMWBrakeSetup& BrakeSetup = Tuning->Brakes;
	const FMWDriftSetup& DriftSetup = Tuning->Drift;

	// Run the drift state machine before the tires, so this substep's grip
	// multipliers reflect the current slide.
	const FVector LocalVelocity = Body.Transform.InverseTransformVectorNoScale(PredictedLinearVelocity);
	const FMWDriftOutput DriftOutput = DriftController.Update(
		DriftSetup, DeltaTime, LocalVelocity, Input.Steering, Input.Throttle, Input.Handbrake, IsGrounded());

	CountersteerAngle = DriftOutput.CountersteerAngle;

	const FVector BodyForward = Body.Transform.GetUnitAxis(EAxis::X);
	const FVector BodyUp = Body.Transform.GetUnitAxis(EAxis::Z);

	for (FMWWheelState& Wheel : Wheels)
	{
		if (!Wheel.bGrounded || Wheel.NormalLoad <= KINDA_SMALL_NUMBER)
		{
			// Airborne wheels still spin up under drive torque and slow under braking.
			MWTireModel::IntegrateWheelSpin(TireSetup, Wheel.AngularVelocity, Wheel.DriveTorque, Wheel.BrakeTorque, 0.f, DeltaTime);
			Wheel.LongitudinalForce = 0.f;
			Wheel.LateralForce = 0.f;
			Wheel.SlipMagnitude = 0.f;
			continue;
		}

		// Build the wheel's own frame: its heading rotated by the steer angle, and
		// its right vector, both flattened onto the contact plane.
		const FQuat SteerRotation(BodyUp, FMath::DegreesToRadians(Wheel.SteerAngle));
		const FVector WheelForward = SteerRotation.RotateVector(BodyForward);

		const FVector Normal = Wheel.ContactNormal;
		const FVector GroundForward = FVector::VectorPlaneProject(WheelForward, Normal).GetSafeNormal();
		const FVector GroundRight = FVector::CrossProduct(Normal, GroundForward).GetSafeNormal();

		if (GroundForward.IsNearlyZero() || GroundRight.IsNearlyZero())
		{
			continue;
		}

		const FVector ContactVelocity = GetPointVelocity(Wheel.ContactPoint);

		FMWTireContact Contact;
		Contact.ForwardSpeed = FVector::DotProduct(ContactVelocity, GroundForward);
		Contact.LateralSpeed = FVector::DotProduct(ContactVelocity, GroundRight);
		Contact.AngularVelocity = Wheel.AngularVelocity;
		Contact.NormalLoad = Wheel.NormalLoad;
		Contact.SurfaceFriction = Wheel.SurfaceFriction;
		Contact.PeakFriction = Wheel.IsFront() ? TireSetup.FrontPeakFriction : TireSetup.RearPeakFriction;

		// Grip modifiers stack: the drift assist trims grip to sustain a slide, and
		// the handbrake breaks the rear away outright.
		Contact.LateralGripScale = Wheel.IsFront() ? DriftOutput.FrontGripMultiplier : DriftOutput.RearGripMultiplier;

		if (Wheel.bHandbrakeAffected && Input.Handbrake > 0.05f)
		{
			const float HandbrakeGrip = FMath::Lerp(1.f, BrakeSetup.HandbrakeGripMultiplier, Input.Handbrake);
			Contact.LateralGripScale *= HandbrakeGrip;
		}

		const FMWTireForces Forces = MWTireModel::ComputeForces(TireSetup, Contact, NominalWheelLoad);

		Wheel.SlipRatio = Forces.SlipRatio;
		Wheel.SlipAngle = Forces.SlipAngle;
		Wheel.SlipMagnitude = Forces.SlipMagnitude;
		Wheel.LongitudinalForce = Forces.Longitudinal;
		Wheel.LateralForce = Forces.Lateral;

		MWTireModel::IntegrateWheelSpin(TireSetup, Wheel.AngularVelocity, Wheel.DriveTorque, Wheel.BrakeTorque, Forces.Longitudinal, DeltaTime);

		const FVector TotalForce = GroundForward * Forces.Longitudinal + GroundRight * Forces.Lateral;
		AddForceAtPosition(TotalForce, Wheel.ContactPoint);
	}

	// Drift assists act on the chassis, not the tires.
	if (IsGrounded())
	{
		if (!FMath::IsNearlyZero(DriftOutput.YawAssistTorque))
		{
			AddTorqueNm(BodyUp * DriftOutput.YawAssistTorque);
		}

		if (DriftOutput.ForwardThrust > 0.f)
		{
			AddForceAtPosition(BodyForward * DriftOutput.ForwardThrust, Body.CentreOfMass);
		}
	}
}

void UMWChassisComponent::ApplyAerodynamics(float DeltaTime)
{
	const FMWAeroSetup& Setup = Tuning->Aero;

	const float SpeedCms = PredictedLinearVelocity.Size();
	if (SpeedCms < 1.f)
	{
		return;
	}

	const float SpeedMs = SpeedCms * CmToM;
	const FVector Direction = PredictedLinearVelocity / SpeedCms;

	// Standard drag equation, with DragCoefficient standing in for Cd * frontal area.
	const float DragN = 0.5f * AirDensity * Setup.DragCoefficient * SpeedMs * SpeedMs;
	AddForceAtPosition(-Direction * DragN, Body.CentreOfMass);

	// A sharply rising penalty past the target top speed, which is far more stable
	// than clamping velocity outright.
	const float SpeedKph = SpeedCms * CmsToKph;
	if (SpeedKph > Setup.TopSpeedKph)
	{
		const float Excess = (SpeedKph - Setup.TopSpeedKph) / FMath::Max(Setup.TopSpeedKph, 1.f);
		AddForceAtPosition(-Direction * DragN * Excess * 12.f, Body.CentreOfMass);
	}

	// Downforce is quoted at 100 km/h and scales with the square of speed.
	const float SpeedRatio = SpeedKph / 100.f;
	const float SpeedSquared = SpeedRatio * SpeedRatio;
	const FVector Up = Body.Transform.GetUnitAxis(EAxis::Z);

	const float FrontDownforce = Setup.FrontDownforceAt100 * SpeedSquared;
	const float RearDownforce = Setup.RearDownforceAt100 * SpeedSquared;

	// Applied at the axles rather than the centre of mass so the aero balance
	// shifts the car's behaviour, not just its total grip.
	const FVector FrontPoint = Body.Transform.TransformPosition(
		FVector((WheelConfigs.IsValidIndex(0) ? WheelConfigs[0].RestPosition.X : 130.f), 0.f, 0.f));
	const FVector RearPoint = Body.Transform.TransformPosition(
		FVector((WheelConfigs.IsValidIndex(2) ? WheelConfigs[2].RestPosition.X : -130.f), 0.f, 0.f));

	AddForceAtPosition(-Up * FrontDownforce, FrontPoint);
	AddForceAtPosition(-Up * RearDownforce, RearPoint);
}

void UMWChassisComponent::ApplyStabilityForces(float DeltaTime)
{
	const FMWStabilitySetup& Setup = Tuning->Stability;

	if (!IsGrounded())
	{
		return;
	}

	const FVector Up = Body.Transform.GetUnitAxis(EAxis::Z);
	const float YawRate = FVector::DotProduct(PredictedAngularVelocity, Up);

	// Damp yaw when the car is tracking straight. Suppressing this during a drift
	// is what lets the back end swing while still keeping the car calm on a straight.
	const float DriftFactor = 1.f - DriftController.Info.Intensity;
	if (Setup.YawDamping > 0.f && DriftFactor > 0.f)
	{
		const float DampingTorque = -YawRate * Setup.YawDamping * Body.Mass * DriftFactor;
		AddTorqueNm(Up * DampingTorque);
	}

	// Feed part of the roll rate back as a righting moment, which stops an arcade
	// car tipping onto two wheels through fast direction changes.
	if (Setup.RollStabilisation > 0.f)
	{
		const FVector Forward = Body.Transform.GetUnitAxis(EAxis::X);
		const float RollRate = FVector::DotProduct(PredictedAngularVelocity, Forward);
		const float RollTorque = -RollRate * Setup.RollStabilisation * Body.Mass;
		AddTorqueNm(Forward * RollTorque);
	}
}

void UMWChassisComponent::ApplyAirControl(float DeltaTime)
{
	const FMWStabilitySetup& Setup = Tuning->Stability;

	if (IsGrounded())
	{
		return;
	}

	const FVector Up = Body.Transform.GetUnitAxis(EAxis::Z);
	const FVector Right = Body.Transform.GetUnitAxis(EAxis::Y);

	// Rotate the car back toward level. The cross product gives both the axis to
	// rotate about and, through its magnitude, how far from level it currently is.
	const FVector LevelAxis = FVector::CrossProduct(Up, FVector::UpVector);
	if (Setup.AirLevelingTorque > 0.f && !LevelAxis.IsNearlyZero())
	{
		AddTorqueNm(LevelAxis * Setup.AirLevelingTorque);
	}

	// Damp the spin so the car does not tumble endlessly off a big jump.
	if (Setup.AirAngularDamping > 0.f)
	{
		AddTorqueNm(-PredictedAngularVelocity * Setup.AirAngularDamping * Body.Mass * 0.01f);
	}

	// Player authority in the air: steering yaws, throttle and brake pitch.
	if (Setup.AirControlTorque > 0.f)
	{
		AddTorqueNm(Up * Input.Steering * Setup.AirControlTorque);

		const float PitchInput = Input.Throttle - Input.Brake;
		AddTorqueNm(Right * PitchInput * Setup.AirControlTorque * 0.6f);
	}

	// Extra downward pull keeps jumps punchy rather than floaty.
	if (Setup.AirGravityBoost > 0.f)
	{
		AddForceAtPosition(FVector(0.f, 0.f, -Setup.AirGravityBoost), Body.CentreOfMass);
	}
}

void UMWChassisComponent::ApplyAccumulatedVelocityChange(float DeltaTime, const FVector& InitialLinear, const FVector& InitialAngular)
{
	// Gravity was included in the prediction so the substeps behaved correctly,
	// but Chaos applies it itself, so remove it before handing over the delta.
	const float GravityZ = GetWorld() ? GetWorld()->GetGravityZ() : -980.f;
	const FVector GravityDelta = FVector(0.f, 0.f, GravityZ) * DeltaTime;

	const FVector LinearDelta = (PredictedLinearVelocity - InitialLinear) - GravityDelta;
	const FVector AngularDelta = PredictedAngularVelocity - InitialAngular;

	if (LinearDelta.ContainsNaN() || AngularDelta.ContainsNaN())
	{
		UE_LOG(LogTemp, Warning, TEXT("MWChassisComponent on %s produced a non-finite velocity change; skipping this frame."), *GetNameSafe(GetOwner()));
		return;
	}

	if (!LinearDelta.IsNearlyZero())
	{
		VehicleBody->AddImpulse(LinearDelta, NAME_None, /*bVelChange=*/true);
	}

	if (!AngularDelta.IsNearlyZero())
	{
		VehicleBody->AddAngularImpulseInRadians(AngularDelta, NAME_None, /*bVelChange=*/true);
	}
}

void UMWChassisComponent::UpdateWheelVisuals(float DeltaTime)
{
	for (FMWWheelState& Wheel : Wheels)
	{
		Wheel.RotationAngle = FMath::Fmod(
			Wheel.RotationAngle + FMath::RadiansToDegrees(Wheel.AngularVelocity) * DeltaTime,
			360.f);
	}
}

void UMWChassisComponent::BroadcastStateEvents()
{
	if (Transmission.CurrentGear != LastReportedGear)
	{
		OnGearChanged.Broadcast(LastReportedGear, Transmission.CurrentGear);
		LastReportedGear = Transmission.CurrentGear;
	}

	if (DriftController.Info.State != LastReportedDriftState)
	{
		OnDriftStateChanged.Broadcast(DriftController.Info.State);
		LastReportedDriftState = DriftController.Info.State;
	}

	const bool bAirborne = !IsGrounded();
	if (bWasAirborne && !bAirborne)
	{
		OnLanded.Broadcast(FMath::Abs(Body.LinearVelocity.Z));
	}
	bWasAirborne = bAirborne;
}

void UMWChassisComponent::AddForceAtPosition(const FVector& ForceNewtons, const FVector& WorldPosition)
{
	const FVector ForceUnreal = ForceNewtons * NewtonsToUnreal;
	SubstepForce += ForceUnreal;

	// A force applied off the centre of mass also produces a torque about it.
	const FVector Offset = WorldPosition - Body.CentreOfMass;
	SubstepTorque += FVector::CrossProduct(Offset, ForceUnreal);
}

void UMWChassisComponent::AddTorqueNm(const FVector& TorqueNm)
{
	SubstepTorque += TorqueNm * NmToUnreal;
}

FVector UMWChassisComponent::ComputeAngularAcceleration(const FVector& TorqueUnreal) const
{
	// The inertia tensor is diagonal in body space, so rotate in, scale, rotate out.
	const FQuat Rotation = Body.Transform.GetRotation();
	const FVector LocalTorque = Rotation.UnrotateVector(TorqueUnreal);
	const FVector LocalAcceleration = LocalTorque * Body.InverseInertiaLocal;
	return Rotation.RotateVector(LocalAcceleration);
}

FVector UMWChassisComponent::GetPointVelocity(const FVector& WorldPosition) const
{
	return PredictedLinearVelocity + FVector::CrossProduct(PredictedAngularVelocity, WorldPosition - Body.CentreOfMass);
}

// --- Queries -------------------------------------------------------------

float UMWChassisComponent::GetForwardSpeedKph() const
{
	if (!VehicleBody)
	{
		return 0.f;
	}

	const FVector Forward = VehicleBody->GetComponentTransform().GetUnitAxis(EAxis::X);
	return FVector::DotProduct(VehicleBody->GetPhysicsLinearVelocity(), Forward) * CmsToKph;
}

float UMWChassisComponent::GetForwardSpeedMph() const
{
	if (!VehicleBody)
	{
		return 0.f;
	}

	const FVector Forward = VehicleBody->GetComponentTransform().GetUnitAxis(EAxis::X);
	return FVector::DotProduct(VehicleBody->GetPhysicsLinearVelocity(), Forward) * CmsToMph;
}

float UMWChassisComponent::GetEngineRPMFraction() const
{
	return Tuning ? Engine.GetRPMFraction(Tuning->Engine) : 0.f;
}

FMWWheelState UMWChassisComponent::GetWheelState(EMWWheelPosition Position) const
{
	const int32 Index = static_cast<int32>(Position);
	return Wheels.IsValidIndex(Index) ? Wheels[Index] : FMWWheelState();
}

bool UMWChassisComponent::IsGrounded() const
{
	for (const FMWWheelState& Wheel : Wheels)
	{
		if (Wheel.bGrounded)
		{
			return true;
		}
	}
	return false;
}

float UMWChassisComponent::GetMaxSlipMagnitude() const
{
	float MaxSlip = 0.f;
	for (const FMWWheelState& Wheel : Wheels)
	{
		MaxSlip = FMath::Max(MaxSlip, Wheel.SlipMagnitude);
	}
	return MaxSlip;
}

void UMWChassisComponent::RequestGearShift(int32 Direction)
{
	if (Direction > 0)
	{
		Input.bShiftUp = true;
	}
	else if (Direction < 0)
	{
		Input.bShiftDown = true;
	}
}

// --- Control -------------------------------------------------------------

void UMWChassisComponent::ResetVehicleTo(const FTransform& Transform)
{
	if (!VehicleBody)
	{
		return;
	}

	VehicleBody->SetPhysicsLinearVelocity(FVector::ZeroVector);
	VehicleBody->SetPhysicsAngularVelocityInRadians(FVector::ZeroVector);
	VehicleBody->SetWorldTransform(Transform, false, nullptr, ETeleportType::TeleportPhysics);

	PredictedLinearVelocity = FVector::ZeroVector;
	PredictedAngularVelocity = FVector::ZeroVector;
	SubstepAccumulator = 0.f;

	if (Tuning)
	{
		Engine.Initialise(Tuning->Engine);
		Transmission.Initialise(Tuning->Transmission);
	}
	DriftController.Initialise();

	for (FMWWheelState& Wheel : Wheels)
	{
		Wheel.AngularVelocity = 0.f;
		Wheel.SlipRatio = 0.f;
		Wheel.SlipAngle = 0.f;
		Wheel.SlipMagnitude = 0.f;
	}

	CurrentSteerAngle = 0.f;
	CountersteerAngle = 0.f;
}

void UMWChassisComponent::ResetVehicleInPlace()
{
	if (!VehicleBody)
	{
		return;
	}

	const FTransform Current = VehicleBody->GetComponentTransform();

	// Keep the heading, discard pitch and roll, and lift clear of the ground.
	const FRotator Upright(0.f, Current.Rotator().Yaw, 0.f);
	const FVector Position = Current.GetLocation() + FVector(0.f, 0.f, 120.f);

	ResetVehicleTo(FTransform(Upright, Position));
}

void UMWChassisComponent::DrawDebugVisualisation() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (const FMWWheelState& Wheel : Wheels)
	{
		const FColor Colour = Wheel.bGrounded ? FColor::Green : FColor::Red;
		DrawDebugSphere(World, Wheel.WorldPosition, 8.f, 8, Colour, false, -1.f, 0, 1.f);

		if (!Wheel.bGrounded)
		{
			continue;
		}

		DrawDebugLine(World, Wheel.ContactPoint, Wheel.ContactPoint + Wheel.ContactNormal * 40.f, FColor::Cyan, false, -1.f, 0, 1.f);

		// Tire forces, scaled down so they fit on screen.
		const FVector Forward = Body.Transform.GetUnitAxis(EAxis::X);
		const FVector Right = Body.Transform.GetUnitAxis(EAxis::Y);
		constexpr float ForceScale = 0.01f;

		DrawDebugLine(World, Wheel.ContactPoint, Wheel.ContactPoint + Forward * Wheel.LongitudinalForce * ForceScale, FColor::Blue, false, -1.f, 0, 2.f);
		DrawDebugLine(World, Wheel.ContactPoint, Wheel.ContactPoint + Right * Wheel.LateralForce * ForceScale, FColor::Orange, false, -1.f, 0, 2.f);

		DrawDebugString(World, Wheel.WorldPosition + FVector(0.f, 0.f, 30.f),
			FString::Printf(TEXT("L %.0fN\nSR %.2f\nSA %.1f"), Wheel.NormalLoad, Wheel.SlipRatio, Wheel.SlipAngle),
			nullptr, FColor::White, 0.f, true, 0.8f);
	}

	DrawDebugString(World, Body.Transform.GetLocation() + FVector(0.f, 0.f, 160.f),
		FString::Printf(TEXT("%.0f km/h  Gear %d  %.0f RPM  Drift %.2f"),
			GetForwardSpeedKph(), Transmission.CurrentGear, Engine.CurrentRPM, DriftController.Info.Intensity),
		nullptr, FColor::Yellow, 0.f, true, 1.1f);
}

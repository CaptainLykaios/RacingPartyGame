// Original arcade vehicle physics for RacingPartyGame.

#include "MWVehiclePawn.h"

#include "MWChassisComponent.h"
#include "MWVehicleTuning.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"

using namespace MWVehicleMath;

AMWVehiclePawn::AMWVehiclePawn()
{
	PrimaryActorTick.bCanEverTick = true;

	// The collision body is the rigid body everything else hangs off. Keeping it
	// a simple shape separate from the visual mesh avoids needing a physics asset
	// and keeps collision response predictable.
	CollisionBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CollisionBody"));
	CollisionBody->SetSimulatePhysics(true);
	CollisionBody->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionBody->SetCollisionObjectType(ECC_Vehicle);
	CollisionBody->SetCollisionResponseToAllChannels(ECR_Block);
	CollisionBody->SetLinearDamping(0.f);
	CollisionBody->SetAngularDamping(0.f);
	CollisionBody->BodyInstance.bOverrideMass = true;
	CollisionBody->BodyInstance.SetMassOverride(1480.f);
	RootComponent = CollisionBody;

	VehicleMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VehicleMesh"));
	VehicleMesh->SetupAttachment(CollisionBody);
	VehicleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	VehicleMesh->SetGenerateOverlapEvents(false);

	// Wheels are visual only; the simulation places them from its own wheel state.
	static const TCHAR* WheelNames[] = { TEXT("Wheel_FL"), TEXT("Wheel_FR"), TEXT("Wheel_RL"), TEXT("Wheel_RR") };
	WheelMeshes.SetNum(UE_ARRAY_COUNT(WheelNames));
	for (int32 Index = 0; Index < WheelMeshes.Num(); ++Index)
	{
		WheelMeshes[Index] = CreateDefaultSubobject<UStaticMeshComponent>(WheelNames[Index]);
		WheelMeshes[Index]->SetupAttachment(CollisionBody);
		WheelMeshes[Index]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WheelMeshes[Index]->SetGenerateOverlapEvents(false);
	}

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(CollisionBody);
	SpringArm->TargetArmLength = 620.f;
	SpringArm->SocketOffset = FVector(0.f, 0.f, 180.f);
	SpringArm->bDoCollisionTest = true;
	SpringArm->bInheritPitch = false;
	SpringArm->bInheritRoll = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->bEnableCameraRotationLag = true;
	SpringArm->CameraLagSpeed = 12.f;
	SpringArm->CameraRotationLagSpeed = 8.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->FieldOfView = BaseFOV;

	Chassis = CreateDefaultSubobject<UMWChassisComponent>(TEXT("Chassis"));
}

void AMWVehiclePawn::BeginPlay()
{
	// Super::BeginPlay dispatches BeginPlay to owned components, and the chassis
	// disables itself if it has no body or tuning by then, so wire it up first.
	if (Chassis)
	{
		Chassis->VehicleBody = CollisionBody;

		if (VehicleTuning)
		{
			Chassis->Tuning = VehicleTuning;
		}
	}

	Super::BeginPlay();

	// Place the wheel meshes at the positions the simulation was configured with,
	// so the visual layout always matches the physical one.
	if (Chassis)
	{
		for (int32 Index = 0; Index < WheelMeshes.Num() && Index < Chassis->WheelConfigs.Num(); ++Index)
		{
			if (WheelMeshes[Index])
			{
				WheelMeshes[Index]->SetRelativeLocation(Chassis->WheelConfigs[Index].RestPosition);
			}
		}
	}

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (InputMappingContext)
			{
				Subsystem->AddMappingContext(InputMappingContext, InputMappingPriority);
			}
		}
	}
}

void AMWVehiclePawn::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	// Leaving the world in slow motion would outlive this pawn.
	StopSpeedbreaker();
	Super::EndPlay(EndPlayReason);
}

void AMWVehiclePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateSpeedbreaker(DeltaTime);
	UpdateWheelMeshes();
	UpdateCamera(DeltaTime);
}

void AMWVehiclePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTemp, Error, TEXT("AMWVehiclePawn expects Enhanced Input. Set the default input component class to EnhancedInputComponent."));
		return;
	}

	if (ThrottleAction)
	{
		EnhancedInput->BindAction(ThrottleAction, ETriggerEvent::Triggered, this, &AMWVehiclePawn::OnThrottle);
		EnhancedInput->BindAction(ThrottleAction, ETriggerEvent::Completed, this, &AMWVehiclePawn::OnThrottle);
	}

	if (BrakeAction)
	{
		EnhancedInput->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &AMWVehiclePawn::OnBrake);
		EnhancedInput->BindAction(BrakeAction, ETriggerEvent::Completed, this, &AMWVehiclePawn::OnBrake);
	}

	if (SteeringAction)
	{
		EnhancedInput->BindAction(SteeringAction, ETriggerEvent::Triggered, this, &AMWVehiclePawn::OnSteering);
		EnhancedInput->BindAction(SteeringAction, ETriggerEvent::Completed, this, &AMWVehiclePawn::OnSteering);
	}

	if (HandbrakeAction)
	{
		EnhancedInput->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &AMWVehiclePawn::OnHandbrakeStart);
		EnhancedInput->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &AMWVehiclePawn::OnHandbrakeStop);
	}

	if (NitrousAction)
	{
		EnhancedInput->BindAction(NitrousAction, ETriggerEvent::Started, this, &AMWVehiclePawn::OnNitrousStart);
		EnhancedInput->BindAction(NitrousAction, ETriggerEvent::Completed, this, &AMWVehiclePawn::OnNitrousStop);
	}

	if (SpeedbreakerAction)
	{
		EnhancedInput->BindAction(SpeedbreakerAction, ETriggerEvent::Started, this, &AMWVehiclePawn::OnSpeedbreakerStart);
		EnhancedInput->BindAction(SpeedbreakerAction, ETriggerEvent::Completed, this, &AMWVehiclePawn::OnSpeedbreakerStop);
	}

	if (ShiftUpAction)
	{
		EnhancedInput->BindAction(ShiftUpAction, ETriggerEvent::Started, this, &AMWVehiclePawn::OnShiftUp);
	}

	if (ShiftDownAction)
	{
		EnhancedInput->BindAction(ShiftDownAction, ETriggerEvent::Started, this, &AMWVehiclePawn::OnShiftDown);
	}

	if (LookAroundAction)
	{
		EnhancedInput->BindAction(LookAroundAction, ETriggerEvent::Triggered, this, &AMWVehiclePawn::OnLookAround);
	}

	if (ResetVehicleAction)
	{
		EnhancedInput->BindAction(ResetVehicleAction, ETriggerEvent::Started, this, &AMWVehiclePawn::OnResetVehicle);
	}
}

// --- Input handlers ------------------------------------------------------

void AMWVehiclePawn::OnThrottle(const FInputActionValue& Value)		{ DoThrottle(Value.Get<float>()); }
void AMWVehiclePawn::OnBrake(const FInputActionValue& Value)			{ DoBrake(Value.Get<float>()); }
void AMWVehiclePawn::OnSteering(const FInputActionValue& Value)		{ DoSteering(Value.Get<float>()); }
void AMWVehiclePawn::OnHandbrakeStart(const FInputActionValue&)		{ DoHandbrake(true); }
void AMWVehiclePawn::OnHandbrakeStop(const FInputActionValue&)		{ DoHandbrake(false); }
void AMWVehiclePawn::OnNitrousStart(const FInputActionValue&)		{ DoNitrous(true); }
void AMWVehiclePawn::OnNitrousStop(const FInputActionValue&)			{ DoNitrous(false); }
void AMWVehiclePawn::OnSpeedbreakerStart(const FInputActionValue&)	{ DoSpeedbreaker(true); }
void AMWVehiclePawn::OnSpeedbreakerStop(const FInputActionValue&)	{ DoSpeedbreaker(false); }
void AMWVehiclePawn::OnShiftUp(const FInputActionValue&)				{ DoShiftUp(); }
void AMWVehiclePawn::OnShiftDown(const FInputActionValue&)			{ DoShiftDown(); }
void AMWVehiclePawn::OnLookAround(const FInputActionValue& Value)	{ DoLookAround(Value.Get<float>()); }
void AMWVehiclePawn::OnResetVehicle(const FInputActionValue&)		{ DoResetVehicle(); }

void AMWVehiclePawn::DoThrottle(float Value)
{
	if (Chassis)
	{
		Chassis->SetThrottleInput(Value);
	}
}

void AMWVehiclePawn::DoBrake(float Value)
{
	if (Chassis)
	{
		Chassis->SetBrakeInput(Value);
	}
}

void AMWVehiclePawn::DoSteering(float Value)
{
	RawSteeringInput = FMath::Clamp(Value, -1.f, 1.f);

	if (Chassis)
	{
		// Speedbreaker sharpens the steering as well as slowing time, which is what
		// makes it useful for threading gaps rather than just looking dramatic.
		const float Sensitivity = bSpeedbreakerActive ? SpeedbreakerSteeringBoost : 1.f;
		Chassis->SetSteeringInput(FMath::Clamp(RawSteeringInput * Sensitivity, -1.f, 1.f));
	}
}

void AMWVehiclePawn::DoHandbrake(bool bPressed)
{
	if (Chassis)
	{
		Chassis->SetHandbrakeInput(bPressed ? 1.f : 0.f);
	}
}

void AMWVehiclePawn::DoNitrous(bool bPressed)
{
	if (Chassis)
	{
		Chassis->SetNitrousInput(bPressed);
	}
}

void AMWVehiclePawn::DoSpeedbreaker(bool bPressed)
{
	bSpeedbreakerRequested = bPressed;
}

void AMWVehiclePawn::DoShiftUp()
{
	if (Chassis)
	{
		Chassis->RequestGearShift(1);
	}
}

void AMWVehiclePawn::DoShiftDown()
{
	if (Chassis)
	{
		Chassis->RequestGearShift(-1);
	}
}

void AMWVehiclePawn::DoResetVehicle()
{
	if (Chassis)
	{
		Chassis->ResetVehicleInPlace();
	}
}

void AMWVehiclePawn::DoLookAround(float YawDelta)
{
	AddControllerYawInput(YawDelta);
}

// --- Speedbreaker --------------------------------------------------------

void AMWVehiclePawn::UpdateSpeedbreaker(float DeltaTime)
{
	// The meter has to run on unscaled time. DeltaTime arrives already multiplied
	// by both the world dilation and this pawn's own, so dividing them back out
	// stops speedbreaker lasting proportionally longer the more it slows time.
	const float TotalDilation = FMath::Max(
		UGameplayStatics::GetGlobalTimeDilation(this) * CustomTimeDilation,
		KINDA_SMALL_NUMBER);
	const float RealDeltaTime = DeltaTime / TotalDilation;

	const bool bCanUse = bSpeedbreakerRequested && SpeedbreakerCharge > 0.f;

	if (bCanUse)
	{
		SpeedbreakerCharge = FMath::Max(SpeedbreakerCharge - RealDeltaTime / FMath::Max(SpeedbreakerDuration, 0.1f), 0.f);

		if (!bSpeedbreakerActive)
		{
			bSpeedbreakerActive = true;
			UGameplayStatics::SetGlobalTimeDilation(this, SpeedbreakerTimeScale);

			// The player's car stays near real-time so it still feels responsive
			// while the world around it slows down.
			CustomTimeDilation = 1.f / FMath::Max(SpeedbreakerTimeScale, KINDA_SMALL_NUMBER);
		}
	}
	else
	{
		if (bSpeedbreakerActive)
		{
			StopSpeedbreaker();
		}

		SpeedbreakerCharge = FMath::Min(SpeedbreakerCharge + RealDeltaTime / FMath::Max(SpeedbreakerRechargeTime, 0.1f), 1.f);
	}

	// Re-apply the steering multiplier as the state changes.
	DoSteering(RawSteeringInput);
}

void AMWVehiclePawn::StopSpeedbreaker()
{
	if (!bSpeedbreakerActive)
	{
		return;
	}

	bSpeedbreakerActive = false;
	CustomTimeDilation = 1.f;

	if (GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
}

// --- Visuals -------------------------------------------------------------

void AMWVehiclePawn::UpdateWheelMeshes()
{
	if (!Chassis)
	{
		return;
	}

	const TArray<FMWWheelState>& WheelStates = Chassis->GetWheelStates();

	for (int32 Index = 0; Index < WheelMeshes.Num() && Index < WheelStates.Num(); ++Index)
	{
		UStaticMeshComponent* Mesh = WheelMeshes[Index];
		if (!Mesh)
		{
			continue;
		}

		const FMWWheelState& Wheel = WheelStates[Index];

		// Suspension travel: the wheel hangs below its mount by however much the
		// spring is extended.
		FVector LocalPosition = Wheel.LocalRestPosition;
		if (Chassis->Tuning)
		{
			const float Travel = Chassis->Tuning->Suspension.TravelLength;
			LocalPosition.Z -= Travel * (1.f - Wheel.Compression);
		}

		Mesh->SetRelativeLocation(LocalPosition);
		Mesh->SetRelativeRotation(FRotator(-Wheel.RotationAngle, Wheel.SteerAngle, 0.f));
	}
}

void AMWVehiclePawn::UpdateCamera(float DeltaTime)
{
	if (!Camera || !Chassis)
	{
		return;
	}

	const float SpeedKph = FMath::Abs(Chassis->GetForwardSpeedKph());
	const float SpeedAlpha = FMath::Clamp(SpeedKph / FMath::Max(FOVMaxSpeedKph, 1.f), 0.f, 1.f);

	// Nitrous pushes the FOV past its normal maximum for the tunnel-vision effect.
	float TargetFOV = FMath::Lerp(BaseFOV, MaxFOV, SpeedAlpha);
	if (Chassis->IsNitrousActive())
	{
		TargetFOV += 8.f;
	}

	Camera->FieldOfView = FMath::FInterpTo(Camera->FieldOfView, TargetFOV, DeltaTime, FOVInterpSpeed);
}

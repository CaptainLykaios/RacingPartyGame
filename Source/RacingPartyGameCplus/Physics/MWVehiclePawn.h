// Original arcade vehicle physics for RacingPartyGame.
// Player-controlled pawn wrapping the chassis simulation.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "MWVehicleTypes.h"
#include "MWVehiclePawn.generated.h"

class UMWChassisComponent;
class UMWVehicleTuning;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 *  Drivable arcade car.
 *
 *  Owns a simulating collision body, a visual mesh, four wheel meshes and the
 *  chassis simulation, and maps Enhanced Input onto the simulation's inputs.
 *  Every input also has a BlueprintCallable entry point so touch controls or AI
 *  can drive the same car without going through Enhanced Input.
 */
UCLASS()
class RACINGPARTYGAMECPLUS_API AMWVehiclePawn : public APawn
{
	GENERATED_BODY()

public:
	AMWVehiclePawn();

	// Begin AActor / APawn interface
	virtual void BeginPlay() override;
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	// End AActor / APawn interface

	UFUNCTION(BlueprintPure, Category = "Vehicle")
	UMWChassisComponent* GetChassis() const { return Chassis; }

	// --- Input entry points ----------------------------------------------

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoThrottle(float Value);

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoBrake(float Value);

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoSteering(float Value);

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoHandbrake(bool bPressed);

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoNitrous(bool bPressed);

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoSpeedbreaker(bool bPressed);

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoShiftUp();

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoShiftDown();

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoResetVehicle();

	UFUNCTION(BlueprintCallable, Category = "Vehicle|Input")
	void DoLookAround(float YawDelta);

	// --- Speedbreaker ----------------------------------------------------

	/** Remaining speedbreaker charge, 0..1, for the HUD meter. */
	UFUNCTION(BlueprintPure, Category = "Vehicle|Speedbreaker")
	float GetSpeedbreakerCharge() const { return SpeedbreakerCharge; }

	UFUNCTION(BlueprintPure, Category = "Vehicle|Speedbreaker")
	bool IsSpeedbreakerActive() const { return bSpeedbreakerActive; }

protected:
	/** Simulating collision body. This is the rigid body the physics runs on. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStaticMeshComponent> CollisionBody;

	/** Visual car body. Collision is disabled; the collision body does that job. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> VehicleMesh;

	/** Wheel meshes, in EMWWheelPosition order: FL, FR, RL, RR */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TArray<TObjectPtr<UStaticMeshComponent>> WheelMeshes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMWChassisComponent> Chassis;

	/** Tuning asset forwarded to the chassis on construction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TObjectPtr<UMWVehicleTuning> VehicleTuning;

	// --- Input assets ----------------------------------------------------

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputMappingContext> InputMappingContext;

	UPROPERTY(EditAnywhere, Category = "Input")
	int32 InputMappingPriority = 0;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> ThrottleAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> BrakeAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> SteeringAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> HandbrakeAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> NitrousAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> SpeedbreakerAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> ShiftUpAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> ShiftDownAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LookAroundAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> ResetVehicleAction;

	// --- Speedbreaker tuning ---------------------------------------------

	/** World time scale while speedbreaker is held */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Speedbreaker", meta = (ClampMin = "0.05", ClampMax = "1"))
	float SpeedbreakerTimeScale = 0.4f;

	/** Seconds of speedbreaker available from a full meter */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Speedbreaker", meta = (ClampMin = "0.1"))
	float SpeedbreakerDuration = 4.f;

	/** Seconds to refill an empty meter */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Speedbreaker", meta = (ClampMin = "0.1"))
	float SpeedbreakerRechargeTime = 18.f;

	/** Steering sensitivity multiplier while speedbreaker is active */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Speedbreaker", meta = (ClampMin = "1", ClampMax = "3"))
	float SpeedbreakerSteeringBoost = 1.35f;

	// --- Camera tuning ---------------------------------------------------

	/** Camera FOV at a standstill */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Camera", meta = (ClampMin = "40", ClampMax = "140"))
	float BaseFOV = 90.f;

	/** Camera FOV at and above FOVMaxSpeedKph */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Camera", meta = (ClampMin = "40", ClampMax = "170"))
	float MaxFOV = 110.f;

	UPROPERTY(EditAnywhere, Category = "Vehicle|Camera", meta = (ClampMin = "10"))
	float FOVMaxSpeedKph = 260.f;

	/** How quickly the FOV chases its target */
	UPROPERTY(EditAnywhere, Category = "Vehicle|Camera", meta = (ClampMin = "0.1"))
	float FOVInterpSpeed = 3.f;

private:
	/** Enhanced Input handlers */
	void OnThrottle(const FInputActionValue& Value);
	void OnBrake(const FInputActionValue& Value);
	void OnSteering(const FInputActionValue& Value);
	void OnHandbrakeStart(const FInputActionValue& Value);
	void OnHandbrakeStop(const FInputActionValue& Value);
	void OnNitrousStart(const FInputActionValue& Value);
	void OnNitrousStop(const FInputActionValue& Value);
	void OnSpeedbreakerStart(const FInputActionValue& Value);
	void OnSpeedbreakerStop(const FInputActionValue& Value);
	void OnShiftUp(const FInputActionValue& Value);
	void OnShiftDown(const FInputActionValue& Value);
	void OnLookAround(const FInputActionValue& Value);
	void OnResetVehicle(const FInputActionValue& Value);

	/** Drains, recharges and applies the speedbreaker time dilation. */
	void UpdateSpeedbreaker(float DeltaTime);

	/** Positions and rotates the wheel meshes from the simulation's wheel states. */
	void UpdateWheelMeshes();

	/** Widens the FOV with speed so fast feels fast. */
	void UpdateCamera(float DeltaTime);

	/** Restores normal world time. */
	void StopSpeedbreaker();

	float SpeedbreakerCharge = 1.f;
	bool bSpeedbreakerActive = false;
	bool bSpeedbreakerRequested = false;

	/** Steering value before the speedbreaker multiplier */
	float RawSteeringInput = 0.f;
};

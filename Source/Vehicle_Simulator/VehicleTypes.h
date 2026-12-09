#pragma once

#include "CoreMinimal.h"
#include "VehicleTypes.generated.h"

UENUM(BlueprintType)
enum class EVehicleRole : uint8
{
    None    UMETA(DisplayName = "None"),
    Driver  UMETA(DisplayName = "Driver"),
    Gunner  UMETA(DisplayName = "Gunner")
};

USTRUCT(BlueprintType)
struct FVehicleInput
{
    GENERATED_BODY()

    // -1 = full reverse, 1 = full forward
    UPROPERTY(BlueprintReadWrite, Category = "Input")
    float Throttle = 0.f;

    // -1 = left, 1 = right
    UPROPERTY(BlueprintReadWrite, Category = "Input")
    float Steering = 0.f;

    UPROPERTY(BlueprintReadWrite, Category = "Input")
    bool bBrake = false;

    // Input from the network or the AI is not trusted, keep the axes in -1..1
    static FVehicleInput Clamped(const FVehicleInput& In)
    {
        FVehicleInput Out = In;
        Out.Throttle = FMath::Clamp(In.Throttle, -1.f, 1.f);
        Out.Steering = FMath::Clamp(In.Steering, -1.f, 1.f);
        return Out;
    }
};

// All forces are in Unreal units (kg * cm/s^2), distances in cm.
USTRUCT(BlueprintType)
struct FVehiclePhysicsConfig
{
    GENERATED_BODY()

    FVehiclePhysicsConfig()
    {
        // Four points per track. They are ray start points in actor space,
        // inside the collision box so they never start below the ground.
        SuspensionPoints = {
            FVector( 300.f,  180.f, -30.f),
            FVector( 100.f,  180.f, -30.f),
            FVector(-100.f,  180.f, -30.f),
            FVector(-300.f,  180.f, -30.f),
            FVector( 300.f, -180.f, -30.f),
            FVector( 100.f, -180.f, -30.f),
            FVector(-100.f, -180.f, -30.f),
            FVector(-300.f, -180.f, -30.f)
        };
    }

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
    float MassKg = 15000.f;

    // A low center of mass keeps the tank from rolling over in turns
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
    FVector CenterOfMassOffset = FVector(0.f, 0.f, -40.f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
    float LinearDamping = 0.05f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
    float AngularDamping = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension")
    TArray<FVector> SuspensionPoints;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension")
    float SuspensionRestLength = 60.f;

    // Spring force per cm of compression, per point.
    // With 8 points and 15 t the springs sit about 20 cm compressed.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension")
    float SuspensionStiffness = 90000.f;

    // Around half of critical damping, soaks up bumps without wobbling
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension")
    float SuspensionDamping = 13000.f;

    // Engine torque turned into force at the tracks. It drops linearly to zero at max speed.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
    float MaxTractionForce = 8000000.f;

    // cm/s, 1500 is about 54 km/h
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
    float MaxForwardSpeed = 1500.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
    float MaxReverseSpeed = 500.f;

    // Slows the tank down when there is no throttle input
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
    float EngineBrakeForce = 1500000.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brakes")
    float BrakeForce = 9000000.f;

    // deg/s at full steering input
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering")
    float MaxYawRate = 40.f;

    // How fast the yaw rate follows the steering input
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering")
    float SteeringResponse = 3.f;

    // How quickly sideways sliding is cancelled (1/s). Scaled by ground friction.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grip")
    float LateralGrip = 8.f;
};

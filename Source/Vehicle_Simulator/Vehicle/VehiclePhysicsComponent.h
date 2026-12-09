#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "../VehicleTypes.h"
#include "VehiclePhysicsComponent.generated.h"

/**
 * Simple tracked vehicle physics on top of a simulated root body.
 * Raycast suspension holds the hull up, the tracks push it forward and
 * keep it from sliding sideways. Runs on every machine with the same input,
 * the server result is what gets replicated.
 */
UCLASS(ClassGroup=(Vehicle), meta=(BlueprintSpawnableComponent))
class VEHICLE_SIMULATOR_API UVehiclePhysicsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UVehiclePhysicsComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

    void SetInput(const FVehicleInput& NewInput) { CurrentInput = NewInput; }

    // Speed along the hull forward axis in cm/s
    UFUNCTION(BlueprintPure, Category = "Vehicle|Physics")
    float GetForwardSpeed() const { return ForwardSpeed; }

    UFUNCTION(BlueprintPure, Category = "Vehicle|Physics")
    bool IsGrounded() const { return GroundedPoints > 0; }

protected:
    virtual void BeginPlay() override;

private:
    void UpdateSuspension();
    void ApplyDrive(float DeltaTime);
    void ApplyLateralGrip();
    void ApplySteering(float DeltaTime);

    float GetGroundContactRatio() const;

    // Ground friction times how much of the track touches the ground, 0..1
    float GetGripScale() const;

    UPROPERTY(EditAnywhere, Category = "Physics")
    FVehiclePhysicsConfig Config;

    UPROPERTY(EditAnywhere, Category = "Physics|Debug")
    bool bDrawDebug = false;

    UPROPERTY()
    TObjectPtr<UPrimitiveComponent> Body;

    FVehicleInput CurrentInput;

    int32 GroundedPoints = 0;
    float GroundFriction = 1.f;
    float ForwardSpeed = 0.f;
};

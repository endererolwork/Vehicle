#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TurretComponent.generated.h"

class USceneComponent;

/**
 * Turns the turret (yaw) and the barrel (pitch) with limited speed.
 * The server owns the rotation, clients only smooth the replicated value.
 */
UCLASS(ClassGroup=(Vehicle), meta=(BlueprintSpawnableComponent))
class VEHICLE_SIMULATOR_API UTurretComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTurretComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    void Initialize(USceneComponent* InTurretPivot, USceneComponent* InBarrelPivot);

    // Server only. Yaw is relative to the hull, pitch is barrel elevation.
    void SetTargetRotation(const FRotator& NewTarget);

    // Server only. Used by the AI, works from the current barrel direction
    // so it doesn't care how the meshes are oriented.
    void AimAtLocation(const FVector& WorldLocation);

    UFUNCTION(BlueprintPure, Category = "Turret")
    FRotator GetTurretRotation() const { return TurretRotation; }

    float ClampPitch(float Pitch) const;

private:
    void ApplyToPivots();

    UPROPERTY(Replicated)
    FRotator TurretRotation = FRotator::ZeroRotator;

    // Where the turret is trying to go (server)
    FRotator TargetRotation = FRotator::ZeroRotator;

    // What the pivots show. Same as TurretRotation on the server,
    // interpolated on clients.
    FRotator VisualRotation = FRotator::ZeroRotator;

    // deg/s
    UPROPERTY(EditDefaultsOnly, Category = "Turret")
    float TraverseSpeed = 40.f;

    // deg/s
    UPROPERTY(EditDefaultsOnly, Category = "Turret")
    float ElevationSpeed = 20.f;

    UPROPERTY(EditDefaultsOnly, Category = "Turret")
    float BarrelPitchMin = -8.f;

    UPROPERTY(EditDefaultsOnly, Category = "Turret")
    float BarrelPitchMax = 20.f;

    UPROPERTY(EditDefaultsOnly, Category = "Turret")
    float ClientSmoothingSpeed = 15.f;

    UPROPERTY()
    TObjectPtr<USceneComponent> TurretPivot;

    UPROPERTY()
    TObjectPtr<USceneComponent> BarrelPivot;
};

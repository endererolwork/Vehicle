#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyVehicleAIController.generated.h"

class AArmoredVehicle;

/**
 * Very simple tank AI, server only.
 * Patrol: drives around a few points near where it spawned.
 * Attack: when a player tank is close and visible, stops, aims with
 * drop compensation and fires when the gun is on target.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AEnemyVehicleAIController : public AAIController
{
    GENERATED_BODY()

public:
    AEnemyVehicleAIController();

    virtual void Tick(float DeltaTime) override;

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

private:
    void BuildPatrolRoute();
    void UpdatePatrol();
    void UpdateAttack(AArmoredVehicle* Target);

    // Where to point the gun so the shell drops onto the target
    FVector GetAimPoint(const FVector& TargetLocation, float Distance) const;
    float GetAimError(const FVector& AimPoint) const;

    AArmoredVehicle* FindTarget() const;
    bool HasLineOfSight(const AArmoredVehicle* Target) const;

    void DriveTowards(const FVector& Destination, float MaxThrottle);
    void StopVehicle();

    UPROPERTY(EditAnywhere, Category = "AI|Patrol")
    float PatrolRadius = 3000.f;

    UPROPERTY(EditAnywhere, Category = "AI|Patrol")
    int32 PatrolPointCount = 4;

    UPROPERTY(EditAnywhere, Category = "AI|Patrol")
    float PatrolThrottle = 0.6f;

    UPROPERTY(EditAnywhere, Category = "AI|Patrol")
    float AcceptanceRadius = 500.f;

    UPROPERTY(EditAnywhere, Category = "AI|Attack")
    float DetectionRange = 7000.f;

    // Closer than this the tank stops and only shoots
    UPROPERTY(EditAnywhere, Category = "AI|Attack")
    float EngageDistance = 3500.f;

    // Gun must be within this many degrees of the aim point to fire
    UPROPERTY(EditAnywhere, Category = "AI|Attack")
    float AimTolerance = 2.f;

    // Aim a bit above the target pivot so we hit the hull, not the ground
    UPROPERTY(EditAnywhere, Category = "AI|Attack")
    float AimHeightOffset = 80.f;

    UPROPERTY(EditAnywhere, Category = "AI|Attack")
    float TargetSearchInterval = 0.5f;

    // Random time between AI shots (the reload still applies), gives the player time to move or hide
    UPROPERTY(EditAnywhere, Category = "AI|Attack")
    FVector2D ShotDelayRange = FVector2D(4.f, 7.f);

    float NextShotTime = 0.f;

    UPROPERTY()
    TObjectPtr<AArmoredVehicle> ControlledVehicle;

    UPROPERTY()
    TObjectPtr<AArmoredVehicle> CurrentTarget;

    TArray<FVector> PatrolPoints;
    int32 PatrolIndex = 0;
    float TimeSinceTargetSearch = 0.f;
};

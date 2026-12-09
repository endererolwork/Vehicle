#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GunnerPawn.generated.h"

class AArmoredVehicle;

/**
 * Gunner seat of a vehicle. Has no mesh or camera of its own: it looks
 * through the vehicle cameras and sends aim / fire requests to the server.
 * Needed because a player can only own the pawn it possesses, and only the
 * owner can call server RPCs on it.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AGunnerPawn : public APawn
{
    GENERATED_BODY()

public:
    AGunnerPawn();

    virtual void Tick(float DeltaTime) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void CalcCamera(float DeltaTime, struct FMinimalViewInfo& OutResult) override;
    virtual void NotifyControllerChanged() override;

    void SetVehicle(AArmoredVehicle* InVehicle) { Vehicle = InVehicle; }

    UFUNCTION(BlueprintPure, Category = "Gunner")
    AArmoredVehicle* GetVehicle() const { return Vehicle; }

    // Local input. X = yaw, Y = pitch, already scaled by delta time.
    void AddAimInput(const FVector2D& Input);
    void RequestFire();

private:
    UFUNCTION(Server, Unreliable)
    void Server_SetAimRotation(FRotator NewAim);

    UFUNCTION(Server, Reliable)
    void Server_Fire();

    UPROPERTY(Replicated)
    TObjectPtr<AArmoredVehicle> Vehicle;

    // deg/s at full input
    UPROPERTY(EditDefaultsOnly, Category = "Gunner")
    float AimSpeed = 60.f;

    // How far the aim can run ahead of the turret. Without this the turret
    // keeps turning for a while after the mouse stops.
    UPROPERTY(EditDefaultsOnly, Category = "Gunner")
    float MaxAimLead = 15.f;

    FRotator AimRotation = FRotator::ZeroRotator;
    bool bAimInitialized = false;
};

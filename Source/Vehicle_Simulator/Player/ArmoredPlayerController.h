#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "../VehicleTypes.h"
#include "ArmoredPlayerController.generated.h"

class AArmoredVehicle;
class AGunnerPawn;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * Turns Enhanced Input into vehicle commands. The role is not stored
 * separately, it comes from the pawn we possess:
 * AArmoredVehicle = driver, AGunnerPawn = gunner, anything else = none.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AArmoredPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Role")
    EVehicleRole GetCurrentRole() const;

    // Vehicle = driver, gunner seat = gunner, anything else = none
    static EVehicleRole GetRoleForPawn(const APawn* Pawn);

    // The vehicle we are in, as driver or gunner
    UFUNCTION(BlueprintPure, Category = "Role")
    AArmoredVehicle* GetCurrentVehicle() const;

    const FString& GetStatusMessage() const { return StatusMessage; }
    float GetStatusMessageTime() const { return StatusMessageTime; }

    UFUNCTION(Client, Reliable)
    void Client_ShowStatus(const FString& Message);

    virtual void SetPawn(APawn* InPawn) override;
    virtual void PawnLeavingGame() override;

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Contexts")
    TObjectPtr<UInputMappingContext> IMC_Driver;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Contexts")
    TObjectPtr<UInputMappingContext> IMC_Gunner;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Contexts")
    TObjectPtr<UInputMappingContext> IMC_Common;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Driver")
    TObjectPtr<UInputAction> IA_Throttle;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Driver")
    TObjectPtr<UInputAction> IA_Steering;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Driver")
    TObjectPtr<UInputAction> IA_Brake;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Gunner")
    TObjectPtr<UInputAction> IA_RotateTurret;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Gunner")
    TObjectPtr<UInputAction> IA_Fire;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Common")
    TObjectPtr<UInputAction> IA_SwitchRole;

    UPROPERTY(EditDefaultsOnly, Category = "Input|Actions|Common")
    TObjectPtr<UInputAction> IA_SwitchCamera;

private:
    UFUNCTION(Server, Reliable)
    void Server_RequestRoleSwitch();

    void OnRoleChanged();
    void ApplyInputMappingContext();

    AArmoredVehicle* GetDrivenVehicle() const;
    AGunnerPawn* GetGunnerSeat() const;
    void SendDriveInput();

    // Driver
    void OnThrottle(const FInputActionValue& Value);
    void OnThrottleReleased(const FInputActionValue& Value);
    void OnSteering(const FInputActionValue& Value);
    void OnSteeringReleased(const FInputActionValue& Value);
    void OnBrake(const FInputActionValue& Value);
    void OnBrakeReleased(const FInputActionValue& Value);

    // Gunner
    void OnRotateTurret(const FInputActionValue& Value);
    void OnFire(const FInputActionValue& Value);

    // Both roles and spectators
    void OnSwitchRole(const FInputActionValue& Value);
    void OnSwitchCamera(const FInputActionValue& Value);

    FVehicleInput DriveInput;

    FString StatusMessage;
    float StatusMessageTime = -100.f;
};

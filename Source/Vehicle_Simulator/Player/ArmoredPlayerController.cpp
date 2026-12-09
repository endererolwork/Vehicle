#include "ArmoredPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputActionValue.h"

#include "../Game/ArmoredGameMode.h"
#include "../Vehicle/ArmoredVehicle.h"
#include "../Vehicle/GunnerPawn.h"

EVehicleRole AArmoredPlayerController::GetRoleForPawn(const APawn* Pawn)
{
    if (Pawn && Pawn->IsA<AArmoredVehicle>())
    {
        return EVehicleRole::Driver;
    }
    if (Pawn && Pawn->IsA<AGunnerPawn>())
    {
        return EVehicleRole::Gunner;
    }
    return EVehicleRole::None;
}

EVehicleRole AArmoredPlayerController::GetCurrentRole() const
{
    return GetRoleForPawn(GetPawn());
}

AArmoredVehicle* AArmoredPlayerController::GetCurrentVehicle() const
{
    if (AArmoredVehicle* Vehicle = GetDrivenVehicle())
    {
        return Vehicle;
    }
    if (const AGunnerPawn* Seat = GetGunnerSeat())
    {
        return Seat->GetVehicle();
    }
    return nullptr;
}

AArmoredVehicle* AArmoredPlayerController::GetDrivenVehicle() const
{
    return Cast<AArmoredVehicle>(GetPawn());
}

AGunnerPawn* AArmoredPlayerController::GetGunnerSeat() const
{
    return Cast<AGunnerPawn>(GetPawn());
}

void AArmoredPlayerController::BeginPlay()
{
    Super::BeginPlay();

    if (IsLocalController())
    {
        ApplyInputMappingContext();
    }
}

void AArmoredPlayerController::SetPawn(APawn* InPawn)
{
    Super::SetPawn(InPawn);

    // Runs on the server on possess and on the client when the pawn replicates,
    // so this is the one place both sides learn about the new role.
    OnRoleChanged();
}

void AArmoredPlayerController::OnRoleChanged()
{
    DriveInput = FVehicleInput();

    if (!IsLocalController())
    {
        return;
    }

    ApplyInputMappingContext();

    // Driver starts in third person. The gunner seat switches to the sight by itself.
    if (AArmoredVehicle* Vehicle = GetDrivenVehicle())
    {
        Vehicle->SetSightCameraActive(false);
    }
}

void AArmoredPlayerController::PawnLeavingGame()
{
    // Seats belong to the vehicle, the default would destroy the pawn.
    UnPossess();
}

void AArmoredPlayerController::ApplyInputMappingContext()
{
    UEnhancedInputLocalPlayerSubsystem* Subsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (!Subsystem)
    {
        return;
    }

    Subsystem->ClearAllMappings();

    if (IMC_Common)
    {
        Subsystem->AddMappingContext(IMC_Common, 0);
    }

    switch (GetCurrentRole())
    {
    case EVehicleRole::Driver:
        if (IMC_Driver)
        {
            Subsystem->AddMappingContext(IMC_Driver, 1);
        }
        break;

    case EVehicleRole::Gunner:
        if (IMC_Gunner)
        {
            Subsystem->AddMappingContext(IMC_Gunner, 1);
        }
        break;

    default:
        break;
    }
}

void AArmoredPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();

    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Input)
    {
        return;
    }

    if (IA_Throttle)
    {
        Input->BindAction(IA_Throttle, ETriggerEvent::Triggered, this, &AArmoredPlayerController::OnThrottle);
        Input->BindAction(IA_Throttle, ETriggerEvent::Completed, this, &AArmoredPlayerController::OnThrottleReleased);
    }
    if (IA_Steering)
    {
        Input->BindAction(IA_Steering, ETriggerEvent::Triggered, this, &AArmoredPlayerController::OnSteering);
        Input->BindAction(IA_Steering, ETriggerEvent::Completed, this, &AArmoredPlayerController::OnSteeringReleased);
    }
    if (IA_Brake)
    {
        Input->BindAction(IA_Brake, ETriggerEvent::Triggered, this, &AArmoredPlayerController::OnBrake);
        Input->BindAction(IA_Brake, ETriggerEvent::Completed, this, &AArmoredPlayerController::OnBrakeReleased);
    }
    if (IA_RotateTurret)
    {
        Input->BindAction(IA_RotateTurret, ETriggerEvent::Triggered, this, &AArmoredPlayerController::OnRotateTurret);
    }
    if (IA_Fire)
    {
        Input->BindAction(IA_Fire, ETriggerEvent::Started, this, &AArmoredPlayerController::OnFire);
    }
    if (IA_SwitchRole)
    {
        Input->BindAction(IA_SwitchRole, ETriggerEvent::Started, this, &AArmoredPlayerController::OnSwitchRole);
    }
    if (IA_SwitchCamera)
    {
        Input->BindAction(IA_SwitchCamera, ETriggerEvent::Started, this, &AArmoredPlayerController::OnSwitchCamera);
    }
}

void AArmoredPlayerController::SendDriveInput()
{
    if (AArmoredVehicle* Vehicle = GetDrivenVehicle())
    {
        Vehicle->SetDriveInput(DriveInput);
    }
}

void AArmoredPlayerController::OnThrottle(const FInputActionValue& Value)
{
    DriveInput.Throttle = Value.Get<float>();
    SendDriveInput();
}

void AArmoredPlayerController::OnThrottleReleased(const FInputActionValue& Value)
{
    DriveInput.Throttle = 0.f;
    SendDriveInput();
}

void AArmoredPlayerController::OnSteering(const FInputActionValue& Value)
{
    DriveInput.Steering = Value.Get<float>();
    SendDriveInput();
}

void AArmoredPlayerController::OnSteeringReleased(const FInputActionValue& Value)
{
    DriveInput.Steering = 0.f;
    SendDriveInput();
}

void AArmoredPlayerController::OnBrake(const FInputActionValue& Value)
{
    DriveInput.bBrake = Value.Get<bool>();
    SendDriveInput();
}

void AArmoredPlayerController::OnBrakeReleased(const FInputActionValue& Value)
{
    DriveInput.bBrake = false;
    SendDriveInput();
}

void AArmoredPlayerController::OnRotateTurret(const FInputActionValue& Value)
{
    if (AGunnerPawn* Seat = GetGunnerSeat())
    {
        // Frame time is applied in IMC_Gunner on the stick only, mouse movement
        // is already per frame and must not be scaled again
        Seat->AddAimInput(Value.Get<FVector2D>());
    }
}

void AArmoredPlayerController::OnFire(const FInputActionValue& Value)
{
    if (AGunnerPawn* Seat = GetGunnerSeat())
    {
        Seat->RequestFire();
    }
}

void AArmoredPlayerController::OnSwitchRole(const FInputActionValue& Value)
{
    Server_RequestRoleSwitch();
}

void AArmoredPlayerController::Server_RequestRoleSwitch_Implementation()
{
    if (AArmoredGameMode* GameMode = GetWorld()->GetAuthGameMode<AArmoredGameMode>())
    {
        GameMode->HandleRoleSwitchRequest(this);
    }
}

void AArmoredPlayerController::OnSwitchCamera(const FInputActionValue& Value)
{
    if (AArmoredVehicle* Vehicle = GetCurrentVehicle())
    {
        Vehicle->ToggleCamera();
    }
}

void AArmoredPlayerController::Client_ShowStatus_Implementation(const FString& Message)
{
    StatusMessage = Message;
    StatusMessageTime = GetWorld()->GetTimeSeconds();
}

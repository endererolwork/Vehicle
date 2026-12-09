#include "GunnerPawn.h"

#include "Camera/CameraTypes.h"
#include "Components/SceneComponent.h"
#include "Net/UnrealNetwork.h"

#include "ArmoredVehicle.h"
#include "TurretComponent.h"

AGunnerPawn::AGunnerPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    // Position doesn't matter on clients, the camera comes from the vehicle
    SetReplicatingMovement(false);
    bAlwaysRelevant = true;
    AutoPossessAI = EAutoPossessAI::Disabled;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AGunnerPawn::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AGunnerPawn, Vehicle);
}

void AGunnerPawn::CalcCamera(float DeltaTime, FMinimalViewInfo& OutResult)
{
    if (Vehicle)
    {
        Vehicle->CalcCamera(DeltaTime, OutResult);
        return;
    }

    Super::CalcCamera(DeltaTime, OutResult);
}

void AGunnerPawn::NotifyControllerChanged()
{
    Super::NotifyControllerChanged();

    // New player in the seat, take the aim from the turret again
    bAimInitialized = false;
}

void AGunnerPawn::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!IsLocallyControlled() || !Vehicle || !Vehicle->GetTurret())
    {
        return;
    }

    UTurretComponent* Turret = Vehicle->GetTurret();

    if (!bAimInitialized)
    {
        AimRotation = Turret->GetTurretRotation();
        Vehicle->SetSightCameraActive(true);
        bAimInitialized = true;
    }

    // Unreliable, so send it every frame instead of only on change.
    // On a listen server host this just runs locally.
    Server_SetAimRotation(AimRotation);
}

void AGunnerPawn::AddAimInput(const FVector2D& Input)
{
    if (!Vehicle || !Vehicle->GetTurret() || !bAimInitialized)
    {
        return;
    }

    const UTurretComponent* Turret = Vehicle->GetTurret();
    const float TurretYaw = Turret->GetTurretRotation().Yaw;

    const float NewYaw = AimRotation.Yaw + Input.X * AimSpeed;
    const float Lead = FMath::Clamp(FMath::FindDeltaAngleDegrees(TurretYaw, NewYaw), -MaxAimLead, MaxAimLead);

    AimRotation.Yaw = FRotator::NormalizeAxis(TurretYaw + Lead);
    AimRotation.Pitch = Turret->ClampPitch(AimRotation.Pitch + Input.Y * AimSpeed);
}

void AGunnerPawn::RequestFire()
{
    Server_Fire();
}

void AGunnerPawn::Server_SetAimRotation_Implementation(FRotator NewAim)
{
    if (Vehicle && Vehicle->GetTurret())
    {
        Vehicle->GetTurret()->SetTargetRotation(NewAim);
    }
}

void AGunnerPawn::Server_Fire_Implementation()
{
    if (Vehicle)
    {
        Vehicle->FireWeapon();
    }
}

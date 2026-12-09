#include "TurretComponent.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UTurretComponent::UTurretComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    SetIsReplicatedByDefault(true);
}

void UTurretComponent::GetLifetimeReplicatedProps(
    TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UTurretComponent, TurretRotation);
}

void UTurretComponent::Initialize(USceneComponent* InTurretPivot, USceneComponent* InBarrelPivot)
{
    TurretPivot = InTurretPivot;
    BarrelPivot = InBarrelPivot;
}

void UTurretComponent::SetTargetRotation(const FRotator& NewTarget)
{
    TargetRotation.Yaw = FRotator::NormalizeAxis(NewTarget.Yaw);
    TargetRotation.Pitch = ClampPitch(NewTarget.Pitch);
}

void UTurretComponent::AimAtLocation(const FVector& WorldLocation)
{
    if (!BarrelPivot)
    {
        return;
    }

    const FRotator CurrentAim = BarrelPivot->GetForwardVector().Rotation();
    const FRotator WantedAim = (WorldLocation - BarrelPivot->GetComponentLocation()).Rotation();

    FRotator NewTarget = TurretRotation;
    NewTarget.Yaw += FMath::FindDeltaAngleDegrees(CurrentAim.Yaw, WantedAim.Yaw);
    NewTarget.Pitch += FMath::FindDeltaAngleDegrees(CurrentAim.Pitch, WantedAim.Pitch);
    SetTargetRotation(NewTarget);
}

float UTurretComponent::ClampPitch(float Pitch) const
{
    return FMath::Clamp(Pitch, BarrelPitchMin, BarrelPitchMax);
}

void UTurretComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (GetOwner()->HasAuthority())
    {
        // Real turrets have a max traverse speed, so don't snap to the target
        TurretRotation.Yaw = FMath::FixedTurn(TurretRotation.Yaw, TargetRotation.Yaw, TraverseSpeed * DeltaTime);
        TurretRotation.Pitch = FMath::FixedTurn(TurretRotation.Pitch, TargetRotation.Pitch, ElevationSpeed * DeltaTime);
        VisualRotation = TurretRotation;
    }
    else
    {
        // Replicated rotation arrives at network rate, smooth it out
        VisualRotation = FMath::RInterpTo(VisualRotation, TurretRotation, DeltaTime, ClientSmoothingSpeed);
    }

    ApplyToPivots();
}

void UTurretComponent::ApplyToPivots()
{
    if (TurretPivot)
    {
        TurretPivot->SetRelativeRotation(FRotator(0.f, VisualRotation.Yaw, 0.f));
    }
    if (BarrelPivot)
    {
        BarrelPivot->SetRelativeRotation(FRotator(VisualRotation.Pitch, 0.f, 0.f));
    }
}

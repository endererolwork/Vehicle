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

void UTurretComponent::Initialize(USceneComponent* InTurretMesh, USceneComponent* InBarrelMesh)
{
    TurretMesh = InTurretMesh;
    BarrelMesh = InBarrelMesh;
}

void UTurretComponent::SetTargetRotation(const FRotator& NewTarget)
{
    TargetRotation.Yaw = FRotator::NormalizeAxis(NewTarget.Yaw);
    TargetRotation.Pitch = ClampPitch(NewTarget.Pitch);
}

void UTurretComponent::AimAtLocation(const FVector& WorldLocation)
{
    if (!BarrelMesh)
    {
        return;
    }

    const FRotator CurrentAim = BarrelMesh->GetForwardVector().Rotation();
    const FRotator WantedAim = (WorldLocation - BarrelMesh->GetComponentLocation()).Rotation();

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

    ApplyToMeshes();
}

void UTurretComponent::ApplyToMeshes()
{
    if (TurretMesh)
    {
        TurretMesh->SetRelativeRotation(FRotator(0.f, VisualRotation.Yaw, 0.f));
    }
    if (BarrelMesh)
    {
        BarrelMesh->SetRelativeRotation(FRotator(VisualRotation.Pitch, 0.f, 0.f));
    }
}

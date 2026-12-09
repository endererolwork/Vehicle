#include "VehiclePhysicsComponent.h"

#include "Components/PrimitiveComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "../Vehicle_Simulator.h"

UVehiclePhysicsComponent::UVehiclePhysicsComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    // Forces have to be added before the physics step of the same frame
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UVehiclePhysicsComponent::BeginPlay()
{
    Super::BeginPlay();

    Body = Cast<UPrimitiveComponent>(GetOwner()->GetRootComponent());
    if (!Body || !Body->IsSimulatingPhysics())
    {
        UE_LOG(LogVehicleSim, Error, TEXT("%s: root component must be a primitive that simulates physics"),
            *GetOwner()->GetName());
        Body = nullptr;
        return;
    }

    Body->SetMassOverrideInKg(NAME_None, Config.MassKg, true);
    Body->SetCenterOfMass(Config.CenterOfMassOffset);
    Body->SetLinearDamping(Config.LinearDamping);
    Body->SetAngularDamping(Config.AngularDamping);
}

void UVehiclePhysicsComponent::TickComponent(float DeltaTime,
    ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!Body || DeltaTime <= 0.f)
    {
        return;
    }

    ForwardSpeed = FVector::DotProduct(Body->GetPhysicsLinearVelocity(), Body->GetForwardVector());

    UpdateSuspension();

    // Tracks can only push when they touch the ground
    if (GroundedPoints > 0)
    {
        ApplyDrive(DeltaTime);
        ApplyLateralGrip();
        ApplySteering(DeltaTime);
    }
}

void UVehiclePhysicsComponent::UpdateSuspension()
{
    GroundedPoints = 0;
    float FrictionSum = 0.f;

    const FTransform BodyTransform = Body->GetComponentTransform();
    const FVector Up = Body->GetUpVector();

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(VehicleSuspension), false, GetOwner());
    QueryParams.bReturnPhysicalMaterial = true;

    for (const FVector& LocalPoint : Config.SuspensionPoints)
    {
        const FVector Start = BodyTransform.TransformPosition(LocalPoint);
        const FVector End = Start - Up * Config.SuspensionRestLength;

        FHitResult Hit;
        if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams))
        {
            if (bDrawDebug)
            {
                DrawDebugLine(GetWorld(), Start, End, FColor::Red);
            }
            continue;
        }

        // Spring pushes up by how much it is compressed, damper resists the
        // speed of compression so the hull does not keep bouncing.
        const float Compression = Config.SuspensionRestLength - Hit.Distance;
        const FVector PointVelocity = Body->GetPhysicsLinearVelocityAtPoint(Start);
        const float CompressionSpeed = -FVector::DotProduct(PointVelocity, Up);

        float SpringForce = Compression * Config.SuspensionStiffness
            + CompressionSpeed * Config.SuspensionDamping;
        SpringForce = FMath::Max(SpringForce, 0.f); // a spring can't pull the hull down

        Body->AddForceAtLocation(Up * SpringForce, Start);

        ++GroundedPoints;
        FrictionSum += Hit.PhysMaterial.IsValid() ? Hit.PhysMaterial->Friction : 0.7f;

        if (bDrawDebug)
        {
            DrawDebugLine(GetWorld(), Start, Hit.ImpactPoint, FColor::Green);
        }
    }

    GroundFriction = GroundedPoints > 0 ? FrictionSum / GroundedPoints : 0.f;
}

float UVehiclePhysicsComponent::GetGroundContactRatio() const
{
    const int32 PointCount = Config.SuspensionPoints.Num();
    return PointCount > 0 ? static_cast<float>(GroundedPoints) / PointCount : 0.f;
}

float UVehiclePhysicsComponent::GetGripScale() const
{
    return FMath::Clamp(GroundFriction, 0.1f, 1.f) * GetGroundContactRatio();
}

void UVehiclePhysicsComponent::ApplyDrive(float DeltaTime)
{
    const FVector Forward = Body->GetForwardVector();
    const float Mass = Body->GetMass();

    // Grip depends on the surface (physical material friction) and on how
    // much of the track is on the ground.
    const float Traction = GetGripScale();

    const bool bHasThrottle = !FMath::IsNearlyZero(CurrentInput.Throttle);

    if (bHasThrottle && !CurrentInput.bBrake)
    {
        const float SpeedLimit = CurrentInput.Throttle > 0.f ? Config.MaxForwardSpeed : Config.MaxReverseSpeed;
        const bool bPushingAgainstMotion = ForwardSpeed * CurrentInput.Throttle < 0.f;

        // Less torque the closer we get to the speed limit. Full force when
        // the driver is pushing against the current direction.
        float TorqueScale = 1.f;
        if (!bPushingAgainstMotion)
        {
            TorqueScale = 1.f - FMath::Clamp(FMath::Abs(ForwardSpeed) / SpeedLimit, 0.f, 1.f);
        }

        const float DriveForce = CurrentInput.Throttle * Config.MaxTractionForce * TorqueScale * Traction;
        Body->AddForce(Forward * DriveForce);
        return;
    }

    // Braking or rolling without throttle
    const float ResistForce = CurrentInput.bBrake ? Config.BrakeForce : Config.EngineBrakeForce;

    // Never apply more than what is needed to stop this frame, otherwise
    // the tank would start rolling backwards.
    const float ForceToStop = FMath::Abs(ForwardSpeed) * Mass / DeltaTime;
    const float AppliedForce = FMath::Min(ResistForce * Traction, ForceToStop);

    Body->AddForce(-Forward * FMath::Sign(ForwardSpeed) * AppliedForce);
}

void UVehiclePhysicsComponent::ApplyLateralGrip()
{
    // Tracks don't slide sideways much. Remove part of the sideways velocity
    // every frame, less on slippery ground.
    const FVector Right = Body->GetRightVector();
    const float SideSpeed = FVector::DotProduct(Body->GetPhysicsLinearVelocity(), Right);
    const float Grip = Config.LateralGrip * GetGripScale();

    Body->AddForce(-Right * SideSpeed * Grip * Body->GetMass());
}

void UVehiclePhysicsComponent::ApplySteering(float DeltaTime)
{
    // Tanks turn by running the tracks at different speeds. Here we just
    // drive the yaw rate towards the target and keep pitch/roll from physics.
    const FVector Up = Body->GetUpVector();
    FVector AngularVelocity = Body->GetPhysicsAngularVelocityInDegrees();

    const float CurrentYawRate = FVector::DotProduct(AngularVelocity, Up);
    const float TargetYawRate = CurrentInput.Steering * Config.MaxYawRate;
    const float Response = Config.SteeringResponse * GetGroundContactRatio();
    const float NewYawRate = FMath::FInterpTo(CurrentYawRate, TargetYawRate, DeltaTime, Response);

    AngularVelocity += Up * (NewYawRate - CurrentYawRate);
    Body->SetPhysicsAngularVelocityInDegrees(AngularVelocity);
}

#include "EnemyVehicleAIController.h"

#include "EngineUtils.h"

#include "../Vehicle/ArmoredVehicle.h"
#include "../Vehicle/TurretComponent.h"
#include "../Weapon/WeaponComponent.h"

AEnemyVehicleAIController::AEnemyVehicleAIController()
{
    PrimaryActorTick.bCanEverTick = true;
}

void AEnemyVehicleAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    ControlledVehicle = Cast<AArmoredVehicle>(InPawn);
    if (ControlledVehicle)
    {
        BuildPatrolRoute();
    }
}

void AEnemyVehicleAIController::OnUnPossess()
{
    Super::OnUnPossess();

    ControlledVehicle = nullptr;
    CurrentTarget = nullptr;
}

void AEnemyVehicleAIController::BuildPatrolRoute()
{
    PatrolPoints.Reset();
    PatrolIndex = 0;

    // Points on a circle around the spawn location
    const FVector Center = ControlledVehicle->GetActorLocation();
    for (int32 Index = 0; Index < PatrolPointCount; ++Index)
    {
        const float AngleRad = FMath::DegreesToRadians(360.f / PatrolPointCount * Index);
        PatrolPoints.Add(Center + FVector(FMath::Cos(AngleRad), FMath::Sin(AngleRad), 0.f) * PatrolRadius);
    }
}

void AEnemyVehicleAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // A wrecked vehicle ignores input anyway, just wait for the respawn
    if (!ControlledVehicle || !ControlledVehicle->IsAlive())
    {
        return;
    }

    // Searching every frame is not needed
    TimeSinceTargetSearch += DeltaTime;
    if (TimeSinceTargetSearch >= TargetSearchInterval)
    {
        TimeSinceTargetSearch = 0.f;
        CurrentTarget = FindTarget();
    }

    if (CurrentTarget && CurrentTarget->IsAlive())
    {
        UpdateAttack(CurrentTarget);
    }
    else
    {
        UpdatePatrol();
    }
}

AArmoredVehicle* AEnemyVehicleAIController::FindTarget() const
{
    AArmoredVehicle* BestTarget = nullptr;
    float BestDistanceSq = FMath::Square(DetectionRange);

    for (TActorIterator<AArmoredVehicle> It(GetWorld()); It; ++It)
    {
        AArmoredVehicle* Other = *It;
        if (Other == ControlledVehicle || !Other->IsAlive())
        {
            continue;
        }

        // Don't shoot at other AI tanks
        if (Cast<AAIController>(Other->GetController()))
        {
            continue;
        }

        const float DistanceSq = FVector::DistSquared(Other->GetActorLocation(), ControlledVehicle->GetActorLocation());
        if (DistanceSq < BestDistanceSq && HasLineOfSight(Other))
        {
            BestDistanceSq = DistanceSq;
            BestTarget = Other;
        }
    }

    return BestTarget;
}

bool AEnemyVehicleAIController::HasLineOfSight(const AArmoredVehicle* Target) const
{
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(EnemyLineOfSight), false, ControlledVehicle);

    const FVector Start = ControlledVehicle->GetMuzzleLocation();
    const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, AimHeightOffset);

    FHitResult Hit;
    const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams);
    return !bBlocked || Hit.GetActor() == Target;
}

void AEnemyVehicleAIController::UpdatePatrol()
{
    if (PatrolPoints.Num() == 0)
    {
        StopVehicle();
        return;
    }

    const FVector Destination = PatrolPoints[PatrolIndex];
    if (FVector::Dist2D(ControlledVehicle->GetActorLocation(), Destination) < AcceptanceRadius)
    {
        PatrolIndex = (PatrolIndex + 1) % PatrolPoints.Num();
        return;
    }

    DriveTowards(Destination, PatrolThrottle);
}

void AEnemyVehicleAIController::UpdateAttack(AArmoredVehicle* Target)
{
    const FVector TargetLocation = Target->GetActorLocation();
    const float Distance = FVector::Dist(ControlledVehicle->GetActorLocation(), TargetLocation);

    if (Distance > EngageDistance)
    {
        DriveTowards(TargetLocation, 1.f);
    }
    else
    {
        StopVehicle();
    }

    const FVector AimPoint = GetAimPoint(TargetLocation, Distance);
    if (UTurretComponent* Turret = ControlledVehicle->GetTurret())
    {
        Turret->AimAtLocation(AimPoint);
    }

    const float AimError = GetAimError(AimPoint);

    const float Now = GetWorld()->GetTimeSeconds();
    if (AimError <= AimTolerance && Now >= NextShotTime)
    {
        // Reload is checked inside, so only start the wait after a real shot
        if (ControlledVehicle->FireWeapon())
        {
            NextShotTime = Now + FMath::FRandRange(ShotDelayRange.X, ShotDelayRange.Y);
        }
    }
}

FVector AEnemyVehicleAIController::GetAimPoint(const FVector& TargetLocation, float Distance) const
{
    FVector AimPoint = TargetLocation + FVector(0.f, 0.f, AimHeightOffset);

    // Shell drops 0.5 * g * t^2 on the way, aim that much higher
    const UWeaponComponent* Weapon = ControlledVehicle->GetWeapon();
    const float ShellSpeed = Weapon ? Weapon->GetProjectileSpeed() : 0.f;
    if (ShellSpeed > 0.f)
    {
        const float FlightTime = Distance / ShellSpeed;
        AimPoint.Z += 0.5f * FMath::Abs(GetWorld()->GetGravityZ()) * FlightTime * FlightTime;
    }
    return AimPoint;
}

float AEnemyVehicleAIController::GetAimError(const FVector& AimPoint) const
{
    // Angle in degrees between where the barrel points and where it should point
    const FVector WantedDirection = (AimPoint - ControlledVehicle->GetMuzzleLocation()).GetSafeNormal();
    const float Dot = FVector::DotProduct(WantedDirection, ControlledVehicle->GetMuzzleDirection());
    return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f)));
}

void AEnemyVehicleAIController::DriveTowards(const FVector& Destination, float MaxThrottle)
{
    // Angle to the destination in the vehicle's local space, positive = to the right
    const FVector LocalDirection = ControlledVehicle->GetActorTransform()
        .InverseTransformVectorNoScale(Destination - ControlledVehicle->GetActorLocation());
    const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(LocalDirection.Y, LocalDirection.X));

    FVehicleInput Input;
    Input.Steering = FMath::Clamp(AngleDeg / 30.f, -1.f, 1.f);
    // Turn in place first if the target is behind us
    Input.Throttle = FMath::Abs(AngleDeg) < 60.f ? MaxThrottle : 0.f;

    ControlledVehicle->SetDriveInput(Input);
}

void AEnemyVehicleAIController::StopVehicle()
{
    FVehicleInput Input;
    Input.bBrake = true;
    ControlledVehicle->SetDriveInput(Input);
}

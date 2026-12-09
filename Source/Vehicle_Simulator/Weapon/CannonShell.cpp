#include "CannonShell.h"

#include "../Vehicle_Simulator.h"

ACannonShell::ACannonShell()
{
    Damage = 40.f;
}

void ACannonShell::HandleImpact(const FHitResult& Hit)
{
    // Shell flies nose first (rotation follows velocity), so forward is the flight direction
    const float CosAngle = FVector::DotProduct(-GetActorForwardVector(), Hit.ImpactNormal);
    const float ImpactAngle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(CosAngle, -1.f, 1.f)));

    if (ImpactAngle > RicochetAngle)
    {
        UE_LOG(LogVehicleSim, Verbose, TEXT("Ricochet on %s (%.0f deg)"), *GetNameSafe(Hit.GetActor()), ImpactAngle);
        return;
    }

    const float AngleScale = FMath::GetMappedRangeValueClamped(
        FVector2f(0.f, RicochetAngle), FVector2f(1.f, MinAngleDamageScale), ImpactAngle);

    ApplyDamageTo(Hit, Damage * AngleScale);
}

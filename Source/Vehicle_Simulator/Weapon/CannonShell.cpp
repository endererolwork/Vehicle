#include "CannonShell.h"

#include "GameFramework/Pawn.h"

#include "../Vehicle_Simulator.h"

ACannonShell::ACannonShell()
{
    Damage = 40.f;
}

float ACannonShell::GetImpactAngle(const FVector& FlightDirection, const FVector& SurfaceNormal)
{
    // 0 = straight into the surface, 90 = grazing along it
    const float CosAngle = FVector::DotProduct(-FlightDirection.GetSafeNormal(), SurfaceNormal.GetSafeNormal());
    return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(CosAngle, -1.f, 1.f)));
}

float ACannonShell::GetAngleDamageScale(float ImpactAngle, float RicochetAngle, float MinScale)
{
    if (ImpactAngle > RicochetAngle)
    {
        return 0.f;
    }

    return FMath::GetMappedRangeValueClamped(
        FVector2f(0.f, RicochetAngle), FVector2f(1.f, MinScale), ImpactAngle);
}

float ACannonShell::GetDamageScale(const FHitResult& Hit) const
{
    // Shell flies nose first (rotation follows velocity), so forward is the flight direction
    const float ImpactAngle = GetImpactAngle(GetActorForwardVector(), Hit.ImpactNormal);
    return GetAngleDamageScale(ImpactAngle, RicochetAngle, MinAngleDamageScale);
}

void ACannonShell::HandleImpact(const FHitResult& Hit)
{
    const float DamageScale = GetDamageScale(Hit);
    if (DamageScale <= 0.f)
    {
        UE_LOG(LogVehicleSim, Verbose, TEXT("Ricochet on %s"), *GetNameSafe(Hit.GetActor()));
        return;
    }

    ApplyDamageTo(Hit, Damage * DamageScale);
}

const FImpactCosmetics& ACannonShell::GetImpactCosmetics(const FHitResult& Hit) const
{
    // Only armor makes the shell bounce, a shallow hit on dirt still digs in
    if (Cast<APawn>(Hit.GetActor()) && GetDamageScale(Hit) <= 0.f)
    {
        return Ricochet;
    }

    return Super::GetImpactCosmetics(Hit);
}

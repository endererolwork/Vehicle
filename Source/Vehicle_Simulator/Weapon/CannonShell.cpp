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

void ACannonShell::HandleImpact(const FHitResult& Hit)
{
    // Shell flies nose first (rotation follows velocity), so forward is the flight direction
    const float ImpactAngle = GetImpactAngle(GetActorForwardVector(), Hit.ImpactNormal);
    const float AngleScale = GetAngleDamageScale(ImpactAngle, RicochetAngle, MinAngleDamageScale);

    if (AngleScale <= 0.f)
    {
        UE_LOG(LogVehicleSim, Verbose, TEXT("Ricochet on %s (%.0f deg)"), *GetNameSafe(Hit.GetActor()), ImpactAngle);
        return;
    }

    ApplyDamageTo(Hit, Damage * AngleScale);
}

bool ACannonShell::IsRicochet(const FHitResult& Hit) const
{
    const float ImpactAngle = GetImpactAngle(GetActorForwardVector(), Hit.ImpactNormal);
    return GetAngleDamageScale(ImpactAngle, RicochetAngle, MinAngleDamageScale) <= 0.f;
}

UNiagaraSystem* ACannonShell::GetImpactEffect(const FHitResult& Hit) const
{
    // Only armor makes the shell bounce, a shallow hit on dirt still digs in
    if (RicochetEffect && Cast<APawn>(Hit.GetActor()) && IsRicochet(Hit))
    {
        return RicochetEffect;
    }

    return Super::GetImpactEffect(Hit);
}

USoundBase* ACannonShell::GetImpactSound(const FHitResult& Hit) const
{
    if (RicochetSound && Cast<APawn>(Hit.GetActor()) && IsRicochet(Hit))
    {
        return RicochetSound;
    }

    return Super::GetImpactSound(Hit);
}

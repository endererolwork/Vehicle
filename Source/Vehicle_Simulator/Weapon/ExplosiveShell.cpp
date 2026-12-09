#include "ExplosiveShell.h"

#include "GameFramework/DamageType.h"
#include "Kismet/GameplayStatics.h"

AExplosiveShell::AExplosiveShell()
{
    Damage = 30.f;
}

void AExplosiveShell::HandleImpact(const FHitResult& Hit)
{
    TArray<AActor*> IgnoredActors;
    if (GetOwner())
    {
        IgnoredActors.Add(GetOwner());
    }

    UGameplayStatics::ApplyRadialDamageWithFalloff(this, Damage, MinDamage, Hit.ImpactPoint,
        InnerRadius, OuterRadius, 1.f, UDamageType::StaticClass(), IgnoredActors,
        this, GetInstigatorController());
}

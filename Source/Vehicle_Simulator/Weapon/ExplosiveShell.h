#pragma once

#include "CoreMinimal.h"
#include "Projectile.h"
#include "ExplosiveShell.generated.h"

/**
 * High explosive shell, damages everything around the impact point.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AExplosiveShell : public AProjectile
{
    GENERATED_BODY()

public:
    AExplosiveShell();

protected:
    virtual void HandleImpact(const FHitResult& Hit) override;

    UPROPERTY(EditDefaultsOnly, Category = "Explosive")
    float InnerRadius = 150.f;

    UPROPERTY(EditDefaultsOnly, Category = "Explosive")
    float OuterRadius = 500.f;

    UPROPERTY(EditDefaultsOnly, Category = "Explosive")
    float MinDamage = 5.f;
};

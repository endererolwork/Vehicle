#pragma once

#include "CoreMinimal.h"
#include "Projectile.h"
#include "CannonShell.generated.h"

/**
 * Armor piercing shell. Damage depends on the impact angle,
 * very shallow hits bounce off without damage.
 */
UCLASS()
class VEHICLE_SIMULATOR_API ACannonShell : public AProjectile
{
    GENERATED_BODY()

public:
    ACannonShell();

protected:
    virtual void HandleImpact(const FHitResult& Hit) override;

    // Angle from the surface normal (0 = straight on) above which the shell ricochets
    UPROPERTY(EditDefaultsOnly, Category = "CannonShell")
    float RicochetAngle = 70.f;

    // Damage multiplier right before the ricochet angle
    UPROPERTY(EditDefaultsOnly, Category = "CannonShell")
    float MinAngleDamageScale = 0.4f;
};

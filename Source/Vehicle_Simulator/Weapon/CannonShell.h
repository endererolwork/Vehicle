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

    // Angle between the flight path and the surface normal, in degrees
    static float GetImpactAngle(const FVector& FlightDirection, const FVector& SurfaceNormal);

    // 1 for a head-on hit, MinScale just before the ricochet angle, 0 above it
    static float GetAngleDamageScale(float ImpactAngle, float RicochetAngle, float MinScale);

protected:
    virtual void HandleImpact(const FHitResult& Hit) override;
    virtual const FImpactCosmetics& GetImpactCosmetics(const FHitResult& Hit) const override;

    // 1 for a head-on hit, 0 for a ricochet
    float GetDamageScale(const FHitResult& Hit) const;

    // Angle from the surface normal (0 = straight on) above which the shell ricochets
    UPROPERTY(EditDefaultsOnly, Category = "CannonShell")
    float RicochetAngle = 70.f;

    // Damage multiplier right before the ricochet angle
    UPROPERTY(EditDefaultsOnly, Category = "CannonShell")
    float MinAngleDamageScale = 0.4f;

    // A few sparks and a whine instead of the full hit when the shell bounces off armor
    UPROPERTY(EditDefaultsOnly, Category = "CannonShell|Cosmetics")
    FImpactCosmetics Ricochet;
};

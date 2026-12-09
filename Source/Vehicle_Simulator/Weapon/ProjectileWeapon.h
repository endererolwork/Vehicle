#pragma once

#include "CoreMinimal.h"
#include "VehicleWeapon.h"
#include "ProjectileWeapon.generated.h"

class AProjectile;

UCLASS(Abstract)
class VEHICLE_SIMULATOR_API UProjectileWeapon : public UVehicleWeapon
{
    GENERATED_BODY()

public:
    virtual void Fire(AActor* OwnerActor, const FVector& MuzzleLocation, const FVector& Direction) override;
    virtual float GetProjectileSpeed() const override { return MuzzleVelocity; }

protected:
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    TSubclassOf<AProjectile> ProjectileClass;

    // cm/s
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    float MuzzleVelocity = 22000.f;
};

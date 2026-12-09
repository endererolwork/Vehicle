#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "VehicleWeapon.generated.h"

/**
 * Base class for anything the vehicle can shoot with. Only lives on the
 * server, the WeaponComponent owns it and handles reload timing.
 * New weapons only need to override Fire().
 */
UCLASS(Abstract, Blueprintable)
class VEHICLE_SIMULATOR_API UVehicleWeapon : public UObject
{
    GENERATED_BODY()

public:
    virtual void Fire(AActor* OwnerActor, const FVector& MuzzleLocation, const FVector& Direction)
        PURE_VIRTUAL(UVehicleWeapon::Fire, );

    float GetReloadTime() const { return ReloadTime; }

    // 0 for hitscan weapons. The AI uses it to compensate for bullet drop.
    virtual float GetProjectileSpeed() const { return 0.f; }

protected:
    UPROPERTY(EditDefaultsOnly, Category = "Weapon")
    float ReloadTime = 1.f;
};

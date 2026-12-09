#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "WeaponComponent.generated.h"

class UVehicleWeapon;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnWeaponFired, FVector, MuzzleLocation, FVector, Direction);

/**
 * Holds the active weapon and the reload timer. Firing is server only,
 * the reload state is replicated so the HUD can show it.
 */
UCLASS(ClassGroup=(Weapon), meta=(BlueprintSpawnableComponent))
class VEHICLE_SIMULATOR_API UWeaponComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UWeaponComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Server only. Returns false while reloading.
    bool TryFire(const FVector& MuzzleLocation, const FVector& Direction);

    // 0 right after firing, 1 when ready
    UFUNCTION(BlueprintPure, Category = "Weapon")
    float GetReloadProgress() const;

    float GetProjectileSpeed() const;

    // Fired on every machine, hook muzzle flash / sound here in blueprint
    UPROPERTY(BlueprintAssignable, Category = "Weapon")
    FOnWeaponFired OnWeaponFired;

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, Category = "Weapon")
    TSubclassOf<UVehicleWeapon> DefaultWeaponClass;

private:
    UFUNCTION(NetMulticast, Unreliable)
    void Multicast_OnFired(FVector_NetQuantize MuzzleLocation, FVector_NetQuantizeNormal Direction);

    float GetServerTime() const;

    UPROPERTY()
    TObjectPtr<UVehicleWeapon> ActiveWeapon;

    UPROPERTY(Replicated)
    float NextFireTime = 0.f;

    UPROPERTY(Replicated)
    float ReloadTime = 0.f;
};

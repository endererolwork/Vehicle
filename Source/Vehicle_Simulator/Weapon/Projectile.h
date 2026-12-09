#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Projectile.generated.h"

class UNiagaraSystem;
class USoundBase;
class UProjectileMovementComponent;
class USphereComponent;

// What a hit looks and sounds like. Either one can be left empty.
USTRUCT()
struct FImpactCosmetics
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Impact")
    TObjectPtr<UNiagaraSystem> Effect;

    UPROPERTY(EditAnywhere, Category = "Impact")
    TObjectPtr<USoundBase> Sound;
};

/**
 * Ballistic shell. Spawned on the server, clients run the same flight
 * locally from the replicated spawn transform and launch speed.
 * Only the server deals damage.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AProjectile : public AActor
{
    GENERATED_BODY()

public:
    AProjectile();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Call before FinishSpawning
    void SetLaunchSpeed(float Speed);

protected:
    virtual void BeginPlay() override;

    // Server only. Default: point damage to whatever was hit.
    virtual void HandleImpact(const FHitResult& Hit);

    void ApplyDamageTo(const FHitResult& Hit, float Amount);

    // Every machine. Which effect and sound to play for this hit.
    virtual const FImpactCosmetics& GetImpactCosmetics(const FHitResult& Hit) const;

    UPROPERTY(VisibleAnywhere, Category = "Projectile")
    TObjectPtr<USphereComponent> CollisionSphere;

    UPROPERTY(VisibleAnywhere, Category = "Projectile")
    TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

    UPROPERTY(EditDefaultsOnly, Category = "Projectile")
    float Damage = 50.f;

    // Shell hits the ground or a prop
    UPROPERTY(EditDefaultsOnly, Category = "Projectile|Cosmetics")
    FImpactCosmetics GroundImpact;

    // Shell hits a pawn, usually a tank
    UPROPERTY(EditDefaultsOnly, Category = "Projectile|Cosmetics")
    FImpactCosmetics VehicleImpact;

private:
    UFUNCTION()
    void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

    void PlayImpactCosmetics(const FHitResult& Hit);

    // Stop and hide the shell after a hit. It is destroyed a bit later so
    // clients still get to see their own copy hit something.
    void StopAfterImpact();

    bool bImpacted = false;

    UPROPERTY(Replicated)
    float LaunchSpeed = 22000.f;
};

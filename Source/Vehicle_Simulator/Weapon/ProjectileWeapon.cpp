#include "ProjectileWeapon.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Projectile.h"

void UProjectileWeapon::Fire(AActor* OwnerActor, const FVector& MuzzleLocation, const FVector& Direction)
{
    UWorld* World = OwnerActor ? OwnerActor->GetWorld() : nullptr;
    if (!World || !ProjectileClass)
    {
        return;
    }

    const FTransform SpawnTransform(Direction.Rotation(), MuzzleLocation);

    // Deferred so the speed is set before the movement component initializes
    AProjectile* Projectile = World->SpawnActorDeferred<AProjectile>(
        ProjectileClass,
        SpawnTransform,
        OwnerActor,
        Cast<APawn>(OwnerActor),
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

    if (Projectile)
    {
        Projectile->SetLaunchSpeed(MuzzleVelocity);
        Projectile->FinishSpawning(SpawnTransform);
    }
}

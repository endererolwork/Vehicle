#include "Projectile.h"

#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"

AProjectile::AProjectile()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    // Flight is simulated on each client, no need to send positions
    SetReplicatingMovement(false);
    NetCullDistanceSquared = FMath::Square(200000.f);
    InitialLifeSpan = 10.f;

    CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
    SetRootComponent(CollisionSphere);
    CollisionSphere->SetSphereRadius(10.f);
    CollisionSphere->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    // Query only, so the shell never pushes physics bodies around
    CollisionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

    ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
    ProjectileMovement->UpdatedComponent = CollisionSphere;
    ProjectileMovement->InitialSpeed = LaunchSpeed;
    ProjectileMovement->MaxSpeed = 0.f; // no limit, gravity can speed it up on the way down
    ProjectileMovement->ProjectileGravityScale = 1.f;
    ProjectileMovement->bRotationFollowsVelocity = true;
    ProjectileMovement->bShouldBounce = false;
}

void AProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AProjectile, LaunchSpeed, COND_InitialOnly);
}

void AProjectile::SetLaunchSpeed(float Speed)
{
    LaunchSpeed = Speed;
    ProjectileMovement->InitialSpeed = Speed;
}

void AProjectile::BeginPlay()
{
    Super::BeginPlay();

    CollisionSphere->OnComponentHit.AddDynamic(this, &AProjectile::OnHit);

    // Don't hit the vehicle that fired us
    if (AActor* Shooter = GetOwner())
    {
        CollisionSphere->IgnoreActorWhenMoving(Shooter, true);
    }

    // Clients spawn with the default speed, use the one the server launched with
    if (!HasAuthority())
    {
        ProjectileMovement->Velocity = GetActorForwardVector() * LaunchSpeed;
    }
}

void AProjectile::OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor,
    UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
    if (bImpacted)
    {
        return;
    }
    bImpacted = true;

    // Every machine flies its own copy, so every machine plays its own effect
    if (GetNetMode() != NM_DedicatedServer)
    {
        PlayImpactEffect(Hit);
    }

    if (HasAuthority())
    {
        HandleImpact(Hit);
    }

    StopAfterImpact();
}

void AProjectile::HandleImpact(const FHitResult& Hit)
{
    ApplyDamageTo(Hit, Damage);
}

UNiagaraSystem* AProjectile::GetImpactEffect(const FHitResult& Hit) const
{
    if (Cast<APawn>(Hit.GetActor()))
    {
        return VehicleImpactEffect;
    }

    return GroundImpactEffect;
}

USoundBase* AProjectile::GetImpactSound(const FHitResult& Hit) const
{
    if (Cast<APawn>(Hit.GetActor()))
    {
        return VehicleImpactSound;
    }

    return GroundImpactSound;
}

void AProjectile::PlayImpactEffect(const FHitResult& Hit)
{
    if (UNiagaraSystem* Effect = GetImpactEffect(Hit))
    {
        // Effects point up along their Z axis, line that up with the surface
        const FRotator Rotation = FRotationMatrix::MakeFromZ(Hit.ImpactNormal).Rotator();
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Effect, Hit.ImpactPoint, Rotation);
    }

    if (USoundBase* Sound = GetImpactSound(Hit))
    {
        UGameplayStatics::PlaySoundAtLocation(this, Sound, Hit.ImpactPoint);
    }
}

void AProjectile::StopAfterImpact()
{
    ProjectileMovement->StopMovementImmediately();
    CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetActorHiddenInGame(true);

    if (HasAuthority())
    {
        SetLifeSpan(1.f);
    }
}

void AProjectile::ApplyDamageTo(const FHitResult& Hit, float Amount)
{
    AActor* HitActor = Hit.GetActor();
    if (!HitActor || Amount <= 0.f)
    {
        return;
    }

    UGameplayStatics::ApplyPointDamage(HitActor, Amount, GetActorForwardVector(), Hit,
        GetInstigatorController(), this, UDamageType::StaticClass());
}

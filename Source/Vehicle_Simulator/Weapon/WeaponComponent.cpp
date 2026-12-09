#include "WeaponComponent.h"

#include "Cannon.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

UWeaponComponent::UWeaponComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
    DefaultWeaponClass = UCannon::StaticClass();
}

void UWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UWeaponComponent, NextFireTime);
    DOREPLIFETIME(UWeaponComponent, ReloadTime);
}

void UWeaponComponent::BeginPlay()
{
    Super::BeginPlay();

    // Weapons only exist on the server
    if (!GetOwner()->HasAuthority() || !DefaultWeaponClass)
    {
        return;
    }

    ActiveWeapon = NewObject<UVehicleWeapon>(this, DefaultWeaponClass);
    ReloadTime = ActiveWeapon->GetReloadTime();
}

bool UWeaponComponent::TryFire(const FVector& MuzzleLocation, const FVector& Direction)
{
    if (!GetOwner()->HasAuthority() || !ActiveWeapon)
    {
        return false;
    }

    // Same clock the clients use for the reload bar
    const float Now = GetServerTime();
    if (Now < NextFireTime)
    {
        return false;
    }

    ActiveWeapon->Fire(GetOwner(), MuzzleLocation, Direction);
    NextFireTime = Now + ReloadTime;

    Multicast_OnFired(MuzzleLocation, Direction);
    return true;
}

void UWeaponComponent::Multicast_OnFired_Implementation(FVector_NetQuantize MuzzleLocation,
    FVector_NetQuantizeNormal Direction)
{
    OnWeaponFired.Broadcast(MuzzleLocation, Direction);
}

float UWeaponComponent::GetServerTime() const
{
    const AGameStateBase* GameState = GetWorld()->GetGameState();
    return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

float UWeaponComponent::GetReloadProgress() const
{
    if (ReloadTime <= 0.f)
    {
        return 1.f;
    }

    const float Remaining = NextFireTime - GetServerTime();
    return 1.f - FMath::Clamp(Remaining / ReloadTime, 0.f, 1.f);
}

float UWeaponComponent::GetProjectileSpeed() const
{
    return ActiveWeapon ? ActiveWeapon->GetProjectileSpeed() : 0.f;
}

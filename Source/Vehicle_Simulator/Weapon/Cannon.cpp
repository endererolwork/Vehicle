#include "Cannon.h"

#include "CannonShell.h"
#include "UObject/ConstructorHelpers.h"

UCannon::UCannon()
{
    ReloadTime = 3.f;
    // 220 m/s: much slower than a real gun, but the arc is visible and range matters
    MuzzleVelocity = 22000.f;

    // The blueprint shell has the mesh, fall back to the bare C++ class if it is missing
    static ConstructorHelpers::FClassFinder<AProjectile> ShellBP(TEXT("/Game/BluePrints/ACannonShell"));
    ProjectileClass = ShellBP.Succeeded() ? ShellBP.Class : TSubclassOf<AProjectile>(ACannonShell::StaticClass());
}

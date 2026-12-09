#pragma once

#include "CoreMinimal.h"
#include "ProjectileWeapon.h"
#include "Cannon.generated.h"

UCLASS(Blueprintable, BlueprintType)
class VEHICLE_SIMULATOR_API UCannon : public UProjectileWeapon
{
    GENERATED_BODY()

public:
    UCannon();
};

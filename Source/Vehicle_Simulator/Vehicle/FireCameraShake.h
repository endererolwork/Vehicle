#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraShakeBase.h"
#include "FireCameraShake.generated.h"

/**
 * Short, strong shake when the cannon fires. Mostly pitch so the view
 * kicks up a little, like the whole tank rocks back.
 */
UCLASS()
class VEHICLE_SIMULATOR_API UFireCameraShake : public UCameraShakeBase
{
    GENERATED_BODY()

public:
    UFireCameraShake(const FObjectInitializer& ObjectInitializer);
};

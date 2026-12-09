#include "FireCameraShake.h"

#include "PerlinNoiseCameraShakePattern.h"

UFireCameraShake::UFireCameraShake(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bSingleInstance = true;

    UPerlinNoiseCameraShakePattern* Pattern =
        CreateDefaultSubobject<UPerlinNoiseCameraShakePattern>(TEXT("FirePattern"));

    Pattern->Duration = 0.45f;
    Pattern->BlendInTime = 0.02f;
    Pattern->BlendOutTime = 0.3f;

    Pattern->Pitch.Amplitude = 2.5f;
    Pattern->Pitch.Frequency = 12.f;
    Pattern->Yaw.Amplitude = 1.f;
    Pattern->Yaw.Frequency = 10.f;
    Pattern->Roll.Amplitude = 0.8f;
    Pattern->Roll.Frequency = 8.f;

    Pattern->X.Amplitude = 6.f;
    Pattern->X.Frequency = 15.f;
    Pattern->Z.Amplitude = 4.f;
    Pattern->Z.Frequency = 15.f;

    SetRootShakePattern(Pattern);
}

#include "VehicleCosmeticsComponent.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

#include "ArmoredVehicle.h"
#include "FireCameraShake.h"
#include "VehiclePhysicsComponent.h"

UVehicleCosmeticsComponent::UVehicleCosmeticsComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    FireCameraShake = UFireCameraShake::StaticClass();
    HitCameraShake = UFireCameraShake::StaticClass();
}

bool UVehicleCosmeticsComponent::IsCosmeticMachine() const
{
    return GetNetMode() != NM_DedicatedServer;
}

void UVehicleCosmeticsComponent::BeginPlay()
{
    Super::BeginPlay();

    // Nobody looks or listens on a dedicated server
    if (!IsCosmeticMachine())
    {
        SetComponentTickEnabled(false);
    }
}

void UVehicleCosmeticsComponent::Initialize(UPointLightComponent* InMuzzleFlash, UNiagaraComponent* InDustLeft,
    UNiagaraComponent* InDustRight, UAudioComponent* InEngineAudio, UAudioComponent* InTrackAudio,
    USceneComponent* InWreckAttachPoint)
{
    Vehicle = Cast<AArmoredVehicle>(GetOwner());
    MuzzleFlash = InMuzzleFlash;
    DustLeft = InDustLeft;
    DustRight = InDustRight;
    EngineAudio = InEngineAudio;
    TrackAudio = InTrackAudio;
    WreckAttachPoint = InWreckAttachPoint;

    if (!IsCosmeticMachine())
    {
        return;
    }

    DustLeft->SetAsset(TrackDustEffect);
    DustRight->SetAsset(TrackDustEffect);

    EngineAudio->SetSound(EngineSound);
    TrackAudio->SetSound(TrackSound);
    TrackAudio->SetVolumeMultiplier(0.f);
    EngineAudio->Play();
    TrackAudio->Play();
}

void UVehicleCosmeticsComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (!Vehicle)
    {
        return;
    }

    const float Speed = Vehicle->GetVelocity().Size();
    UpdateMuzzleFlash(DeltaTime);
    UpdateTrackDust(Speed);
    UpdateEngineSound(DeltaTime, Speed);
}

void UVehicleCosmeticsComponent::PlayFireEffects(const FVector& MuzzleLocation, const FVector& Direction)
{
    if (!IsCosmeticMachine())
    {
        return;
    }

    MuzzleFlashAlpha = 1.f;

    if (MuzzleEffect)
    {
        // Effect blasts along its Z axis, point that down the barrel
        const FRotator Rotation = FRotationMatrix::MakeFromZ(Direction).Rotator();
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, MuzzleEffect, MuzzleLocation, Rotation);
    }

    if (FireSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, FireSound, MuzzleLocation);
    }

    // Full shake for the crew, less for players standing nearby
    if (FireCameraShake)
    {
        UGameplayStatics::PlayWorldCameraShake(this, FireCameraShake, MuzzleLocation, 0.f, FireShakeRadius);
    }
}

void UVehicleCosmeticsComponent::PlayHitEffects()
{
    if (IsCosmeticMachine() && HitCameraShake && Vehicle)
    {
        UGameplayStatics::PlayWorldCameraShake(this, HitCameraShake, Vehicle->GetActorLocation(), 0.f, HitShakeRadius);
    }
}

void UVehicleCosmeticsComponent::StartWreckEffects()
{
    if (!IsCosmeticMachine() || !Vehicle)
    {
        return;
    }

    const FVector Location = Vehicle->GetActorLocation();
    if (WreckExplosionEffect)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, WreckExplosionEffect, Location);
    }
    if (WreckExplosionSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, WreckExplosionSound, Location);
    }

    // Attached so they follow the wreck if it slides down a hill
    for (UNiagaraSystem* Effect : { WreckFireEffect.Get(), WreckSmokeEffect.Get() })
    {
        if (!Effect)
        {
            continue;
        }

        UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(Effect, WreckAttachPoint, NAME_None,
            FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
        if (Component)
        {
            // World rotation so smoke and fire rise straight up even if the hull is tilted
            Component->SetUsingAbsoluteRotation(true);
            Component->SetWorldRotation(FRotator::ZeroRotator);
            WreckEffects.Add(Component);
        }
    }

    if (WreckFireSound)
    {
        WreckFireAudio = UGameplayStatics::SpawnSoundAttached(WreckFireSound, WreckAttachPoint);
    }

    // The engine dies with the tank
    EngineAudio->FadeOut(0.5f, 0.f);
    TrackAudio->FadeOut(0.5f, 0.f);
    EngineLoad = 0.f;
    TrackLevel = 0.f;
}

void UVehicleCosmeticsComponent::StopWreckEffects()
{
    if (!IsCosmeticMachine())
    {
        return;
    }

    for (UNiagaraComponent* Component : WreckEffects)
    {
        if (Component)
        {
            Component->DestroyComponent();
        }
    }
    WreckEffects.Reset();

    if (WreckFireAudio)
    {
        WreckFireAudio->Stop();
        WreckFireAudio = nullptr;
    }

    TrackAudio->SetVolumeMultiplier(0.f);
    EngineAudio->FadeIn(1.f);
    TrackAudio->Play();
}

void UVehicleCosmeticsComponent::UpdateMuzzleFlash(float DeltaTime)
{
    if (MuzzleFlashAlpha <= 0.f || !MuzzleFlash)
    {
        return;
    }

    MuzzleFlashAlpha = FMath::Max(MuzzleFlashAlpha - DeltaTime / MuzzleFlashTime, 0.f);
    MuzzleFlash->SetIntensity(MuzzleFlashIntensity * MuzzleFlashAlpha);
}

void UVehicleCosmeticsComponent::UpdateTrackDust(float Speed)
{
    if (!TrackDustEffect || !DustLeft || !DustRight)
    {
        return;
    }

    const bool bDusty = Vehicle->IsAlive() && Vehicle->GetVehiclePhysics()->IsGrounded() && Speed > TrackDustMinSpeed;

    for (UNiagaraComponent* Dust : { DustLeft.Get(), DustRight.Get() })
    {
        if (bDusty && !Dust->IsActive())
        {
            Dust->Activate();
        }
        else if (!bDusty && Dust->IsActive())
        {
            // Deactivate lets the dust that is already in the air fade out
            Dust->Deactivate();
        }
    }
}

void UVehicleCosmeticsComponent::UpdateEngineSound(float DeltaTime, float Speed)
{
    if (!Vehicle->IsAlive() || !EngineAudio || !TrackAudio)
    {
        return;
    }

    const float SpeedAlpha = FMath::Clamp(Speed / SoundFullSpeed, 0.f, 1.f);

    // Throttle revs the engine a bit even before the tank starts moving
    const float Throttle = FMath::Abs(Vehicle->GetDriveInput().Throttle);
    const float TargetLoad = FMath::Max(SpeedAlpha, Throttle * 0.5f);
    EngineLoad = FMath::FInterpTo(EngineLoad, TargetLoad, DeltaTime, 2.f);
    EngineAudio->SetVolumeMultiplier(FMath::Lerp(EngineIdleVolume, EngineMaxVolume, EngineLoad));
    EngineAudio->SetPitchMultiplier(FMath::Lerp(EngineIdlePitch, EngineMaxPitch, EngineLoad));

    // Tracks are quiet while standing still or in the air
    const float TargetTrack = Vehicle->GetVehiclePhysics()->IsGrounded() ? SpeedAlpha : 0.f;
    TrackLevel = FMath::FInterpTo(TrackLevel, TargetTrack, DeltaTime, 4.f);
    TrackAudio->SetVolumeMultiplier(TrackMaxVolume * TrackLevel);
    TrackAudio->SetPitchMultiplier(FMath::Lerp(TrackMinPitch, TrackMaxPitch, TrackLevel));
}

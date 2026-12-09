#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VehicleCosmeticsComponent.generated.h"

class AArmoredVehicle;
class UAudioComponent;
class UCameraShakeBase;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class USoundBase;

/**
 * Everything the tank shows or plays that has no effect on gameplay:
 * muzzle flash, track dust, engine and track sounds, wreck fire, camera shakes.
 * Does nothing on a dedicated server. The vehicle tells it when something
 * happens, speed and throttle it reads from the vehicle every frame.
 */
UCLASS(ClassGroup=(Vehicle), meta=(BlueprintSpawnableComponent))
class VEHICLE_SIMULATOR_API UVehicleCosmeticsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UVehicleCosmeticsComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

    // The vehicle creates these so they sit at the right place on the hull
    void Initialize(UPointLightComponent* InMuzzleFlash, UNiagaraComponent* InDustLeft,
        UNiagaraComponent* InDustRight, UAudioComponent* InEngineAudio, UAudioComponent* InTrackAudio,
        USceneComponent* InWreckAttachPoint);

    void PlayFireEffects(const FVector& MuzzleLocation, const FVector& Direction);
    void PlayHitEffects();
    void StartWreckEffects();
    void StopWreckEffects();

protected:
    virtual void BeginPlay() override;

    // Fire and smoke at the end of the barrel
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Fire")
    TObjectPtr<UNiagaraSystem> MuzzleEffect;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Fire")
    TObjectPtr<USoundBase> FireSound;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Fire")
    float MuzzleFlashIntensity = 200000.f;

    // Seconds the flash takes to fade out
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Fire")
    float MuzzleFlashTime = 0.12f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Fire")
    TSubclassOf<UCameraShakeBase> FireCameraShake;

    // Players further away than this don't feel the shot
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Fire")
    float FireShakeRadius = 3000.f;

    // Short shake for the crew when the tank takes a hit
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Hit")
    TSubclassOf<UCameraShakeBase> HitCameraShake;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Hit")
    float HitShakeRadius = 1500.f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Tracks")
    TObjectPtr<UNiagaraSystem> TrackDustEffect;

    // Below this speed (cm/s) the tracks don't kick up dust
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Tracks")
    float TrackDustMinSpeed = 150.f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    TObjectPtr<USoundBase> EngineSound;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    TObjectPtr<USoundBase> TrackSound;

    // Speed (cm/s) where the engine and tracks reach their max volume and pitch
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float SoundFullSpeed = 900.f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float EngineIdleVolume = 0.4f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float EngineMaxVolume = 0.8f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float EngineIdlePitch = 0.8f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float EngineMaxPitch = 1.4f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float TrackMaxVolume = 0.6f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float TrackMinPitch = 0.6f;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Sound")
    float TrackMaxPitch = 1.3f;

    // One big blast when the tank is destroyed
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Wreck")
    TObjectPtr<UNiagaraSystem> WreckExplosionEffect;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Wreck")
    TObjectPtr<USoundBase> WreckExplosionSound;

    // These keep going on the wreck until it respawns
    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Wreck")
    TObjectPtr<UNiagaraSystem> WreckFireEffect;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Wreck")
    TObjectPtr<UNiagaraSystem> WreckSmokeEffect;

    UPROPERTY(EditDefaultsOnly, Category = "Cosmetics|Wreck")
    TObjectPtr<USoundBase> WreckFireSound;

private:
    bool IsCosmeticMachine() const;
    void UpdateMuzzleFlash(float DeltaTime);
    void UpdateTrackDust(float Speed);
    void UpdateEngineSound(float DeltaTime, float Speed);

    UPROPERTY()
    TObjectPtr<AArmoredVehicle> Vehicle;

    UPROPERTY()
    TObjectPtr<UPointLightComponent> MuzzleFlash;

    UPROPERTY()
    TObjectPtr<UNiagaraComponent> DustLeft;

    UPROPERTY()
    TObjectPtr<UNiagaraComponent> DustRight;

    UPROPERTY()
    TObjectPtr<UAudioComponent> EngineAudio;

    UPROPERTY()
    TObjectPtr<UAudioComponent> TrackAudio;

    UPROPERTY()
    TObjectPtr<USceneComponent> WreckAttachPoint;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UNiagaraComponent>> WreckEffects;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> WreckFireAudio;

    float MuzzleFlashAlpha = 0.f;

    // Smoothed 0..1 values so the sound doesn't jump with every bump
    float EngineLoad = 0.f;
    float TrackLevel = 0.f;
};

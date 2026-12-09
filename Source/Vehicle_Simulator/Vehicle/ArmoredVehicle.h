#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "../VehicleTypes.h"
#include "ArmoredVehicle.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHealthChanged, float, NewHealth);

class AGunnerPawn;
class UAudioComponent;
class UBoxComponent;
class UCameraComponent;
class UCameraShakeBase;
class UNiagaraComponent;
class UNiagaraSystem;
class UPointLightComponent;
class USoundBase;
class USpringArmComponent;
class UStaticMeshComponent;
class UTurretComponent;
class UVehiclePhysicsComponent;
class UWeaponComponent;

/**
 * The tank itself. Possessing it means sitting in the driver seat.
 * The gunner seat is a separate pawn (AGunnerPawn) that the vehicle
 * spawns on the server, so two players can use the same tank.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AArmoredVehicle : public APawn
{
    GENERATED_BODY()

public:
    AArmoredVehicle();

    virtual void Tick(float DeltaTime) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent,
        AController* EventInstigator, AActor* DamageCauser) override;
    virtual void NotifyControllerChanged() override;

    // Driver input. Called by the local driver or by the AI on the server.
    void SetDriveInput(const FVehicleInput& NewInput);
    const FVehicleInput& GetDriveInput() const { return DriveInput; }

    // Server only, used by the gunner seat and the AI
    bool FireWeapon();

    UFUNCTION(BlueprintPure, Category = "Vehicle")
    UVehiclePhysicsComponent* GetVehiclePhysics() const { return PhysicsComponent; }

    UFUNCTION(BlueprintPure, Category = "Vehicle")
    UTurretComponent* GetTurret() const { return TurretComponent; }

    UFUNCTION(BlueprintPure, Category = "Vehicle")
    UWeaponComponent* GetWeapon() const { return WeaponComponent; }

    AGunnerPawn* GetGunnerSeat() const { return GunnerSeat; }

    UFUNCTION(BlueprintPure, Category = "Vehicle|Weapon")
    FVector GetMuzzleLocation() const;

    UFUNCTION(BlueprintPure, Category = "Vehicle|Weapon")
    FVector GetMuzzleDirection() const;

    // Cameras are local only, nothing here is replicated
    UFUNCTION(BlueprintCallable, Category = "Vehicle|Camera")
    void ToggleCamera();

    void SetSightCameraActive(bool bActive);

    UFUNCTION(BlueprintPure, Category = "Vehicle|Camera")
    bool IsSightCameraActive() const;

    UFUNCTION(BlueprintPure, Category = "Vehicle")
    float GetHealth() const { return Health; }

    UFUNCTION(BlueprintPure, Category = "Vehicle")
    float GetMaxHealth() const { return MaxHealth; }

    UFUNCTION(BlueprintPure, Category = "Vehicle")
    bool IsAlive() const { return Health > 0.f; }

    UPROPERTY(BlueprintAssignable, Category = "Vehicle")
    FOnHealthChanged OnHealthChanged;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // Called on every machine when health reaches zero. Fire, smoke etc. go here.
    UFUNCTION(BlueprintImplementableEvent, Category = "Vehicle")
    void OnWrecked();

private:
    UFUNCTION(Server, Unreliable)
    void Server_SetDriveInput(const FVehicleInput& NewInput);

    UFUNCTION()
    void OnRep_Health(float OldHealth);

    // Runs on every machine when the cannon fires, only cosmetic things here
    UFUNCTION()
    void HandleWeaponFired(FVector MuzzleLocation, FVector Direction);

    void SpawnGunnerSeat();
    void UpdateCameraBoom();
    void UpdateMuzzleFlash(float DeltaTime);
    void UpdateTrackDust();
    void UpdateEngineSound(float DeltaTime);
    void HandleWrecked();
    void Respawn();

    // Cosmetic only, every machine except a dedicated server
    void StartWreckEffects();
    void StopWreckEffects();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> BodyMesh;

    // The tank meshes are modelled facing +Y. The pivots face +X like the actor,
    // the turret component rotates them and the meshes just ride along.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> TurretPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USceneComponent> BarrelPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> TurretMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UStaticMeshComponent> BarrelMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UPointLightComponent> MuzzleFlash;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UBoxComponent> CollisionBox;

    // Dust behind each track, turned on while driving
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UNiagaraComponent> TrackDustLeft;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UNiagaraComponent> TrackDustRight;

    // Looping engine and track sounds, volume and pitch follow the speed
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAudioComponent> EngineAudio;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAudioComponent> TrackAudio;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<USpringArmComponent> SpringArm;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UCameraComponent> ThirdPersonCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UCameraComponent> SightCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UVehiclePhysicsComponent> PhysicsComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UTurretComponent> TurretComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UWeaponComponent> WeaponComponent;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle")
    TSubclassOf<AGunnerPawn> GunnerSeatClass;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle")
    float MaxHealth = 100.f;

    // Seconds until a wrecked vehicle comes back at its spawn point
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle")
    float RespawnDelay = 8.f;

    // Distance from the barrel pivot to the end of the barrel
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Weapon")
    float MuzzleOffset = 450.f;

    // Kick back on the hull when the cannon fires (kg * cm/s)
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Weapon")
    float RecoilImpulse = 1200000.f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Weapon")
    TSubclassOf<UCameraShakeBase> FireCameraShake;

    // Players further away than this don't feel the shot
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Weapon")
    float FireShakeRadius = 3000.f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Weapon")
    float MuzzleFlashIntensity = 200000.f;

    // Seconds the flash takes to fade out
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Weapon")
    float MuzzleFlashTime = 0.12f;

    float MuzzleFlashAlpha = 0.f;

    // Fire and smoke at the end of the barrel
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Effects")
    TObjectPtr<UNiagaraSystem> MuzzleEffect;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Effects")
    TObjectPtr<UNiagaraSystem> TrackDustEffect;

    // Below this speed (cm/s) the tracks don't kick up dust
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Effects")
    float TrackDustMinSpeed = 150.f;

    // One big blast when the tank is destroyed
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Effects")
    TObjectPtr<UNiagaraSystem> WreckExplosionEffect;

    // These two keep burning on the wreck until it respawns
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Effects")
    TObjectPtr<UNiagaraSystem> WreckFireEffect;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Effects")
    TObjectPtr<UNiagaraSystem> WreckSmokeEffect;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UNiagaraComponent>> WreckEffects;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    TObjectPtr<USoundBase> EngineSound;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    TObjectPtr<USoundBase> TrackSound;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    TObjectPtr<USoundBase> FireSound;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    TObjectPtr<USoundBase> WreckExplosionSound;

    // Loops on the wreck until it respawns
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    TObjectPtr<USoundBase> WreckFireSound;

    // Speed (cm/s) where the engine and tracks reach their max volume and pitch
    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float SoundFullSpeed = 900.f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float EngineIdleVolume = 0.4f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float EngineMaxVolume = 0.8f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float EngineIdlePitch = 0.8f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float EngineMaxPitch = 1.4f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float TrackMaxVolume = 0.6f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float TrackMinPitch = 0.6f;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Sound")
    float TrackMaxPitch = 1.3f;

    // Smoothed 0..1 values so the sound doesn't jump with every bump
    float EngineLoad = 0.f;
    float TrackLevel = 0.f;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> WreckFireAudio;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicle|Camera")
    float ThirdPersonPitch = -12.f;

    UPROPERTY(Replicated)
    TObjectPtr<AGunnerPawn> GunnerSeat;

    // The owning client uses its own input, everybody else gets the server copy
    // so all machines run the same physics.
    UPROPERTY(Replicated)
    FVehicleInput DriveInput;

    UPROPERTY(ReplicatedUsing = OnRep_Health)
    float Health = 100.f;

    FTransform SpawnTransform;
    FTimerHandle RespawnTimer;
};

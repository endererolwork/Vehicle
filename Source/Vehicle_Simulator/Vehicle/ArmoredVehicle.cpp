#include "ArmoredVehicle.h"

#include "Components/AudioComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

#include "FireCameraShake.h"
#include "GunnerPawn.h"
#include "TurretComponent.h"
#include "VehiclePhysicsComponent.h"
#include "../Vehicle_Simulator.h"
#include "../Weapon/WeaponComponent.h"

AArmoredVehicle::AArmoredVehicle()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicatingMovement(true);
    // The proving ground is about 1.2 km wide, keep tanks visible across it
    NetCullDistanceSquared = FMath::Square(200000.f);
    AutoPossessAI = EAutoPossessAI::Disabled;

    // Box covers the lower hull. The springs hold it about 25 cm above the ground.
    CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
    SetRootComponent(CollisionBox);
    CollisionBox->SetBoxExtent(FVector(420.f, 230.f, 45.f));
    CollisionBox->SetSimulatePhysics(true);
    CollisionBox->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);

    // Physics only uses the box. Meshes stay query only so shells can still hit the turret.
    // All tank meshes face +Y, so they get a -90 yaw to match the actor forward (+X).
    const FRotator MeshToForward(0.f, -90.f, 0.f);

    BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
    BodyMesh->SetupAttachment(CollisionBox);
    BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    // Track bottoms (mesh z = 0) end up on the ground at rest
    BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -70.f));
    BodyMesh->SetRelativeRotation(MeshToForward);

    TurretPivot = CreateDefaultSubobject<USceneComponent>(TEXT("TurretPivot"));
    TurretPivot->SetupAttachment(CollisionBox);
    TurretPivot->SetRelativeLocation(FVector(0.f, 0.f, 60.f));

    TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
    TurretMesh->SetupAttachment(TurretPivot);
    TurretMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TurretMesh->SetRelativeRotation(MeshToForward);

    // Gun trunnion, the barrel pitches around this point
    BarrelPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BarrelPivot"));
    BarrelPivot->SetupAttachment(TurretPivot);
    BarrelPivot->SetRelativeLocation(FVector(170.f, 0.f, 40.f));

    BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
    BarrelMesh->SetupAttachment(BarrelPivot);
    BarrelMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    BarrelMesh->SetRelativeRotation(MeshToForward);

    MuzzleFlash = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlash"));
    MuzzleFlash->SetupAttachment(BarrelPivot);
    MuzzleFlash->SetRelativeLocation(FVector(MuzzleOffset + 40.f, 0.f, 0.f));
    MuzzleFlash->SetIntensity(0.f);
    MuzzleFlash->SetAttenuationRadius(2000.f);
    MuzzleFlash->SetLightColor(FLinearColor(1.f, 0.6f, 0.25f));
    MuzzleFlash->SetCastShadows(false);

    // Behind the tracks, a little above the ground
    TrackDustLeft = CreateDefaultSubobject<UNiagaraComponent>(TEXT("TrackDustLeft"));
    TrackDustLeft->SetupAttachment(CollisionBox);
    TrackDustLeft->SetRelativeLocation(FVector(-400.f, -170.f, -50.f));
    TrackDustLeft->SetAutoActivate(false);

    TrackDustRight = CreateDefaultSubobject<UNiagaraComponent>(TEXT("TrackDustRight"));
    TrackDustRight->SetupAttachment(CollisionBox);
    TrackDustRight->SetRelativeLocation(FVector(-400.f, 170.f, -50.f));
    TrackDustRight->SetAutoActivate(false);

    // Engine deck is at the back of the hull
    EngineAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("EngineAudio"));
    EngineAudio->SetupAttachment(CollisionBox);
    EngineAudio->SetRelativeLocation(FVector(-250.f, 0.f, 50.f));
    EngineAudio->SetAutoActivate(false);

    TrackAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("TrackAudio"));
    TrackAudio->SetupAttachment(CollisionBox);
    TrackAudio->SetRelativeLocation(FVector(0.f, 0.f, -60.f));
    TrackAudio->SetAutoActivate(false);

    // Third person camera follows the gun, not the mouse. UpdateCameraBoom sets the rotation.
    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(CollisionBox);
    SpringArm->SetRelativeLocation(FVector(0.f, 0.f, 250.f));
    SpringArm->TargetArmLength = 1300.f;
    SpringArm->bUsePawnControlRotation = false;
    SpringArm->SetUsingAbsoluteRotation(true);
    SpringArm->bEnableCameraLag = true;
    SpringArm->bEnableCameraRotationLag = true;
    SpringArm->CameraRotationLagSpeed = 8.f;

    ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
    ThirdPersonCamera->SetupAttachment(SpringArm);
    ThirdPersonCamera->SetAutoActivate(true);

    // Sits right at the muzzle so the crosshair is exactly where the shell leaves
    SightCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("SightCamera"));
    SightCamera->SetupAttachment(BarrelPivot);
    SightCamera->SetRelativeLocation(FVector(MuzzleOffset - 10.f, 0.f, 0.f));
    SightCamera->SetAutoActivate(false);
    SightCamera->SetFieldOfView(40.f);

    PhysicsComponent = CreateDefaultSubobject<UVehiclePhysicsComponent>(TEXT("PhysicsComponent"));
    TurretComponent = CreateDefaultSubobject<UTurretComponent>(TEXT("TurretComponent"));
    WeaponComponent = CreateDefaultSubobject<UWeaponComponent>(TEXT("WeaponComponent"));

    GunnerSeatClass = AGunnerPawn::StaticClass();
    FireCameraShake = UFireCameraShake::StaticClass();
}

void AArmoredVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AArmoredVehicle, GunnerSeat);
    DOREPLIFETIME(AArmoredVehicle, Health);
    DOREPLIFETIME_CONDITION(AArmoredVehicle, DriveInput, COND_SkipOwner);
}

void AArmoredVehicle::BeginPlay()
{
    Super::BeginPlay();

    TurretComponent->Initialize(TurretPivot, BarrelPivot);
    WeaponComponent->OnWeaponFired.AddDynamic(this, &AArmoredVehicle::HandleWeaponFired);

    // Older blueprint versions overrode these, make sure the boom follows the gun
    SpringArm->bUsePawnControlRotation = false;
    SpringArm->SetUsingAbsoluteRotation(true);

    TrackDustLeft->SetAsset(TrackDustEffect);
    TrackDustRight->SetAsset(TrackDustEffect);

    if (GetNetMode() != NM_DedicatedServer)
    {
        EngineAudio->SetSound(EngineSound);
        TrackAudio->SetSound(TrackSound);
        TrackAudio->SetVolumeMultiplier(0.f);
        EngineAudio->Play();
        TrackAudio->Play();
    }

    if (HasAuthority())
    {
        Health = MaxHealth;
        SpawnTransform = GetActorTransform();
        SpawnGunnerSeat();
    }
}

void AArmoredVehicle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (HasAuthority() && GunnerSeat)
    {
        GunnerSeat->Destroy();
        GunnerSeat = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}

void AArmoredVehicle::SpawnGunnerSeat()
{
    if (!GunnerSeatClass)
    {
        return;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.Owner = this;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    GunnerSeat = GetWorld()->SpawnActor<AGunnerPawn>(GunnerSeatClass, GetActorTransform(), SpawnParams);
    if (GunnerSeat)
    {
        GunnerSeat->AttachToComponent(CollisionBox, FAttachmentTransformRules::KeepWorldTransform);
        GunnerSeat->SetVehicle(this);
    }
}

void AArmoredVehicle::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // Sent every frame on purpose: the RPC is unreliable, so a lost
    // "released the key" packet gets corrected on the next frame.
    if (IsLocallyControlled() && !HasAuthority())
    {
        Server_SetDriveInput(DriveInput);
    }

    PhysicsComponent->SetInput(IsAlive() ? DriveInput : FVehicleInput());

    if (GetNetMode() != NM_DedicatedServer)
    {
        UpdateCameraBoom();
        UpdateMuzzleFlash(DeltaTime);
        UpdateTrackDust();
        UpdateEngineSound(DeltaTime);
    }
}

void AArmoredVehicle::SetDriveInput(const FVehicleInput& NewInput)
{
    DriveInput = FVehicleInput::Clamped(NewInput);
}

void AArmoredVehicle::Server_SetDriveInput_Implementation(const FVehicleInput& NewInput)
{
    SetDriveInput(NewInput);
}

void AArmoredVehicle::NotifyControllerChanged()
{
    Super::NotifyControllerChanged();

    // Driver changed or left. Runs on server and clients, so nobody keeps
    // the old pedal input around.
    DriveInput = FVehicleInput();
}

bool AArmoredVehicle::FireWeapon()
{
    if (!HasAuthority() || !IsAlive())
    {
        return false;
    }

    const FVector MuzzleLocation = GetMuzzleLocation();
    const FVector Direction = GetMuzzleDirection();

    if (!WeaponComponent->TryFire(MuzzleLocation, Direction))
    {
        return false;
    }

    CollisionBox->AddImpulseAtLocation(-Direction * RecoilImpulse, MuzzleLocation);
    return true;
}

FVector AArmoredVehicle::GetMuzzleLocation() const
{
    return BarrelPivot->GetComponentLocation() + GetMuzzleDirection() * MuzzleOffset;
}

FVector AArmoredVehicle::GetMuzzleDirection() const
{
    return BarrelPivot->GetForwardVector();
}

void AArmoredVehicle::HandleWeaponFired(FVector MuzzleLocation, FVector Direction)
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    MuzzleFlashAlpha = 1.f;

    if (FireSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, FireSound, MuzzleLocation);
    }

    if (MuzzleEffect)
    {
        // Effect blasts along its Z axis, point that down the barrel
        const FRotator Rotation = FRotationMatrix::MakeFromZ(Direction).Rotator();
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, MuzzleEffect, MuzzleLocation, Rotation);
    }

    // Full shake for the crew, less for players standing nearby
    if (FireCameraShake)
    {
        UGameplayStatics::PlayWorldCameraShake(this, FireCameraShake, MuzzleLocation,
            0.f, FireShakeRadius, 1.f);
    }
}

void AArmoredVehicle::UpdateMuzzleFlash(float DeltaTime)
{
    if (MuzzleFlashAlpha <= 0.f)
    {
        return;
    }

    MuzzleFlashAlpha = FMath::Max(MuzzleFlashAlpha - DeltaTime / MuzzleFlashTime, 0.f);
    MuzzleFlash->SetIntensity(MuzzleFlashIntensity * MuzzleFlashAlpha);
}

void AArmoredVehicle::UpdateTrackDust()
{
    if (!TrackDustEffect)
    {
        return;
    }

    const float Speed = GetVelocity().Size();
    const bool bDusty = IsAlive() && PhysicsComponent->IsGrounded() && Speed > TrackDustMinSpeed;

    for (UNiagaraComponent* Dust : { TrackDustLeft.Get(), TrackDustRight.Get() })
    {
        if (bDusty)
        {
            if (!Dust->IsActive())
            {
                Dust->Activate();
            }
        }
        else if (Dust->IsActive())
        {
            // Deactivate lets the dust that is already in the air fade out
            Dust->Deactivate();
        }
    }
}

void AArmoredVehicle::UpdateEngineSound(float DeltaTime)
{
    if (!IsAlive())
    {
        return;
    }

    const float SpeedAlpha = FMath::Clamp(GetVelocity().Size() / SoundFullSpeed, 0.f, 1.f);

    // Throttle revs the engine a bit even before the tank starts moving
    const float TargetLoad = FMath::Max(SpeedAlpha, FMath::Abs(DriveInput.Throttle) * 0.5f);
    EngineLoad = FMath::FInterpTo(EngineLoad, TargetLoad, DeltaTime, 2.f);
    EngineAudio->SetVolumeMultiplier(FMath::Lerp(EngineIdleVolume, EngineMaxVolume, EngineLoad));
    EngineAudio->SetPitchMultiplier(FMath::Lerp(EngineIdlePitch, EngineMaxPitch, EngineLoad));

    // Tracks are quiet while standing still or in the air
    const float TargetTrack = PhysicsComponent->IsGrounded() ? SpeedAlpha : 0.f;
    TrackLevel = FMath::FInterpTo(TrackLevel, TargetTrack, DeltaTime, 4.f);
    TrackAudio->SetVolumeMultiplier(TrackMaxVolume * TrackLevel);
    TrackAudio->SetPitchMultiplier(FMath::Lerp(TrackMinPitch, TrackMaxPitch, TrackLevel));
}

float AArmoredVehicle::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
    AController* EventInstigator, AActor* DamageCauser)
{
    const float ActualDamage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    if (!HasAuthority() || !IsAlive() || ActualDamage <= 0.f)
    {
        return 0.f;
    }

    const float OldHealth = Health;
    Health = FMath::Max(Health - ActualDamage, 0.f);

    UE_LOG(LogVehicleSim, Log, TEXT("%s took %.1f damage from %s, health %.1f"),
        *GetName(), ActualDamage, *GetNameSafe(DamageCauser), Health);

    // OnRep doesn't run on the server, call it by hand
    OnRep_Health(OldHealth);
    return ActualDamage;
}

void AArmoredVehicle::OnRep_Health(float OldHealth)
{
    OnHealthChanged.Broadcast(Health);

    if (OldHealth > 0.f && Health <= 0.f)
    {
        HandleWrecked();
    }
    else if (OldHealth <= 0.f && Health > 0.f)
    {
        // Back from a respawn
        StopWreckEffects();
    }
}

void AArmoredVehicle::HandleWrecked()
{
    StartWreckEffects();
    OnWrecked();

    if (HasAuthority())
    {
        DriveInput = FVehicleInput();
        GetWorldTimerManager().SetTimer(RespawnTimer, this, &AArmoredVehicle::Respawn, RespawnDelay, false);
    }
}

void AArmoredVehicle::Respawn()
{
    SetActorTransform(SpawnTransform, false, nullptr, ETeleportType::ResetPhysics);
    CollisionBox->SetPhysicsLinearVelocity(FVector::ZeroVector);
    CollisionBox->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);

    const float OldHealth = Health;
    Health = MaxHealth;
    OnRep_Health(OldHealth);
}

void AArmoredVehicle::StartWreckEffects()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    if (WreckExplosionEffect)
    {
        UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, WreckExplosionEffect, GetActorLocation());
    }

    if (WreckExplosionSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, WreckExplosionSound, GetActorLocation());
    }

    if (WreckFireSound)
    {
        WreckFireAudio = UGameplayStatics::SpawnSoundAttached(WreckFireSound, TurretPivot);
    }

    // Engine dies with the tank
    EngineAudio->FadeOut(0.5f, 0.f);
    TrackAudio->FadeOut(0.5f, 0.f);
    EngineLoad = 0.f;
    TrackLevel = 0.f;

    // Attached to the turret ring so they follow the wreck if it slides down a hill
    for (UNiagaraSystem* Effect : { WreckFireEffect.Get(), WreckSmokeEffect.Get() })
    {
        if (!Effect)
        {
            continue;
        }

        UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(Effect, TurretPivot, NAME_None,
            FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
        if (Component)
        {
            // World rotation so smoke and fire rise straight up even if the hull is tilted
            Component->SetUsingAbsoluteRotation(true);
            Component->SetWorldRotation(FRotator::ZeroRotator);
            WreckEffects.Add(Component);
        }
    }
}

void AArmoredVehicle::StopWreckEffects()
{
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

    if (GetNetMode() != NM_DedicatedServer)
    {
        TrackAudio->SetVolumeMultiplier(0.f);
        EngineAudio->FadeIn(1.f);
        TrackAudio->Play();
    }
}

void AArmoredVehicle::ToggleCamera()
{
    SetSightCameraActive(!IsSightCameraActive());
}

void AArmoredVehicle::SetSightCameraActive(bool bActive)
{
    SightCamera->SetActive(bActive);
    ThirdPersonCamera->SetActive(!bActive);
}

bool AArmoredVehicle::IsSightCameraActive() const
{
    return SightCamera->IsActive();
}

void AArmoredVehicle::UpdateCameraBoom()
{
    // Look the same way the gun points, with a small downward angle
    const float GunYaw = GetMuzzleDirection().Rotation().Yaw;
    SpringArm->SetWorldRotation(FRotator(ThirdPersonPitch, GunYaw, 0.f));
}

#include "ArmoredVehicle.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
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
}

void AArmoredVehicle::HandleWrecked()
{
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

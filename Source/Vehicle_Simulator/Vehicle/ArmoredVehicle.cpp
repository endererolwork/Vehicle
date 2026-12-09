#include "ArmoredVehicle.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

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
    NetCullDistanceSquared = FMath::Square(50000.f);
    AutoPossessAI = EAutoPossessAI::Disabled;

    CollisionBox = CreateDefaultSubobject<UBoxComponent>(TEXT("CollisionBox"));
    SetRootComponent(CollisionBox);
    CollisionBox->SetBoxExtent(FVector(200.f, 100.f, 60.f));
    CollisionBox->SetSimulatePhysics(true);
    CollisionBox->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);

    BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
    BodyMesh->SetupAttachment(CollisionBox);
    // Physics only uses the box. Meshes stay query only so shells can still hit the turret.
    BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    // The tank mesh faces +Y, rotate it to match the actor forward (+X)
    BodyMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));

    TurretMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TurretMesh"));
    TurretMesh->SetupAttachment(BodyMesh);
    TurretMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    TurretMesh->SetRelativeLocation(FVector(0.f, 0.f, 60.f));

    BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
    BarrelMesh->SetupAttachment(TurretMesh);
    BarrelMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    BarrelMesh->SetRelativeLocation(FVector(200.f, 0.f, 0.f));

    // Third person camera follows the gun, not the mouse. UpdateCameraBoom sets the rotation.
    SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
    SpringArm->SetupAttachment(CollisionBox);
    SpringArm->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
    SpringArm->TargetArmLength = 900.f;
    SpringArm->bUsePawnControlRotation = false;
    SpringArm->SetUsingAbsoluteRotation(true);
    SpringArm->bEnableCameraLag = true;
    SpringArm->bEnableCameraRotationLag = true;
    SpringArm->CameraRotationLagSpeed = 8.f;

    ThirdPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("ThirdPersonCamera"));
    ThirdPersonCamera->SetupAttachment(SpringArm);
    ThirdPersonCamera->SetAutoActivate(true);

    SightCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("SightCamera"));
    SightCamera->SetupAttachment(BarrelMesh);
    SightCamera->SetRelativeLocation(FVector(100.f, 0.f, 0.f));
    SightCamera->SetAutoActivate(false);
    SightCamera->SetFieldOfView(40.f);

    PhysicsComponent = CreateDefaultSubobject<UVehiclePhysicsComponent>(TEXT("PhysicsComponent"));
    TurretComponent = CreateDefaultSubobject<UTurretComponent>(TEXT("TurretComponent"));
    WeaponComponent = CreateDefaultSubobject<UWeaponComponent>(TEXT("WeaponComponent"));

    GunnerSeatClass = AGunnerPawn::StaticClass();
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

    TurretComponent->Initialize(TurretMesh, BarrelMesh);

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
    }
}

void AArmoredVehicle::SetDriveInput(const FVehicleInput& NewInput)
{
    DriveInput.Throttle = FMath::Clamp(NewInput.Throttle, -1.f, 1.f);
    DriveInput.Steering = FMath::Clamp(NewInput.Steering, -1.f, 1.f);
    DriveInput.bBrake = NewInput.bBrake;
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
    return BarrelMesh->GetComponentLocation() + GetMuzzleDirection() * MuzzleOffset;
}

FVector AArmoredVehicle::GetMuzzleDirection() const
{
    return BarrelMesh->GetForwardVector();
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

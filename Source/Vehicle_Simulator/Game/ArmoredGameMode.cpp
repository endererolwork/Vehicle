#include "ArmoredGameMode.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "UObject/ConstructorHelpers.h"

#include "../AI/EnemyVehicleAIController.h"
#include "../Player/ArmoredPlayerController.h"
#include "../UI/ArmoredHUD.h"
#include "../Vehicle/ArmoredVehicle.h"
#include "../Vehicle/GunnerPawn.h"
#include "../Vehicle_Simulator.h"

AArmoredGameMode::AArmoredGameMode()
{
    // Nobody gets a pawn on join, seats are taken with the role key
    bStartPlayersAsSpectators = true;
    HUDClass = AArmoredHUD::StaticClass();
    EnemyControllerClass = AEnemyVehicleAIController::StaticClass();

    // Blueprints hold the meshes and input assets
    static ConstructorHelpers::FClassFinder<AArmoredVehicle> VehicleBP(TEXT("/Game/Player/BP_ArmoredVehicle"));
    VehicleClass = VehicleBP.Succeeded() ? VehicleBP.Class : TSubclassOf<AArmoredVehicle>(AArmoredVehicle::StaticClass());

    static ConstructorHelpers::FClassFinder<APlayerController> ControllerBP(TEXT("/Game/Player/BP_ArmoredPlayerController"));
    if (ControllerBP.Succeeded())
    {
        PlayerControllerClass = ControllerBP.Class;
    }
}

void AArmoredGameMode::StartPlay()
{
    Super::StartPlay();

    const FTransform PlayerSpawn = FindPlayerVehicleSpawn();
    PlayerVehicle = SpawnVehicle(PlayerSpawn.GetLocation(), PlayerSpawn.Rotator());

    const FVector Forward = PlayerSpawn.GetRotation().GetForwardVector();
    const FVector Right = PlayerSpawn.GetRotation().GetRightVector();

    for (int32 Index = 0; Index < EnemyCount; ++Index)
    {
        // Line them up facing the player
        const FVector Location = PlayerSpawn.GetLocation()
            + Forward * EnemySpawnDistance
            + Right * (Index - (EnemyCount - 1) * 0.5f) * 1500.f;
        const FRotator Rotation = PlayerSpawn.Rotator() + FRotator(0.f, 180.f, 0.f);

        AArmoredVehicle* Enemy = SpawnVehicle(Location, Rotation);
        if (Enemy && EnemyControllerClass)
        {
            Enemy->AIControllerClass = EnemyControllerClass;
            Enemy->SpawnDefaultController();
        }
    }
}

bool AArmoredGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
    // Players never get their own pawn. AGameMode would otherwise spawn
    // DefaultPawnClass for everyone when the match starts.
    return false;
}

AArmoredVehicle* AArmoredGameMode::SpawnVehicle(const FVector& Location, const FRotator& Rotation)
{
    if (!VehicleClass)
    {
        return nullptr;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

    // Drop it a bit above the ground and let the suspension settle
    const FVector SpawnLocation = ProjectToGround(Location) + FVector(0.f, 0.f, 150.f);
    const FRotator SpawnRotation(0.f, Rotation.Yaw, 0.f);

    AArmoredVehicle* Vehicle = GetWorld()->SpawnActor<AArmoredVehicle>(VehicleClass, SpawnLocation, SpawnRotation, SpawnParams);
    if (!Vehicle)
    {
        UE_LOG(LogVehicleSim, Error, TEXT("Could not spawn vehicle at %s"), *SpawnLocation.ToString());
    }
    return Vehicle;
}

FTransform AArmoredGameMode::FindPlayerVehicleSpawn() const
{
    TActorIterator<APlayerStart> It(GetWorld());
    if (It)
    {
        return It->GetActorTransform();
    }

    UE_LOG(LogVehicleSim, Warning, TEXT("No PlayerStart in the level, spawning the tank at the world origin"));
    return FTransform::Identity;
}

FVector AArmoredGameMode::ProjectToGround(const FVector& Location) const
{
    const FVector Start = Location + FVector(0.f, 0.f, 10000.f);
    const FVector End = Location - FVector(0.f, 0.f, 50000.f);

    FHitResult Hit;
    if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic))
    {
        return Hit.ImpactPoint;
    }
    return Location;
}

bool AArmoredGameMode::IsSeatFree(const APawn* Seat)
{
    return Seat && Seat->GetController() == nullptr;
}

void AArmoredGameMode::HandleRoleSwitchRequest(AArmoredPlayerController* Player)
{
    if (!Player || !PlayerVehicle)
    {
        return;
    }

    APawn* DriverSeat = PlayerVehicle;
    APawn* GunnerSeat = PlayerVehicle->GetGunnerSeat();
    APawn* CurrentPawn = Player->GetPawn();

    APawn* WantedSeat = nullptr;
    if (CurrentPawn == DriverSeat)
    {
        WantedSeat = GunnerSeat;
    }
    else if (CurrentPawn == GunnerSeat)
    {
        WantedSeat = DriverSeat;
    }
    else
    {
        // Coming from spectator
        WantedSeat = IsSeatFree(DriverSeat) ? DriverSeat : GunnerSeat;
    }

    if (!IsSeatFree(WantedSeat))
    {
        Player->Client_ShowStatus(TEXT("That seat is taken"));
        return;
    }

    Player->Possess(WantedSeat);

    const bool bDriver = WantedSeat == DriverSeat;
    Player->Client_ShowStatus(bDriver ? TEXT("You are the driver") : TEXT("You are the gunner"));
    UE_LOG(LogVehicleSim, Log, TEXT("%s is now the %s"), *Player->GetName(), bDriver ? TEXT("driver") : TEXT("gunner"));
}

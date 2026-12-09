#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "ArmoredGameMode.generated.h"

class AArmoredPlayerController;
class AArmoredVehicle;
class AEnemyVehicleAIController;

/**
 * Spawns one shared player tank and the AI enemies. Players join as
 * spectators and take a seat with the switch role key (Tab).
 */
UCLASS()
class VEHICLE_SIMULATOR_API AArmoredGameMode : public AGameMode
{
    GENERATED_BODY()

public:
    AArmoredGameMode();

    virtual void StartPlay() override;
    virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;

    // Server. Spectator -> first free seat, driver <-> gunner otherwise.
    void HandleRoleSwitchRequest(AArmoredPlayerController* Player);

protected:
    UPROPERTY(EditDefaultsOnly, Category = "Vehicles")
    TSubclassOf<AArmoredVehicle> VehicleClass;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicles|Enemy")
    TSubclassOf<AEnemyVehicleAIController> EnemyControllerClass;

    UPROPERTY(EditDefaultsOnly, Category = "Vehicles|Enemy")
    int32 EnemyCount = 2;

    // Enemies spawn this far in front of the player tank
    UPROPERTY(EditDefaultsOnly, Category = "Vehicles|Enemy")
    float EnemySpawnDistance = 9000.f;

private:
    AArmoredVehicle* SpawnVehicle(const FVector& Location, const FRotator& Rotation);
    FTransform FindPlayerVehicleSpawn() const;
    FVector ProjectToGround(const FVector& Location) const;

    static bool IsSeatFree(const APawn* Seat);

    UPROPERTY()
    TObjectPtr<AArmoredVehicle> PlayerVehicle;
};

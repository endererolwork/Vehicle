#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArmoredHUD.generated.h"

class AArmoredVehicle;

/**
 * Plain canvas HUD: role, health, speed, reload, crosshair and key hints.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AArmoredHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void DrawTextLine(const FString& Text, const FLinearColor& Color = FLinearColor::White);
    void DrawVehicleInfo(const AArmoredVehicle& Vehicle);
    void DrawCrosshair();

    float CursorY = 0.f;

    UPROPERTY(EditDefaultsOnly, Category = "HUD")
    float TextScale = 1.2f;

    UPROPERTY(EditDefaultsOnly, Category = "HUD")
    float StatusMessageDuration = 3.f;
};

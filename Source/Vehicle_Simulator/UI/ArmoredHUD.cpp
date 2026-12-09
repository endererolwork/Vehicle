#include "ArmoredHUD.h"

#include "Engine/Canvas.h"
#include "Engine/World.h"

#include "../Player/ArmoredPlayerController.h"
#include "../Vehicle/ArmoredVehicle.h"
#include "../Vehicle/VehiclePhysicsComponent.h"
#include "../Weapon/WeaponComponent.h"

namespace
{
    const float LeftMargin = 40.f;
    const float TopMargin = 40.f;
    const float LineHeight = 24.f;
}

void AArmoredHUD::DrawTextLine(const FString& Text, const FLinearColor& Color)
{
    DrawText(Text, Color, LeftMargin, CursorY, nullptr, TextScale);
    CursorY += LineHeight;
}

void AArmoredHUD::DrawHUD()
{
    Super::DrawHUD();

    const AArmoredPlayerController* PC = Cast<AArmoredPlayerController>(GetOwningPlayerController());
    if (!PC || !Canvas)
    {
        return;
    }

    CursorY = TopMargin;

    switch (PC->GetCurrentRole())
    {
    case EVehicleRole::Driver:
        DrawTextLine(TEXT("Role: Driver"), FLinearColor::Green);
        DrawTextLine(TEXT("Throttle W/S (RT/LT)   Steer A/D (left stick)   Brake Space (A)"));
        break;
    case EVehicleRole::Gunner:
        DrawTextLine(TEXT("Role: Gunner"), FLinearColor::Green);
        DrawTextLine(TEXT("Aim mouse (right stick)   Fire LMB (RT)"));
        break;
    default:
        DrawTextLine(TEXT("Spectating - press Tab (Y) to take a seat"), FLinearColor::Yellow);
        break;
    }
    DrawTextLine(TEXT("Switch seat Tab (Y)   Sight camera C (R3)"));

    if (const AArmoredVehicle* Vehicle = PC->GetCurrentVehicle())
    {
        CursorY += LineHeight * 0.5f;
        DrawVehicleInfo(*Vehicle);

        if (Vehicle->IsSightCameraActive())
        {
            DrawCrosshair();
        }
    }

    const float MessageAge = GetWorld()->GetTimeSeconds() - PC->GetStatusMessageTime();
    if (!PC->GetStatusMessage().IsEmpty() && MessageAge < StatusMessageDuration)
    {
        DrawText(PC->GetStatusMessage(), FLinearColor::Yellow, Canvas->ClipX * 0.5f - 100.f,
            Canvas->ClipY * 0.25f, nullptr, TextScale * 1.5f);
    }
}

void AArmoredHUD::DrawVehicleInfo(const AArmoredVehicle& Vehicle)
{
    if (!Vehicle.IsAlive())
    {
        DrawTextLine(TEXT("VEHICLE DESTROYED - respawning"), FLinearColor::Red);
        return;
    }

    const float HealthPercent = Vehicle.GetHealth() / Vehicle.GetMaxHealth() * 100.f;
    const FLinearColor HealthColor = HealthPercent > 30.f ? FLinearColor::White : FLinearColor::Red;
    DrawTextLine(FString::Printf(TEXT("Health: %.0f%%"), HealthPercent), HealthColor);

    if (const UVehiclePhysicsComponent* VehiclePhysics = Vehicle.GetVehiclePhysics())
    {
        // cm/s -> km/h
        const float SpeedKmh = VehiclePhysics->GetForwardSpeed() * 0.036f;
        DrawTextLine(FString::Printf(TEXT("Speed: %.0f km/h"), SpeedKmh));
    }

    if (const UWeaponComponent* Weapon = Vehicle.GetWeapon())
    {
        const float Reload = Weapon->GetReloadProgress();
        if (Reload >= 1.f)
        {
            DrawTextLine(TEXT("Cannon: READY"), FLinearColor::Green);
        }
        else
        {
            DrawTextLine(FString::Printf(TEXT("Cannon: reloading %.0f%%"), Reload * 100.f), FLinearColor::Yellow);
        }
    }
}

void AArmoredHUD::DrawCrosshair()
{
    const float CenterX = Canvas->ClipX * 0.5f;
    const float CenterY = Canvas->ClipY * 0.5f;
    const float Size = 12.f;
    const FLinearColor Color(0.f, 1.f, 0.f, 0.8f);

    // Leave a gap in the middle so the target stays visible
    DrawLine(CenterX - Size * 2.f, CenterY, CenterX - Size * 0.5f, CenterY, Color, 2.f);
    DrawLine(CenterX + Size * 0.5f, CenterY, CenterX + Size * 2.f, CenterY, Color, 2.f);
    DrawLine(CenterX, CenterY + Size * 0.5f, CenterX, CenterY + Size * 2.f, Color, 2.f);
}

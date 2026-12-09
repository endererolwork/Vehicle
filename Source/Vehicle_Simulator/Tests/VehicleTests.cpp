#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#include "../Player/ArmoredPlayerController.h"
#include "../Vehicle/ArmoredVehicle.h"
#include "../Vehicle/GunnerPawn.h"
#include "../Vehicle/TurretComponent.h"
#include "../VehicleTypes.h"
#include "../Weapon/CannonShell.h"
#include "../World/ProvingGroundTerrain.h"

// Run with: Automation RunTests Vehicle_Simulator
constexpr uint32 VehicleTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleInputClampTest, "Vehicle_Simulator.Input.Clamp", VehicleTestFlags)
bool FVehicleInputClampTest::RunTest(const FString& Parameters)
{
    FVehicleInput In;
    In.Throttle = 5.f;
    In.Steering = -3.f;
    In.bBrake = true;

    const FVehicleInput Out = FVehicleInput::Clamped(In);
    TestEqual(TEXT("Throttle clamped to 1"), Out.Throttle, 1.f);
    TestEqual(TEXT("Steering clamped to -1"), Out.Steering, -1.f);
    TestTrue(TEXT("Brake kept"), Out.bBrake);

    In.Throttle = 0.4f;
    In.Steering = -0.25f;
    const FVehicleInput Same = FVehicleInput::Clamped(In);
    TestEqual(TEXT("Throttle in range untouched"), Same.Throttle, 0.4f);
    TestEqual(TEXT("Steering in range untouched"), Same.Steering, -0.25f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTurretPitchClampTest, "Vehicle_Simulator.Turret.PitchClamp", VehicleTestFlags)
bool FTurretPitchClampTest::RunTest(const FString& Parameters)
{
    const UTurretComponent* Turret = GetDefault<UTurretComponent>();

    TestEqual(TEXT("Too high is clamped"), Turret->ClampPitch(60.f), 20.f);
    TestEqual(TEXT("Too low is clamped"), Turret->ClampPitch(-30.f), -8.f);
    TestEqual(TEXT("In range is kept"), Turret->ClampPitch(5.f), 5.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShellRicochetTest, "Vehicle_Simulator.Weapon.Ricochet", VehicleTestFlags)
bool FShellRicochetTest::RunTest(const FString& Parameters)
{
    const FVector Forward(1.f, 0.f, 0.f);

    TestEqual(TEXT("Head-on hit is 0 deg"), ACannonShell::GetImpactAngle(Forward, FVector(-1.f, 0.f, 0.f)), 0.f, 0.01f);
    TestEqual(TEXT("Grazing hit is 90 deg"), ACannonShell::GetImpactAngle(Forward, FVector(0.f, 0.f, 1.f)), 90.f, 0.01f);
    TestEqual(TEXT("45 deg hit"), ACannonShell::GetImpactAngle(Forward, FVector(-1.f, 0.f, 1.f)), 45.f, 0.01f);

    TestEqual(TEXT("Head-on gives full damage"), ACannonShell::GetAngleDamageScale(0.f, 70.f, 0.4f), 1.f, 0.001f);
    TestEqual(TEXT("Halfway is in between"), ACannonShell::GetAngleDamageScale(35.f, 70.f, 0.4f), 0.7f, 0.001f);
    TestEqual(TEXT("Right at the limit gives min damage"), ACannonShell::GetAngleDamageScale(70.f, 70.f, 0.4f), 0.4f, 0.001f);
    TestEqual(TEXT("Past the limit ricochets"), ACannonShell::GetAngleDamageScale(75.f, 70.f, 0.4f), 0.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoleFromPawnTest, "Vehicle_Simulator.Player.RoleFromPawn", VehicleTestFlags)
bool FRoleFromPawnTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Vehicle is the driver seat"),
        AArmoredPlayerController::GetRoleForPawn(GetDefault<AArmoredVehicle>()), EVehicleRole::Driver);
    TestEqual(TEXT("Gunner pawn is the gunner seat"),
        AArmoredPlayerController::GetRoleForPawn(GetDefault<AGunnerPawn>()), EVehicleRole::Gunner);
    TestEqual(TEXT("Other pawns have no role"),
        AArmoredPlayerController::GetRoleForPawn(GetDefault<APawn>()), EVehicleRole::None);
    TestEqual(TEXT("No pawn, no role"),
        AArmoredPlayerController::GetRoleForPawn(nullptr), EVehicleRole::None);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTerrainHeightTest, "Vehicle_Simulator.World.TerrainHeight", VehicleTestFlags)
bool FTerrainHeightTest::RunTest(const FString& Parameters)
{
    const AProvingGroundTerrain* Terrain = GetDefault<AProvingGroundTerrain>();

    // Same input, same output: server and clients must build the same ground
    TestEqual(TEXT("Height is deterministic"),
        Terrain->GetHeightAt(12345.f, -6789.f), Terrain->GetHeightAt(12345.f, -6789.f));

    // Spawn area should be drivable, so no big slopes around the origin
    const float Center = Terrain->GetHeightAt(0.f, 0.f);
    const float Near = Terrain->GetHeightAt(1000.f, 1000.f);
    TestTrue(TEXT("Spawn area is fairly flat"), FMath::Abs(Center - Near) < 150.f);

    // Edges rise so nobody drives off the map
    const float Edge = Terrain->GetHalfSize() - 100.f;
    TestTrue(TEXT("Border is higher than the middle"), Terrain->GetHeightAt(Edge, 0.f) > Center + 2000.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMuzzleDirectionTest, "Vehicle_Simulator.Vehicle.MuzzleFacesForward", VehicleTestFlags)
bool FMuzzleDirectionTest::RunTest(const FString& Parameters)
{
    // The tank meshes face +Y, make sure the gun still points out of the front
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Test world"), World))
    {
        return false;
    }

    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FRotator SpawnRotation(0.f, 30.f, 0.f);
    AArmoredVehicle* Vehicle = World->SpawnActor<AArmoredVehicle>(AArmoredVehicle::StaticClass(),
        FVector::ZeroVector, SpawnRotation, SpawnParams);

    if (TestNotNull(TEXT("Vehicle spawned"), Vehicle))
    {
        const FVector Forward = SpawnRotation.Vector();
        TestTrue(TEXT("Muzzle direction matches the hull forward"),
            Vehicle->GetMuzzleDirection().Equals(Forward, 0.01f));

        const float MuzzleAhead = FVector::DotProduct(Vehicle->GetMuzzleLocation() - Vehicle->GetActorLocation(), Forward);
        TestTrue(TEXT("Muzzle is in front of the hull"), MuzzleAhead > 400.f);
    }

    World->DestroyWorld(false);
    return true;
}

#endif

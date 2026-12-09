#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProvingGroundTerrain.generated.h"

class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

UENUM()
enum class ETerrainFeatureType : uint8
{
    Ramp,   // slope up, sharp drop at the end
    Ditch,  // long trench
    Mound   // round hill
};

USTRUCT()
struct FTerrainFeature
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Feature")
    ETerrainFeatureType Type = ETerrainFeatureType::Mound;

    // Local position in cm
    UPROPERTY(EditAnywhere, Category = "Feature")
    FVector2D Center = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, Category = "Feature")
    float Yaw = 0.f;

    // X = length, Y = width (mounds only use X as the diameter)
    UPROPERTY(EditAnywhere, Category = "Feature")
    FVector2D Size = FVector2D(2000.f, 800.f);

    // Ditches use it as depth
    UPROPERTY(EditAnywhere, Category = "Feature")
    float Height = 300.f;
};

/**
 * Rough ground for driving around: noise hills, small bumps, a few ramps,
 * ditches and mounds, rocks and some military props for cover.
 * Everything is built from a fixed seed, so the server and every client
 * generate the same ground and nothing has to be replicated.
 */
UCLASS()
class VEHICLE_SIMULATOR_API AProvingGroundTerrain : public AActor
{
    GENERATED_BODY()

public:
    AProvingGroundTerrain();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void PostInitializeComponents() override;

    // Ground height at a local XY position, without rocks and props
    UFUNCTION(BlueprintCallable, Category = "Terrain")
    float GetHeightAt(float X, float Y) const;

    UFUNCTION(BlueprintCallable, Category = "Terrain")
    void BuildTerrain();

    float GetHalfSize() const { return Size * 0.5f; }

private:
    float GetFeatureHeight(const FTerrainFeature& Feature, const FVector2D& Point) const;
    FVector GetNormalAt(float X, float Y) const;
    FLinearColor GetGroundColor(const FVector2D& Point, const FVector& Normal) const;

    void BuildGround();
    void BuildRocks(FRandomStream& Random);
    void ScatterProps(FRandomStream& Random);

    // Random spot that is not in the spawn area and not on the border
    FVector2D GetRandomOpenPoint(FRandomStream& Random) const;

    UPROPERTY(EditAnywhere, Category = "Terrain")
    int32 Seed = 1337;

    // Width of the square, cm
    UPROPERTY(EditAnywhere, Category = "Terrain")
    float Size = 120000.f;

    UPROPERTY(EditAnywhere, Category = "Terrain")
    float CellSize = 300.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float HillHeight = 1600.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float HillScale = 38000.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float BumpHeight = 260.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float BumpScale = 6500.f;

    // Small bumps you feel in the suspension
    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float RoughHeight = 40.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float RoughScale = 1400.f;

    // Ground around the origin is calmer so the tanks spawn on even ground
    UPROPERTY(EditAnywhere, Category = "Terrain|Noise")
    float FlatRadius = 4000.f;

    // The edges rise into a wall of hills so nobody drives off the map
    UPROPERTY(EditAnywhere, Category = "Terrain|Border")
    float BorderWidth = 9000.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Border")
    float BorderHeight = 4000.f;

    UPROPERTY(EditAnywhere, Category = "Terrain|Features")
    TArray<FTerrainFeature> Features;

    UPROPERTY(EditAnywhere, Category = "Terrain|Rocks")
    int32 RockCount = 45;

    UPROPERTY(EditAnywhere, Category = "Terrain|Rocks")
    FVector2D RockSizeRange = FVector2D(250.f, 700.f);

    UPROPERTY(EditAnywhere, Category = "Terrain|Props")
    TArray<TObjectPtr<UStaticMesh>> PropMeshes;

    // Props are placed in small groups, like abandoned positions
    UPROPERTY(EditAnywhere, Category = "Terrain|Props")
    int32 PropGroupCount = 8;

    UPROPERTY(EditAnywhere, Category = "Terrain|Props")
    int32 PropsPerGroup = 6;

    UPROPERTY(EditAnywhere, Category = "Terrain|Materials")
    TObjectPtr<UMaterialInterface> GroundMaterial;

    // Built at load time on every machine, so none of this is saved with the map
    UPROPERTY(Transient)
    TObjectPtr<UProceduralMeshComponent> TerrainMesh;

    // Box colliders and the meshes riding on them
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> PropComponents;
};

#include "ProvingGroundTerrain.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#include "../Vehicle_Simulator.h"

namespace
{
    // Fades a value in from 0 at A to 1 at B
    float Fade(float A, float B, float X)
    {
        return FMath::SmoothStep(A, B, X);
    }

    // Perlin noise with a second, smaller octave on top
    float Hills(const FVector2D& P)
    {
        return (FMath::PerlinNoise2D(P) + 0.5f * FMath::PerlinNoise2D(P * 2.03f)) / 1.5f;
    }
}

AProvingGroundTerrain::AProvingGroundTerrain()
{
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = false;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    // A few hand placed features. Coordinates are local, the spawn is at the origin
    // and the enemy comes from +X.
    auto AddFeature = [this](ETerrainFeatureType Type, float X, float Y, float Yaw, float Length, float Width, float Height)
    {
        FTerrainFeature Feature;
        Feature.Type = Type;
        Feature.Center = FVector2D(X, Y);
        Feature.Yaw = Yaw;
        Feature.Size = FVector2D(Length, Width);
        Feature.Height = Height;
        Features.Add(Feature);
    };

    AddFeature(ETerrainFeatureType::Ramp, 9000.f, -3500.f, 0.f, 2200.f, 900.f, 280.f);
    AddFeature(ETerrainFeatureType::Ramp, -6000.f, 8000.f, 135.f, 2600.f, 1000.f, 350.f);
    AddFeature(ETerrainFeatureType::Ramp, 20000.f, 14000.f, -60.f, 1800.f, 800.f, 220.f);
    AddFeature(ETerrainFeatureType::Ditch, 15000.f, 0.f, 90.f, 9000.f, 900.f, 260.f);
    AddFeature(ETerrainFeatureType::Ditch, -12000.f, -9000.f, 30.f, 12000.f, 1100.f, 320.f);
    AddFeature(ETerrainFeatureType::Ditch, 5000.f, 22000.f, 0.f, 8000.f, 700.f, 220.f);
    AddFeature(ETerrainFeatureType::Mound, 26000.f, -12000.f, 0.f, 5000.f, 0.f, 600.f);
    AddFeature(ETerrainFeatureType::Mound, -18000.f, 16000.f, 0.f, 7000.f, 0.f, 900.f);
    AddFeature(ETerrainFeatureType::Mound, 7000.f, 9000.f, 0.f, 3000.f, 0.f, 250.f);
}

void AProvingGroundTerrain::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // Editor preview. In game PostInitializeComponents does it.
    if (!GetWorld() || !GetWorld()->IsGameWorld())
    {
        BuildTerrain();
    }
}

void AProvingGroundTerrain::PostInitializeComponents()
{
    Super::PostInitializeComponents();

    // Before BeginPlay, so the game mode can trace the ground when it spawns tanks
    if (GetWorld() && GetWorld()->IsGameWorld() && !TerrainMesh)
    {
        BuildTerrain();
    }
}

float AProvingGroundTerrain::GetHeightAt(float X, float Y) const
{
    const FVector2D P(X, Y);
    // Different seeds just sample a different part of the noise
    const FVector2D Offset(Seed * 0.618f, Seed * 0.382f);

    float Noise = HillHeight * Hills(P / HillScale + Offset)
        + BumpHeight * FMath::PerlinNoise2D(P / BumpScale + Offset * 2.f)
        + RoughHeight * FMath::PerlinNoise2D(P / RoughScale + Offset * 3.f);

    // Calm ground near the spawn, full noise further out
    const float SpawnFade = Fade(FlatRadius, FlatRadius * 2.5f, P.Size());
    Noise *= FMath::Lerp(0.15f, 1.f, SpawnFade);

    float Height = Noise;

    // Wall of hills around the edge
    // Noise on the width so it doesn't look like a straight wall
    const float DistToEdge = GetHalfSize() - FMath::Max(FMath::Abs(X), FMath::Abs(Y));
    const float EdgeWidth = BorderWidth * (0.75f + 0.25f * FMath::PerlinNoise2D(P / 8000.f + Offset));
    const float Border = 1.f - Fade(0.f, EdgeWidth, DistToEdge);
    Height += BorderHeight * Border * Border;

    for (const FTerrainFeature& Feature : Features)
    {
        Height += GetFeatureHeight(Feature, P);
    }

    return Height;
}

float AProvingGroundTerrain::GetFeatureHeight(const FTerrainFeature& Feature, const FVector2D& Point) const
{
    const FVector2D Delta = Point - Feature.Center;

    if (Feature.Type == ETerrainFeatureType::Mound)
    {
        const float Radius = Feature.Size.X * 0.5f;
        const float T = 1.f - FMath::Clamp(Delta.Size() / Radius, 0.f, 1.f);
        return Feature.Height * FMath::SmoothStep(0.f, 1.f, T);
    }

    // Into feature space: U along the length, V across
    const float YawRad = FMath::DegreesToRadians(Feature.Yaw);
    const float U = Delta.X * FMath::Cos(YawRad) + Delta.Y * FMath::Sin(YawRad);
    const float V = -Delta.X * FMath::Sin(YawRad) + Delta.Y * FMath::Cos(YawRad);

    const float HalfLength = Feature.Size.X * 0.5f;
    const float HalfWidth = Feature.Size.Y * 0.5f;
    if (FMath::Abs(U) > HalfLength || FMath::Abs(V) > HalfWidth)
    {
        return 0.f;
    }

    if (Feature.Type == ETerrainFeatureType::Ramp)
    {
        // Rises along U, then drops off. Soft sides so it blends into the ground.
        const float Rise = (U + HalfLength) / Feature.Size.X;
        const float Side = 1.f - Fade(HalfWidth - 200.f, HalfWidth, FMath::Abs(V));
        return Feature.Height * Rise * Side;
    }

    // Ditch: round bottom across, faded in at both ends
    const float Across = 0.5f * (1.f + FMath::Cos(PI * V / HalfWidth));
    const float Ends = 1.f - Fade(HalfLength - 600.f, HalfLength, FMath::Abs(U));
    return -Feature.Height * Across * Ends;
}

FVector AProvingGroundTerrain::GetNormalAt(float X, float Y) const
{
    const float Step = CellSize;
    const float DX = GetHeightAt(X + Step, Y) - GetHeightAt(X - Step, Y);
    const float DY = GetHeightAt(X, Y + Step) - GetHeightAt(X, Y - Step);
    return FVector(-DX, -DY, 2.f * Step).GetSafeNormal();
}

FLinearColor AProvingGroundTerrain::GetGroundColor(const FVector2D& Point, const FVector& Normal) const
{
    // Linear colors, the material multiplies them with some detail noise
    const FLinearColor Grass(0.055f, 0.08f, 0.025f);
    const FLinearColor DryGrass(0.15f, 0.12f, 0.05f);
    const FLinearColor Dirt(0.10f, 0.07f, 0.04f);
    const FLinearColor Rock(0.13f, 0.12f, 0.11f);

    // Large patches of dry grass between the green
    const float Patch = Fade(-0.2f, 0.4f, FMath::PerlinNoise2D(Point / 9000.f + FVector2D(17.f, 3.f)));
    FLinearColor Color = FMath::Lerp(Grass, DryGrass, Patch);

    // Dirt on worn spots and on slopes, rock on the steep parts
    const float Worn = Fade(0.3f, 0.6f, FMath::PerlinNoise2D(Point / 2500.f + FVector2D(5.f, 41.f)));
    const float Slope = 1.f - Normal.Z;
    Color = FMath::Lerp(Color, Dirt, FMath::Max(Worn, Fade(0.06f, 0.15f, Slope)));
    Color = FMath::Lerp(Color, Rock, Fade(0.2f, 0.35f, Slope));
    return Color;
}

void AProvingGroundTerrain::BuildTerrain()
{
    if (!TerrainMesh)
    {
        TerrainMesh = NewObject<UProceduralMeshComponent>(this, TEXT("TerrainMesh"), RF_Transient);
        TerrainMesh->CreationMethod = EComponentCreationMethod::UserConstructionScript;
        TerrainMesh->bUseComplexAsSimpleCollision = true;
        // Synchronous so the collision is there before anything spawns on it
        TerrainMesh->bUseAsyncCooking = false;
        TerrainMesh->SetCollisionProfileName(TEXT("BlockAll"));
        TerrainMesh->SetupAttachment(RootComponent);
        TerrainMesh->RegisterComponent();
    }

    TerrainMesh->ClearAllMeshSections();

    FRandomStream Random(Seed);
    BuildGround();
    BuildRocks(Random);
    ScatterProps(Random);

    if (GroundMaterial)
    {
        TerrainMesh->SetMaterial(0, GroundMaterial);
        TerrainMesh->SetMaterial(1, GroundMaterial);
    }
}

void AProvingGroundTerrain::BuildGround()
{
    const int32 Cells = FMath::Max(FMath::RoundToInt(Size / CellSize), 1);
    const int32 Row = Cells + 1;
    const float Start = -GetHalfSize();

    TArray<FVector> Vertices;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<int32> Triangles;
    Vertices.Reserve(Row * Row);
    Normals.Reserve(Row * Row);
    UVs.Reserve(Row * Row);
    Colors.Reserve(Row * Row);
    Triangles.Reserve(Cells * Cells * 6);

    for (int32 IY = 0; IY < Row; ++IY)
    {
        for (int32 IX = 0; IX < Row; ++IX)
        {
            const float X = Start + IX * CellSize;
            const float Y = Start + IY * CellSize;
            const FVector Normal = GetNormalAt(X, Y);

            Vertices.Add(FVector(X, Y, GetHeightAt(X, Y)));
            Normals.Add(Normal);
            // One UV unit per 4 m, for tiling textures
            UVs.Add(FVector2D(X, Y) / 400.f);
            Colors.Add(GetGroundColor(FVector2D(X, Y), Normal));
        }
    }

    // Unreal wants the triangles wound clockwise seen from above
    for (int32 IY = 0; IY < Cells; ++IY)
    {
        for (int32 IX = 0; IX < Cells; ++IX)
        {
            const int32 A = IY * Row + IX;
            const int32 B = A + 1;
            const int32 C = A + Row;
            const int32 D = C + 1;

            Triangles.Append({ A, C, B, B, C, D });
        }
    }

    TerrainMesh->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, Colors,
        TArray<FProcMeshTangent>(), true);
}

void AProvingGroundTerrain::BuildRocks(FRandomStream& Random)
{
    // Lumpy low poly spheres, half buried
    const int32 Rings = 6;
    const int32 Segments = 10;

    TArray<FVector> Vertices;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<FLinearColor> Colors;
    TArray<int32> Triangles;

    for (int32 RockIndex = 0; RockIndex < RockCount; ++RockIndex)
    {
        const FVector2D Spot = GetRandomOpenPoint(Random);
        const float Radius = Random.FRandRange(RockSizeRange.X, RockSizeRange.Y);
        const FVector Scale(Radius, Radius * Random.FRandRange(0.6f, 1.f), Radius * Random.FRandRange(0.4f, 0.8f));
        const FRotator Rotation(Random.FRandRange(-10.f, 10.f), Random.FRandRange(0.f, 360.f), Random.FRandRange(-10.f, 10.f));
        const FVector Center(Spot.X, Spot.Y, GetHeightAt(Spot.X, Spot.Y) - Scale.Z * 0.3f);
        const FVector NoiseSeed(Random.FRandRange(0.f, 100.f), Random.FRandRange(0.f, 100.f), 0.f);
        const float Shade = Random.FRandRange(0.8f, 1.2f);
        const FLinearColor RockColor = FLinearColor(0.12f, 0.115f, 0.105f) * Shade;

        const int32 FirstVertex = Vertices.Num();

        for (int32 Ring = 0; Ring <= Rings; ++Ring)
        {
            const float Theta = PI * Ring / Rings;
            for (int32 Seg = 0; Seg <= Segments; ++Seg)
            {
                const float Phi = 2.f * PI * Seg / Segments;
                const FVector Dir(FMath::Sin(Theta) * FMath::Cos(Phi), FMath::Sin(Theta) * FMath::Sin(Phi), FMath::Cos(Theta));

                // Seam vertices use the same noise as the first column so the rock stays closed
                const FVector NoiseDir = (Seg == Segments)
                    ? FVector(FMath::Sin(Theta), 0.f, FMath::Cos(Theta))
                    : Dir;
                const float Bump = 1.f + 0.35f * FMath::PerlinNoise3D(NoiseDir * 1.7f + NoiseSeed);

                const FVector Local = Dir * Bump * Scale;
                Vertices.Add(Center + Rotation.RotateVector(Local));
                Normals.Add(FVector::ZeroVector);
                UVs.Add(FVector2D(static_cast<float>(Seg) / Segments, static_cast<float>(Ring) / Rings) * 2.f);
                // Mossy on top, bare rock below
                Colors.Add(FMath::Lerp(RockColor, FLinearColor(0.06f, 0.07f, 0.03f), FMath::Clamp(Dir.Z - 0.6f, 0.f, 0.4f)));
            }
        }

        const int32 Columns = Segments + 1;
        for (int32 Ring = 0; Ring < Rings; ++Ring)
        {
            for (int32 Seg = 0; Seg < Segments; ++Seg)
            {
                const int32 A = FirstVertex + Ring * Columns + Seg;
                const int32 B = A + 1;
                const int32 C = A + Columns;
                const int32 D = C + 1;

                Triangles.Append({ A, B, C, B, D, C });
            }
        }
    }

    // Smooth normals from the faces around each vertex
    for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
    {
        const FVector& V0 = Vertices[Triangles[Index]];
        const FVector& V1 = Vertices[Triangles[Index + 1]];
        const FVector& V2 = Vertices[Triangles[Index + 2]];
        // Clockwise winding, so this order points outwards
        const FVector FaceNormal = FVector::CrossProduct(V2 - V0, V1 - V0);

        Normals[Triangles[Index]] += FaceNormal;
        Normals[Triangles[Index + 1]] += FaceNormal;
        Normals[Triangles[Index + 2]] += FaceNormal;
    }
    for (FVector& Normal : Normals)
    {
        Normal = Normal.GetSafeNormal();
    }

    TerrainMesh->CreateMeshSection_LinearColor(1, Vertices, Triangles, Normals, UVs, Colors,
        TArray<FProcMeshTangent>(), true);
}

void AProvingGroundTerrain::ScatterProps(FRandomStream& Random)
{
    for (USceneComponent* Prop : PropComponents)
    {
        if (Prop)
        {
            Prop->DestroyComponent();
        }
    }
    PropComponents.Reset();

    TArray<UStaticMesh*> ValidMeshes;
    for (UStaticMesh* Mesh : PropMeshes)
    {
        if (Mesh)
        {
            ValidMeshes.Add(Mesh);
        }
    }
    if (ValidMeshes.Num() == 0)
    {
        return;
    }

    for (int32 Group = 0; Group < PropGroupCount; ++Group)
    {
        const FVector2D GroupCenter = GetRandomOpenPoint(Random);

        for (int32 Index = 0; Index < PropsPerGroup; ++Index)
        {
            const FVector2D Spot = GroupCenter + FVector2D(Random.FRandRange(-1500.f, 1500.f), Random.FRandRange(-1500.f, 1500.f));
            UStaticMesh* Mesh = ValidMeshes[Random.RandRange(0, ValidMeshes.Num() - 1)];

            // Sit on the ground and lean with it a little
            const FVector Normal = GetNormalAt(Spot.X, Spot.Y);
            const FQuat Tilt = FQuat::FindBetweenNormals(FVector::UpVector, FMath::Lerp(FVector::UpVector, Normal, 0.5f).GetSafeNormal());
            const FQuat Rotation = Tilt * FQuat(FVector::UpVector, Random.FRandRange(0.f, 2.f * PI));
            const FVector GroundPoint(Spot.X, Spot.Y, GetHeightAt(Spot.X, Spot.Y) - 10.f);

            // These meshes come without simple collision, so a box around the
            // bounds does the blocking for tanks and shells
            const FBox Bounds = Mesh->GetBoundingBox();

            UBoxComponent* Collider = NewObject<UBoxComponent>(this, NAME_None, RF_Transient);
            Collider->CreationMethod = EComponentCreationMethod::UserConstructionScript;
            Collider->SetBoxExtent(Bounds.GetExtent());
            Collider->SetCollisionProfileName(TEXT("BlockAll"));
            Collider->SetupAttachment(RootComponent);
            Collider->SetRelativeLocationAndRotation(GroundPoint + Rotation.RotateVector(Bounds.GetCenter()), Rotation);
            Collider->RegisterComponent();

            UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
            Prop->CreationMethod = EComponentCreationMethod::UserConstructionScript;
            Prop->SetStaticMesh(Mesh);
            Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Prop->SetupAttachment(Collider);
            Prop->SetRelativeLocation(-Bounds.GetCenter());
            Prop->RegisterComponent();

            PropComponents.Add(Collider);
            PropComponents.Add(Prop);
        }
    }
}

FVector2D AProvingGroundTerrain::GetRandomOpenPoint(FRandomStream& Random) const
{
    const float Limit = GetHalfSize() - BorderWidth;
    FVector2D Point = FVector2D::ZeroVector;

    // A few tries is plenty, the spawn circle is small compared to the map
    for (int32 Try = 0; Try < 10; ++Try)
    {
        Point = FVector2D(Random.FRandRange(-Limit, Limit), Random.FRandRange(-Limit, Limit));
        if (Point.Size() > FlatRadius * 1.5f)
        {
            break;
        }
    }
    return Point;
}

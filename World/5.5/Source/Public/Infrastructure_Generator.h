
#pragma once

#include "CoreMinimal.h"


// ============================================================================
// INFRASTRUCTURE TYPES
// ============================================================================

enum class EInfrastructureRoadType : uint8
{
    Highway,
    SecondaryRoad
};


enum class EInfrastructureStructureType : uint8
{
    Ground,
    Bridge,
    Tunnel
};


// ============================================================================
// INFRASTRUCTURE NODE
// ============================================================================

struct FInfrastructureNode
{
    // Canonical grid coordinates inside the periodic world.
    FIntPoint GridPosition = FIntPoint::ZeroValue;

    // World position in meters (canonical coordinates).
    FVector2D Position = FVector2D::ZeroVector;

    // Terrain elevation in Unreal centimeters.
    float TerrainHeight = 0.0f;

    // Indices of connected edges in the Edge array.
    TArray<int32> ConnectedEdges;
};


// ============================================================================
// INFRASTRUCTURE EDGE
// ============================================================================

struct FInfrastructureEdge
{
    // Indices into the Node array.
    int32 StartNodeIndex = INDEX_NONE;
    int32 EndNodeIndex = INDEX_NONE;

    // Number of world periods added to the end node position.
    // This allows edges to cross periodic world boundaries.
    FIntPoint PeriodOffset = FIntPoint::ZeroValue;

    EInfrastructureRoadType RoadType =
        EInfrastructureRoadType::SecondaryRoad;

    EInfrastructureStructureType StructureType =
        EInfrastructureStructureType::Ground;
};


// ============================================================================
// INFRASTRUCTURE GRID
// ============================================================================

struct FInfrastructureGrid
{
    // Number of cells along each world axis.
    int32 CellCount = 0;

    // Actual cell size.
    // WorldRepeatSize / CellCount ensures exact periodic alignment.
    double CellSize = 0.0;

    // Node array index for each cell.
    // INDEX_NONE represents an empty cell.
    TArray<int32> Cells;

    // Returns the linear array index of a grid coordinate.
    int32 GetCellIndex(
        int32 X,
        int32 Y
    ) const
    {
        if (X < 0 || Y < 0 ||
            X >= CellCount || Y >= CellCount)
        {
            return INDEX_NONE;
        }

        return Y * CellCount + X;
    }

    // Returns the node index stored in a cell.
    int32 GetNodeIndex(
        int32 X,
        int32 Y
    ) const
    {
        const int32 Index = GetCellIndex(X, Y);

        if (Index == INDEX_NONE || !Cells.IsValidIndex(Index))
        {
            return INDEX_NONE;
        }

        return Cells[Index];
    }

    // Resets the grid.
    void Reset()
    {
        CellCount = 0;
        CellSize = 0.0;
        Cells.Empty();
    }
};


// ============================================================================
// INFRASTRUCTURE CONFIGURATION
// ============================================================================

struct FInfrastructureConfig
{
    // Deterministic world seed.
    int32 WorldSeed = 12345;

    // Physical world repeat distance in meters.
    float WorldRepeatSize = 25600.0f;

    // Highway classification threshold.
    float HighwayThreshold = 0.2f;


    // ========================================================================
    // NODE GENERATION
    // ========================================================================

    // Requested grid cell size in meters.
    float NodeCellSize = 400.0f;

    // Probability of generating a node inside a cell.
    float NodeProbability = 0.85f;

    // Center of the generation area in world coordinates.
    FVector2D GenerationCenter =
        FVector2D(51200.0f, -25600.0f);

    // Generation radius in meters.
    // Rounded up to complete grid cells during generation.
    float GenerationRadius = 3000.0f;
};


// ============================================================================
// INFRASTRUCTURE NETWORK
// ============================================================================

class FInfrastructureNetwork
{
public:

    // All generated nodes.
    TArray<FInfrastructureNode> Nodes;

    // All generated edges.
    TArray<FInfrastructureEdge> Edges;

    // Network state.
    bool bIsValid = false;

    // Resets the network.
    void Reset()
    {
        Nodes.Empty();
        Edges.Empty();
        bIsValid = false;
    }
};


// ============================================================================
// INFRASTRUCTURE GENERATOR
// ============================================================================

class LANDSCAPE_PROJ_API FInfrastructure_Generator
{
public:

    FInfrastructure_Generator();

    ~FInfrastructure_Generator();


    // ========================================================================
    // INITIALIZATION
    // ========================================================================

    void Initialize(
        const FInfrastructureConfig& InConfig
    );


    // ========================================================================
    // NETWORK ACCESS
    // ========================================================================

    const FInfrastructureNetwork& GetNetwork() const;

    const FInfrastructureGrid& GetGrid() const;


    // ========================================================================
    // INFRASTRUCTURE_GRID
    // ========================================================================

    bool InitializeGrid();

    int32 GetGridCell(
        int32 X,
        int32 Y
    ) const;

    FIntPoint GetCanonicalGridPosition(
        int32 X,
        int32 Y
    ) const;

    FIntPoint GetGridPeriodOffset(
        int32 X,
        int32 Y
    ) const;

    FVector2D GetGridWorldPosition(
        int32 X,
        int32 Y
    ) const;


    // ========================================================================
    // INFRASTRUCTURE_NODES
    // ========================================================================

    bool GenerateNodes();

    int32 AddNode(
        const FIntPoint& GridPosition,
        const FVector2D& Position,
        float TerrainHeight
    );

    bool IsHighwayNode(
        int32 NodeIndex
    ) const;


    // ========================================================================
    // INFRASTRUCTURE_EDGES
    // ========================================================================

    bool GenerateEdges();

    bool AddEdge(
        int32 StartNodeIndex,
        int32 EndNodeIndex,
        const FIntPoint& PeriodOffset,
        EInfrastructureStructureType StructureType
    );

    bool HasEdge(
        int32 StartNodeIndex,
        int32 EndNodeIndex,
        const FIntPoint& PeriodOffset
    ) const;

    bool WouldEdgeIntersect(
        int32 StartNodeIndex,
        int32 EndNodeIndex,
        const FIntPoint& PeriodOffset
    ) const;


    // ========================================================================
    // INFRASTRUCTURE_GENERATION
    // ========================================================================

    bool GenerateInfrastructure();


    // ========================================================================
    // EDGE GEOMETRY
    // ========================================================================

    FVector2D GetEdgeStartPosition(
        int32 EdgeIndex
    ) const;

    FVector2D GetEdgeEndPosition(
        int32 EdgeIndex
    ) const;

    FVector2D GetEdgeDirection(
        int32 EdgeIndex
    ) const;

    float GetEdgeLength(
        int32 EdgeIndex
    ) const;


    // ========================================================================
    // INFRASTRUCTURE_VALIDATION
    // ========================================================================

    bool ValidateNetwork(
        FString& OutError
    ) const;


    // ========================================================================
    // STATE
    // ========================================================================

    bool IsInitialized() const;


private:

    // ========================================================================
    // CONFIGURATION
    // ========================================================================

    FInfrastructureConfig Config;


    // ========================================================================
    // GRID
    // ========================================================================

    FInfrastructureGrid Grid;


    // ========================================================================
    // NETWORK
    // ========================================================================

    FInfrastructureNetwork Network;


    // ========================================================================
    // STATE
    // ========================================================================

    bool bInitialized = false;
};

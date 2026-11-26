
#include "Infrastructure_Component.h"

#include "Infrastructure_Generator.h"
#include "TerrainConfig.h"
#include "Noise_Generator.h"

#include "DrawDebugHelpers.h"


// ============================================================================
// CONSTRUCTOR
// ============================================================================

UInfrastructure_Component::UInfrastructure_Component()
{
    PrimaryComponentTick.bCanEverTick = false;
}


// ============================================================================
// BEGIN PLAY
// ============================================================================

void UInfrastructure_Component::BeginPlay()
{
    Super::BeginPlay();
}


// ============================================================================
// END PLAY
// ============================================================================

void UInfrastructure_Component::EndPlay(
    const EEndPlayReason::Type EndPlayReason
)
{
    ResetInfrastructure();

    Super::EndPlay(EndPlayReason);
}


// ============================================================================
// INITIALIZATION
// ============================================================================

void UInfrastructure_Component::InitializeInfrastructure()
{
    ResetInfrastructure();


    // ========================================================================
    // CONFIGURATION
    // ========================================================================

    FInfrastructureConfig Config;

    Config.WorldSeed = WorldSeed;
    Config.WorldRepeatSize = TerrainConfig::WorldRepeatSize;
    Config.HighwayThreshold = HighwayThreshold;

    Config.NodeCellSize = NodeCellSize;
    Config.NodeProbability = NodeProbability;

    Config.GenerationCenter = GenerationCenter;
    Config.GenerationRadius = GenerationRadius;


    // ========================================================================
    // CREATE GENERATOR
    // ========================================================================

    Generator =
        MakeShared<FInfrastructure_Generator>();

    Generator->Initialize(Config);


    if (!Generator->IsInitialized())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure: Generator initialization failed.")
        );

        Generator.Reset();
        return;
    }


    // ========================================================================
    // UPDATE STATE
    // ========================================================================

    bInitialized = true;


    // ========================================================================
    // LOGGING
    // ========================================================================

    UE_LOG(
        LogTemp,
        Log,
        TEXT(
            "Infrastructure initialized. "
            "Nodes: %d | Edges: %d"
        ),
        GetInfrastructureNodeCount(),
        GetInfrastructureEdgeCount()
    );


    // ========================================================================
    // EVENT
    // ========================================================================

    OnInfrastructureInitialized.Broadcast(
        GetInfrastructureNodeCount(),
        GetInfrastructureEdgeCount()
    );


    // ========================================================================
    // DEBUG VISUALIZATION
    // ========================================================================

    if (bDrawDebugAfterGeneration)
    {
        DrawInfrastructureDebug();
    }
}


// ============================================================================
// RESET
// ============================================================================

void UInfrastructure_Component::ResetInfrastructure()
{
    Generator.Reset();

    bInitialized = false;
}


// ============================================================================
// INITIALIZATION STATE
// ============================================================================

bool UInfrastructure_Component::IsInfrastructureInitialized() const
{
    return bInitialized &&
        Generator.IsValid() &&
        Generator->IsInitialized();
}


// ============================================================================
// NETWORK INFORMATION
// ============================================================================

int32 UInfrastructure_Component::GetInfrastructureNodeCount() const
{
    if (!IsInfrastructureInitialized())
    {
        return 0;
    }

    return Generator->GetNetwork().Nodes.Num();
}


int32 UInfrastructure_Component::GetInfrastructureEdgeCount() const
{
    if (!IsInfrastructureInitialized())
    {
        return 0;
    }

    return Generator->GetNetwork().Edges.Num();
}


float UInfrastructure_Component::GetWorldRepeatSize() const
{
    return TerrainConfig::WorldRepeatSize;
}


int32 UInfrastructure_Component::GetInfrastructureSeed() const
{
    return WorldSeed;
}


// ============================================================================
// NODE ACCESS
// ============================================================================

bool UInfrastructure_Component::GetInfrastructureNode(
    int32 NodeIndex,
    FInfrastructureNodeData& OutNode
) const
{
    OutNode = FInfrastructureNodeData();

    if (!IsInfrastructureInitialized())
    {
        return false;
    }

    const FInfrastructureNetwork& Network =
        Generator->GetNetwork();

    if (!Network.Nodes.IsValidIndex(NodeIndex))
    {
        return false;
    }

    const FInfrastructureNode& Node =
        Network.Nodes[NodeIndex];


    // ========================================================================
    // COPY DATA
    // ========================================================================

    OutNode.NodeIndex = NodeIndex;
    OutNode.GridPosition = Node.GridPosition;
    OutNode.Position = Node.Position;
    OutNode.TerrainHeight = Node.TerrainHeight;
    OutNode.ConnectedEdgeCount = Node.ConnectedEdges.Num();

    return true;
}


// ============================================================================
// EDGE ACCESS
// ============================================================================

bool UInfrastructure_Component::GetInfrastructureEdge(
    int32 EdgeIndex,
    FInfrastructureEdgeData& OutEdge
) const
{
    OutEdge = FInfrastructureEdgeData();

    if (!IsInfrastructureInitialized())
    {
        return false;
    }

    const FInfrastructureNetwork& Network =
        Generator->GetNetwork();

    if (!Network.Edges.IsValidIndex(EdgeIndex))
    {
        return false;
    }

    const FInfrastructureEdge& Edge =
        Network.Edges[EdgeIndex];


    // ========================================================================
    // COPY DATA
    // ========================================================================

    OutEdge.EdgeIndex = EdgeIndex;

    OutEdge.StartNodeIndex =
        Edge.StartNodeIndex;

    OutEdge.EndNodeIndex =
        Edge.EndNodeIndex;

    OutEdge.PeriodOffset =
        Edge.PeriodOffset;

    OutEdge.RoadType =
        static_cast<uint8>(Edge.RoadType);

    OutEdge.StructureType =
        static_cast<uint8>(Edge.StructureType);

    return true;
}


// ============================================================================
// EDGE GEOMETRY
// ============================================================================

bool UInfrastructure_Component::GetInfrastructureEdgeGeometry(
    int32 EdgeIndex,
    FInfrastructureEdgeGeometry& OutGeometry
) const
{
    OutGeometry = FInfrastructureEdgeGeometry();

    if (!IsInfrastructureInitialized())
    {
        return false;
    }

    if (!Generator->GetNetwork().Edges.IsValidIndex(EdgeIndex))
    {
        return false;
    }


    // ========================================================================
    // GEOMETRY
    // ========================================================================

    OutGeometry.StartPosition =
        Generator->GetEdgeStartPosition(EdgeIndex);

    OutGeometry.EndPosition =
        Generator->GetEdgeEndPosition(EdgeIndex);

    OutGeometry.Direction =
        Generator->GetEdgeDirection(EdgeIndex);

    OutGeometry.Length =
        Generator->GetEdgeLength(EdgeIndex);

    OutGeometry.bIsValid = true;

    return true;
}


// ============================================================================
// DEBUG VISUALIZATION
// ============================================================================

void UInfrastructure_Component::DrawInfrastructureDebug()
{
    if (!IsInfrastructureInitialized())
    {
        return;
    }

    UWorld* World = GetWorld();

    if (!World)
    {
        return;
    }

    const FInfrastructureNetwork& Network =
        Generator->GetNetwork();


    // ========================================================================
    // PERIODIC WORLD POSITION
    // ========================================================================

    const double Repeat =
        TerrainConfig::WorldRepeatSize;

    const auto GetNearestPeriodicPosition =
        [Repeat](double Position, double Reference) -> double
        {
            const double PeriodOffset =
                FMath::FloorToDouble(
                    (Reference - Position) / Repeat + 0.5
                );

            return Position + PeriodOffset * Repeat;
        };


    // ========================================================================
    // DRAW NODES
    // ========================================================================

    if (bDrawNodes)
    {
        for (int32 NodeIndex = 0;
            NodeIndex < Network.Nodes.Num();
            ++NodeIndex)
        {
            const FInfrastructureNode& Node =
                Network.Nodes[NodeIndex];

            const bool bIsHighway =
                Generator->IsHighwayNode(NodeIndex);

            const FColor NodeColor =
                bIsHighway
                ? FColor::Red
                : FColor::Blue;


            // ================================================================
            // MAP CANONICAL POSITION TO NEAREST WORLD COPY
            // ================================================================

            const double RenderX =
                GetNearestPeriodicPosition(
                    Node.Position.X,
                    GenerationCenter.X
                );

            const double RenderY =
                GetNearestPeriodicPosition(
                    Node.Position.Y,
                    GenerationCenter.Y
                );


            // ================================================================
            // UNREAL WORLD POSITION
            // ================================================================

            const FVector WorldPosition(
                RenderX * 100.0,
                RenderY * 100.0,
                Node.TerrainHeight + 100.0f
            );


            DrawDebugPoint(
                World,
                WorldPosition,
                10.0f,
                NodeColor,
                true,
                1000.0f,
                0
            );
        }
    }

    // ========================================================================
    // DRAW EDGES
    // ========================================================================

    if (bDrawEdges)
    {
        for (int32 EdgeIndex = 0;
            EdgeIndex < Network.Edges.Num();
            ++EdgeIndex)
        {
            const FInfrastructureEdge& Edge =
                Network.Edges[EdgeIndex];


            // ================================================================
            // EDGE POSITIONS
            // ================================================================

            const FVector2D StartPosition =
                Generator->GetEdgeStartPosition(EdgeIndex);

            const FVector2D EndPosition =
                Generator->GetEdgeEndPosition(EdgeIndex);


            // ================================================================
            // MAP START TO NEAREST WORLD COPY
            // ================================================================

            const FVector2D RenderStart(
                GetNearestPeriodicPosition(
                    StartPosition.X,
                    GenerationCenter.X
                ),
                GetNearestPeriodicPosition(
                    StartPosition.Y,
                    GenerationCenter.Y
                )
            );


            // ================================================================
            // PRESERVE EDGE PERIODIC OFFSET
            // ================================================================

            const FVector2D EdgeDelta =
                EndPosition - StartPosition;

            const FVector2D RenderEnd =
                RenderStart + EdgeDelta;


            // ================================================================
            // TERRAIN HEIGHT
            // ================================================================

            const float StartHeight =
                FNoise_Generator::GetHeight(
                    RenderStart.X * 100.0,
                    RenderStart.Y * 100.0
                );

            const float EndHeight =
                FNoise_Generator::GetHeight(
                    RenderEnd.X * 100.0,
                    RenderEnd.Y * 100.0
                );


            // ================================================================
            // EDGE COLOR
            // ================================================================

            const FColor EdgeColor =
                Edge.RoadType == EInfrastructureRoadType::Highway
                ? FColor::Red
                : FColor::Blue;


            // ================================================================
            // DRAW LINE
            // ================================================================

            DrawDebugLine(
                World,

                FVector(
                    RenderStart.X * 100.0,
                    RenderStart.Y * 100.0,
                    StartHeight + 100.0f
                ),

                FVector(
                    RenderEnd.X * 100.0,
                    RenderEnd.Y * 100.0,
                    EndHeight + 100.0f
                ),

                EdgeColor,
                true,
                1000.0f,
                0,
                10.0f
            );
        }
    }
}


// ============================================================================
// VALIDATION
// ============================================================================

bool UInfrastructure_Component::ValidateInfrastructure(
    FString& OutError
) const
{
    OutError.Empty();

    if (!IsInfrastructureInitialized())
    {
        OutError =
            TEXT("Infrastructure is not initialized.");

        return false;
    }


    // ========================================================================
    // GENERATOR VALIDATION
    // ========================================================================

    const bool bValid =
        Generator->ValidateNetwork(OutError);


    // ========================================================================
    // LOGGING
    // ========================================================================

    if (bValid)
    {
        UE_LOG(
            LogTemp,
            Log,
            TEXT("Infrastructure validation successful.")
        );
    }
    else
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure validation failed: %s"),
            *OutError
        );
    }

    return bValid;
}

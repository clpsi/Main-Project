
#include "Infrastructure_Generator.h"

#include "TerrainConfig.h"
#include "Noise_Generator.h"


// ============================================================================
// CONSTRUCTOR
// ============================================================================

FInfrastructure_Generator::FInfrastructure_Generator()
{
}


// ============================================================================
// DESTRUCTOR
// ============================================================================

FInfrastructure_Generator::~FInfrastructure_Generator()
{
}


// ============================================================================
// NETWORK ACCESS
// ============================================================================

const FInfrastructureNetwork&
FInfrastructure_Generator::GetNetwork() const
{
    return Network;
}


// ============================================================================
// INITIALIZATION STATE
// ============================================================================

bool FInfrastructure_Generator::IsInitialized() const
{
    return bInitialized;
}


// ============================================================================
// NETWORK VALIDATION
// ============================================================================

bool FInfrastructure_Generator::ValidateNetwork(
    FString& OutError
) const
{
    OutError.Empty();

    if (!bInitialized)
    {
        OutError = TEXT("Infrastructure is not initialized.");
        return false;
    }

    if (!Network.bIsValid)
    {
        OutError = TEXT("Infrastructure network is invalid.");
        return false;
    }

    for (const FInfrastructureNode& Node : Network.Nodes)
    {
        if (!FMath::IsFinite(Node.Position.X) ||
            !FMath::IsFinite(Node.Position.Y) ||
            !FMath::IsFinite(Node.TerrainHeight))
        {
            OutError = TEXT("Invalid node data detected.");
            return false;
        }

        for (const int32 EdgeIndex : Node.ConnectedEdges)
        {
            if (!Network.Edges.IsValidIndex(EdgeIndex))
            {
                OutError = TEXT("Invalid connected edge index.");
                return false;
            }
        }
    }

    for (const FInfrastructureEdge& Edge : Network.Edges)
    {
        if (!Network.Nodes.IsValidIndex(Edge.StartNodeIndex) ||
            !Network.Nodes.IsValidIndex(Edge.EndNodeIndex))
        {
            OutError = TEXT("Invalid edge node reference.");
            return false;
        }
    }

    return true;
}


// ============================================================================
// INITIALIZATION
// ============================================================================

void FInfrastructure_Generator::Initialize(
    const FInfrastructureConfig& InConfig
)
{
    // ========================================================================
    // RESET
    // ========================================================================

    Network.Reset();
    Grid.Reset();

    bInitialized = false;


    // ========================================================================
    // CONFIGURATION
    // ========================================================================

    Config = InConfig;

    Config.WorldRepeatSize =
        TerrainConfig::WorldRepeatSize;


    // ========================================================================
    // VALIDATION
    // ========================================================================

    if (!FMath::IsFinite(Config.WorldRepeatSize) ||
        Config.WorldRepeatSize <= 0.0f ||
        !FMath::IsFinite(Config.NodeCellSize) ||
        Config.NodeCellSize <= 0.0f ||
        !FMath::IsFinite(Config.NodeProbability) ||
        !FMath::IsFinite(Config.GenerationRadius) ||
        Config.GenerationRadius <= 0.0f ||
        !FMath::IsFinite(Config.GenerationCenter.X) ||
        !FMath::IsFinite(Config.GenerationCenter.Y))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure: Invalid configuration.")
        );

        return;
    }

    Config.NodeProbability =
        FMath::Clamp(
            Config.NodeProbability,
            0.0f,
            1.0f
        );

    Config.HighwayThreshold =
        FMath::Clamp(
            Config.HighwayThreshold,
            0.0f,
            1.0f
        );


    // ========================================================================
    // NOISE INITIALIZATION
    // ========================================================================

    FNoise_Generator::Initialize(
        Config.WorldSeed
    );


    // ========================================================================
    // GRID INITIALIZATION
    // ========================================================================

    if (!InitializeGrid())
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure: Grid initialization failed.")
        );

        return;
    }


    // ========================================================================
    // INITIALIZATION COMPLETE
    // ========================================================================

    bInitialized = true;
    Network.bIsValid = true;


    if (!GenerateInfrastructure())
    {
        Network.Reset();
        Grid.Reset();

        bInitialized = false;

        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure generation failed.")
        );

        return;
    }
}

namespace InfrastructurePrivate
{
    // Deterministic 64-bit hash.
    // Independent of generation order and global random state.
    static uint64 Hash64(uint64 Value)
    {
        Value ^= Value >> 30;
        Value *= 0xBF58476D1CE4E5B9ULL;

        Value ^= Value >> 27;
        Value *= 0x94D049BB133111EBULL;

        Value ^= Value >> 31;

        return Value;
    }


    // Converts a hash into a deterministic value in [0,1).
    static double HashToUnitFloat(uint64 Hash)
    {
        return static_cast<double>(Hash >> 11)
            / 9007199254740992.0;
    }


    // Returns the shortest signed distance between two
    // positions in a periodic world.
    static double GetPeriodicDelta(
        double Delta,
        double Repeat
    )
    {
        return Delta -
            FMath::FloorToDouble(
                Delta / Repeat + 0.5
            ) * Repeat;
    }

    // ========================================================================
    // SEGMENT INTERSECTION
    // ========================================================================

    // Checks whether two line segments intersect properly.
    // Shared endpoints are not considered intersections.

    static bool SegmentsIntersect(
        const FVector2D& A,
        const FVector2D& B,
        const FVector2D& C,
        const FVector2D& D
    )
    {
        const auto Cross =
            [](const FVector2D& P,
                const FVector2D& Q,
                const FVector2D& R) -> double
            {
                return
                    (Q.X - P.X) * (R.Y - P.Y) -
                    (Q.Y - P.Y) * (R.X - P.X);
            };

        constexpr double Epsilon = 0.0001;

        const double O1 = Cross(A, B, C);
        const double O2 = Cross(A, B, D);
        const double O3 = Cross(C, D, A);
        const double O4 = Cross(C, D, B);

        return
            ((O1 > Epsilon && O2 < -Epsilon) ||
                (O1 < -Epsilon && O2 > Epsilon))
            &&
            ((O3 > Epsilon && O4 < -Epsilon) ||
                (O3 < -Epsilon && O4 > Epsilon));
    }
}


// ============================================================================
// INFRASTRUCTURE_GRID
// ============================================================================


// ============================================================================
// GRID INITIALIZATION
// ============================================================================

bool FInfrastructure_Generator::InitializeGrid()
{
    Grid.Reset();

    const double Repeat =
        static_cast<double>(Config.WorldRepeatSize);

    const double RequestedCellSize =
        static_cast<double>(Config.NodeCellSize);

    if (!FMath::IsFinite(Repeat) ||
        Repeat <= 0.0 ||
        !FMath::IsFinite(RequestedCellSize) ||
        RequestedCellSize <= 0.0)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure: Invalid grid configuration.")
        );

        return false;
    }


    // ========================================================================
    // GRID DIMENSIONS
    // ========================================================================

    // Round the number of cells upwards.
    // This guarantees that the actual cell size never exceeds the requested
    // cell size.

    const double CellCountDouble =
        FMath::CeilToDouble(
            Repeat / RequestedCellSize
        );

    if (!FMath::IsFinite(CellCountDouble) ||
        CellCountDouble < 1.0 ||
        CellCountDouble > MAX_int32)
    {
        return false;
    }

    Grid.CellCount =
        static_cast<int32>(CellCountDouble);


    // ========================================================================
    // EFFECTIVE CELL SIZE
    // ========================================================================

    // Exact periodic alignment:
    //
    // CellSize = WorldRepeatSize / CellCount
    //
    // This prevents gaps or overlaps at periodic boundaries.

    Grid.CellSize =
        Repeat / Grid.CellCount;


    // ========================================================================
    // CELL STORAGE
    // ========================================================================

    const int64 TotalCells =
        static_cast<int64>(Grid.CellCount) *
        Grid.CellCount;

    if (TotalCells > MAX_int32)
    {
        Grid.Reset();
        return false;
    }

    Grid.Cells.Init(
        INDEX_NONE,
        static_cast<int32>(TotalCells)
    );


    UE_LOG(
        LogTemp,
        Log,
        TEXT(
            "Infrastructure: Grid initialized. "
            "Cells: %d x %d | CellSize: %.3f | Repeat: %.3f"
        ),
        Grid.CellCount,
        Grid.CellCount,
        Grid.CellSize,
        Repeat
    );

    return true;
}


// ============================================================================
// GRID CELL ACCESS
// ============================================================================

int32 FInfrastructure_Generator::GetGridCell(
    int32 X,
    int32 Y
) const
{
    return Grid.GetNodeIndex(X, Y);
}


// ============================================================================
// CANONICAL GRID POSITION
// ============================================================================

FIntPoint FInfrastructure_Generator::GetCanonicalGridPosition(
    int32 X,
    int32 Y
) const
{
    if (Grid.CellCount <= 0)
    {
        return FIntPoint::ZeroValue;
    }

    // Correct modulo operation for negative coordinates.
    //
    // Example:
    // -1 % 64 = -1
    // Canonical result = 63

    const auto PositiveModulo =
        [this](int32 Value) -> int32
        {
            const int32 Result =
                Value % Grid.CellCount;

            return Result < 0
                ? Result + Grid.CellCount
                : Result;
        };

    return FIntPoint(
        PositiveModulo(X),
        PositiveModulo(Y)
    );
}


// ============================================================================
// GRID PERIOD OFFSET
// ============================================================================

FIntPoint FInfrastructure_Generator::GetGridPeriodOffset(
    int32 X,
    int32 Y
) const
{
    if (Grid.CellCount <= 0)
    {
        return FIntPoint::ZeroValue;
    }

    // The original grid coordinate is decomposed into:
    //
    // Original = Canonical + PeriodOffset * CellCount

    const FIntPoint Canonical =
        GetCanonicalGridPosition(X, Y);

    return FIntPoint(
        (X - Canonical.X) / Grid.CellCount,
        (Y - Canonical.Y) / Grid.CellCount
    );
}


// ============================================================================
// GRID WORLD POSITION
// ============================================================================

FVector2D FInfrastructure_Generator::GetGridWorldPosition(
    int32 X,
    int32 Y
) const
{
    if (Grid.CellCount <= 0 ||
        Grid.CellSize <= 0.0)
    {
        return FVector2D::ZeroVector;
    }

    const FIntPoint Canonical =
        GetCanonicalGridPosition(X, Y);

    return FVector2D(
        Canonical.X * Grid.CellSize,
        Canonical.Y * Grid.CellSize
    );
}



int32 FInfrastructure_Generator::AddNode(
    const FIntPoint& GridPosition,
    const FVector2D& Position,
    float TerrainHeight
)
{
    if (!bInitialized)
    {
        return INDEX_NONE;
    }

    if (GridPosition.X < 0 ||
        GridPosition.Y < 0 ||
        GridPosition.X >= Grid.CellCount ||
        GridPosition.Y >= Grid.CellCount)
    {
        return INDEX_NONE;
    }

    if (!FMath::IsFinite(Position.X) ||
        !FMath::IsFinite(Position.Y) ||
        !FMath::IsFinite(TerrainHeight))
    {
        return INDEX_NONE;
    }


    // ========================================================================
    // CELL ACCESS
    // ========================================================================

    const int32 CellIndex =
        Grid.GetCellIndex(
            GridPosition.X,
            GridPosition.Y
        );

    if (CellIndex == INDEX_NONE)
    {
        return INDEX_NONE;
    }

    // One cell can contain exactly one node.
    if (Grid.Cells[CellIndex] != INDEX_NONE)
    {
        return INDEX_NONE;
    }


    // ========================================================================
    // CREATE NODE
    // ========================================================================

    FInfrastructureNode NewNode;

    NewNode.GridPosition = GridPosition;
    NewNode.Position = Position;
    NewNode.TerrainHeight = TerrainHeight;


    // ========================================================================
    // INSERT NODE
    // ========================================================================

    const int32 NodeIndex =
        Network.Nodes.Add(
            MoveTemp(NewNode)
        );


    // ========================================================================
    // REGISTER IN GRID
    // ========================================================================

    Grid.Cells[CellIndex] = NodeIndex;

    return NodeIndex;
}


bool FInfrastructure_Generator::GenerateNodes()
{
    if (!bInitialized ||
        Grid.CellCount <= 0 ||
        Grid.CellSize <= 0.0)
    {
        return false;
    }


    // ========================================================================
    // VALIDATION
    // ========================================================================

    if (!FMath::IsFinite(Config.GenerationCenter.X) ||
        !FMath::IsFinite(Config.GenerationCenter.Y) ||
        !FMath::IsFinite(Config.GenerationRadius) ||
        Config.GenerationRadius <= 0.0f ||
        !FMath::IsFinite(Config.NodeProbability))
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("Infrastructure: Invalid node generation configuration.")
        );

        return false;
    }


    // ========================================================================
    // RESET
    // ========================================================================

    Network.Nodes.Empty();
    Network.Edges.Empty();

    Grid.Cells.Init(
        INDEX_NONE,
        Grid.CellCount * Grid.CellCount
    );


    // ========================================================================
    // WORLD PARAMETERS
    // ========================================================================

    const double Repeat =
        static_cast<double>(Config.WorldRepeatSize);

    const double CellSize =
        Grid.CellSize;

    const double Radius =
        static_cast<double>(Config.GenerationRadius);

    const double Probability =
        FMath::Clamp(
            static_cast<double>(Config.NodeProbability),
            0.0,
            1.0
        );

    const FVector2D Center =
        Config.GenerationCenter;


    // ========================================================================
    // ROUNDED SEARCH RADIUS
    // ========================================================================

    // Round the search radius upwards to complete grid cells.
    //
    // The original GenerationRadius remains the actual inclusion boundary.
    // The rounded radius is only used for the broad-phase cell search.

    const double RoundedSearchRadius =
        FMath::CeilToDouble(
            Radius / CellSize
        ) * CellSize;

    const double HalfCellDiagonal =
        CellSize * FMath::Sqrt(2.0) * 0.5;


    // ========================================================================
    // HASH DOMAINS
    // ========================================================================

    constexpr uint64 SelectionDomain =
        0x4E4F44455F53454CULL;

    constexpr uint64 PositionXDomain =
        0x4E4F44455F504F58ULL;

    constexpr uint64 PositionYDomain =
        0x4E4F44455F504F59ULL;


    // ========================================================================
    // WORLD SEED
    // ========================================================================

    const uint64 Seed =
        InfrastructurePrivate::Hash64(
            static_cast<uint32>(Config.WorldSeed)
        );


    // ========================================================================
    // GENERATE NODES
    // ========================================================================

    for (int32 GridY = 0;
        GridY < Grid.CellCount;
        ++GridY)
    {
        for (int32 GridX = 0;
            GridX < Grid.CellCount;
            ++GridX)
        {
            // ================================================================
            // CANONICAL CELL IDENTITY
            // ================================================================

            const uint64 CellCoordinates =
                (static_cast<uint64>(
                    static_cast<uint32>(GridX)
                    ) << 32)
                |
                static_cast<uint32>(GridY);


            // ================================================================
            // DETERMINISTIC NODE SELECTION
            // ================================================================

            const uint64 SelectionHash =
                InfrastructurePrivate::Hash64(
                    Seed ^
                    CellCoordinates ^
                    SelectionDomain
                );

            const double SelectionValue =
                InfrastructurePrivate::HashToUnitFloat(
                    SelectionHash
                );

            if (SelectionValue >= Probability)
            {
                continue;
            }


            // ================================================================
            // DETERMINISTIC POSITION
            // ================================================================

            const uint64 PositionXHash =
                InfrastructurePrivate::Hash64(
                    SelectionHash ^ PositionXDomain
                );

            const uint64 PositionYHash =
                InfrastructurePrivate::Hash64(
                    SelectionHash ^ PositionYDomain
                );

            const double RandomX =
                InfrastructurePrivate::HashToUnitFloat(
                    PositionXHash
                );

            const double RandomY =
                InfrastructurePrivate::HashToUnitFloat(
                    PositionYHash
                );


            // ================================================================
            // CANONICAL WORLD POSITION
            // ================================================================

            // The grid never moves.
            // Random positions are generated inside their canonical cells.

            const double WorldX =
                (GridX + RandomX) * CellSize;

            const double WorldY =
                (GridY + RandomY) * CellSize;

            const FVector2D Position(
                WorldX,
                WorldY
            );


            // ================================================================
            // PERIODIC DISTANCE
            // ================================================================

            // GenerationCenter is the actual center of the generation area.
            //
            // For every canonical position, calculate the shortest periodic
            // distance to the center.
            //
            // This supports positive and negative center coordinates and
            // generation across all periodic world boundaries.

            const double DeltaX =
                InfrastructurePrivate::GetPeriodicDelta(
                    WorldX - Center.X,
                    Repeat
                );

            const double DeltaY =
                InfrastructurePrivate::GetPeriodicDelta(
                    WorldY - Center.Y,
                    Repeat
                );

            const double DistanceSquared =
                DeltaX * DeltaX +
                DeltaY * DeltaY;


            // ================================================================
            // BROAD-PHASE CELL REJECTION
            // ================================================================

            // A cell can be rejected when even its nearest possible point
            // lies outside the rounded search radius.

            const double CellCenterX =
                (GridX + 0.5) * CellSize;

            const double CellCenterY =
                (GridY + 0.5) * CellSize;

            const double CellDeltaX =
                InfrastructurePrivate::GetPeriodicDelta(
                    CellCenterX - Center.X,
                    Repeat
                );

            const double CellDeltaY =
                InfrastructurePrivate::GetPeriodicDelta(
                    CellCenterY - Center.Y,
                    Repeat
                );

            const double CellCenterDistanceSquared =
                CellDeltaX * CellDeltaX +
                CellDeltaY * CellDeltaY;

            const double BroadPhaseRadius =
                RoundedSearchRadius + HalfCellDiagonal;

            if (CellCenterDistanceSquared >
                BroadPhaseRadius * BroadPhaseRadius)
            {
                continue;
            }


            // ================================================================
            // EXACT CIRCLE INCLUSION
            // ================================================================

            // The original, unrounded radius decides whether a node
            // is actually generated.

            if (DistanceSquared > Radius * Radius)
            {
                continue;
            }


            // ================================================================
            // TERRAIN HEIGHT
            // ================================================================

            const float TerrainHeight =
                FNoise_Generator::GetHeight(
                    Position.X * 100.0f,
                    Position.Y * 100.0f
                );


            // ================================================================
            // CREATE NODE
            // ================================================================

            const int32 NodeIndex =
                AddNode(
                    FIntPoint(GridX, GridY),
                    Position,
                    TerrainHeight
                );

            if (NodeIndex == INDEX_NONE)
            {
                UE_LOG(
                    LogTemp,
                    Error,
                    TEXT(
                        "Infrastructure: Failed to create node "
                        "at grid position (%d, %d)."
                    ),
                    GridX,
                    GridY
                );

                return false;
            }
        }
    }


    // ========================================================================
    // GENERATION COMPLETE
    // ========================================================================

    UE_LOG(
        LogTemp,
        Log,
        TEXT(
            "Infrastructure: Node generation complete. "
            "Nodes: %d | Center: (%.1f, %.1f) | "
            "Radius: %.1f | Rounded Search Radius: %.1f"
        ),
        Network.Nodes.Num(),
        Center.X,
        Center.Y,
        Radius,
        RoundedSearchRadius
    );

    return true;
}


bool FInfrastructure_Generator::IsHighwayNode(
    int32 NodeIndex
) const
{
    if (!bInitialized ||
        !Network.Nodes.IsValidIndex(NodeIndex))
    {
        return false;
    }

    const FInfrastructureNode& Node =
        Network.Nodes[NodeIndex];

    const float NormalizedHeight =
        FNoise_Generator::NormalizeHeight(
            Node.TerrainHeight
        );

    return NormalizedHeight < Config.HighwayThreshold;
}

// ============================================================================
// ADD EDGE
// ============================================================================

bool FInfrastructure_Generator::AddEdge(
    int32 StartNodeIndex,
    int32 EndNodeIndex,
    const FIntPoint& PeriodOffset,
    EInfrastructureStructureType StructureType
)
{
    if (!bInitialized ||
        !Network.Nodes.IsValidIndex(StartNodeIndex) ||
        !Network.Nodes.IsValidIndex(EndNodeIndex) ||
        StartNodeIndex == EndNodeIndex)
    {
        return false;
    }


    // ========================================================================
    // DUPLICATE CHECK
    // ========================================================================

    if (HasEdge(
        StartNodeIndex,
        EndNodeIndex,
        PeriodOffset))
    {
        return false;
    }


    // ========================================================================
    // INTERSECTION CHECK
    // ========================================================================

    if (WouldEdgeIntersect(
        StartNodeIndex,
        EndNodeIndex,
        PeriodOffset))
    {
        return false;
    }


    // ========================================================================
    // ROAD CLASSIFICATION
    // ========================================================================

    const bool bStartHighway =
        IsHighwayNode(StartNodeIndex);

    const bool bEndHighway =
        IsHighwayNode(EndNodeIndex);

    const EInfrastructureRoadType RoadType =
        (bStartHighway && bEndHighway)
        ? EInfrastructureRoadType::Highway
        : EInfrastructureRoadType::SecondaryRoad;


    // ========================================================================
    // CREATE EDGE
    // ========================================================================

    FInfrastructureEdge NewEdge;

    NewEdge.StartNodeIndex = StartNodeIndex;
    NewEdge.EndNodeIndex = EndNodeIndex;
    NewEdge.PeriodOffset = PeriodOffset;
    NewEdge.RoadType = RoadType;
    NewEdge.StructureType = StructureType;


    // ========================================================================
    // INSERT EDGE
    // ========================================================================

    const int32 EdgeIndex =
        Network.Edges.Add(
            MoveTemp(NewEdge)
        );


    // ========================================================================
    // REGISTER NODE CONNECTIONS
    // ========================================================================

    Network.Nodes[StartNodeIndex].ConnectedEdges.Add(
        EdgeIndex
    );

    Network.Nodes[EndNodeIndex].ConnectedEdges.Add(
        EdgeIndex
    );

    return true;
}

// ============================================================================
// EDGE EXISTENCE
// ============================================================================

bool FInfrastructure_Generator::HasEdge(
    int32 StartNodeIndex,
    int32 EndNodeIndex,
    const FIntPoint& PeriodOffset
) const
{
    for (const FInfrastructureEdge& Edge : Network.Edges)
    {
        const bool bSameDirection =
            Edge.StartNodeIndex == StartNodeIndex &&
            Edge.EndNodeIndex == EndNodeIndex &&
            Edge.PeriodOffset == PeriodOffset;

        const bool bOppositeDirection =
            Edge.StartNodeIndex == EndNodeIndex &&
            Edge.EndNodeIndex == StartNodeIndex &&
            Edge.PeriodOffset == FIntPoint(-PeriodOffset.X, -PeriodOffset.Y);

        if (bSameDirection || bOppositeDirection)
        {
            return true;
        }
    }

    return false;
}

// ============================================================================
// EDGE INTERSECTION
// ============================================================================

bool FInfrastructure_Generator::WouldEdgeIntersect(
    int32 StartNodeIndex,
    int32 EndNodeIndex,
    const FIntPoint& PeriodOffset
) const
{
    if (!Network.Nodes.IsValidIndex(StartNodeIndex) ||
        !Network.Nodes.IsValidIndex(EndNodeIndex))
    {
        return true;
    }

    const double Repeat =
        Config.WorldRepeatSize;


    // ========================================================================
    // CANDIDATE GEOMETRY
    // ========================================================================

    const FVector2D CandidateStart =
        Network.Nodes[StartNodeIndex].Position;

    const FVector2D CandidateEnd(
        Network.Nodes[EndNodeIndex].Position.X +
        PeriodOffset.X * Repeat,

        Network.Nodes[EndNodeIndex].Position.Y +
        PeriodOffset.Y * Repeat
    );


    // ========================================================================
    // EXISTING EDGES
    // ========================================================================

    for (int32 EdgeIndex = 0;
        EdgeIndex < Network.Edges.Num();
        ++EdgeIndex)
    {
        const FInfrastructureEdge& Existing =
            Network.Edges[EdgeIndex];


        // Edges sharing a logical endpoint are allowed to meet.
        // This prevents ordinary road junctions from being rejected.

        if (Existing.StartNodeIndex == StartNodeIndex ||
            Existing.EndNodeIndex == StartNodeIndex ||
            Existing.StartNodeIndex == EndNodeIndex ||
            Existing.EndNodeIndex == EndNodeIndex)
        {
            continue;
        }


        const FVector2D ExistingStart =
            GetEdgeStartPosition(EdgeIndex);

        const FVector2D ExistingEnd =
            GetEdgeEndPosition(EdgeIndex);


        // ====================================================================
        // PERIODIC COPIES
        // ====================================================================

        // Check neighboring periodic copies as well.
        // All generated edges are at most one grid cell diagonal long.

        for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
        {
            for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
            {
                const FVector2D Translation(
                    OffsetX * Repeat,
                    OffsetY * Repeat
                );

                const FVector2D TranslatedStart =
                    ExistingStart + Translation;

                const FVector2D TranslatedEnd =
                    ExistingEnd + Translation;


                // ============================================================
                // INTERSECTION
                // ============================================================

                if (InfrastructurePrivate::SegmentsIntersect(
                    CandidateStart,
                    CandidateEnd,
                    TranslatedStart,
                    TranslatedEnd))
                {
                    return true;
                }
            }
        }
    }

    return false;
}

// ============================================================================
// EDGE GENERATION
// ============================================================================

bool FInfrastructure_Generator::GenerateEdges()
{
    if (!bInitialized ||
        Grid.CellCount <= 0 ||
        Grid.Cells.Num() != Grid.CellCount * Grid.CellCount)
    {
        return false;
    }


    // ========================================================================
    // RESET EDGES
    // ========================================================================

    Network.Edges.Empty();

    for (FInfrastructureNode& Node : Network.Nodes)
    {
        Node.ConnectedEdges.Empty();
    }


    // ========================================================================
    // NEIGHBOR RESOLUTION
    // ========================================================================

    // Raw grid coordinates may lie outside the canonical world.
    //
    // Canonical coordinates identify the actual stored nodes.
    // The difference between their period offsets determines the
    // relative offset required by the edge.

    const auto BuildCandidate =
        [this](
            int32 RawStartX,
            int32 RawStartY,
            int32 RawEndX,
            int32 RawEndY,
            int32& OutStartNode,
            int32& OutEndNode,
            FIntPoint& OutPeriodOffset
            ) -> bool
        {
            const FIntPoint StartCanonical =
                GetCanonicalGridPosition(
                    RawStartX,
                    RawStartY
                );

            const FIntPoint EndCanonical =
                GetCanonicalGridPosition(
                    RawEndX,
                    RawEndY
                );

            OutStartNode =
                GetGridCell(
                    StartCanonical.X,
                    StartCanonical.Y
                );

            OutEndNode =
                GetGridCell(
                    EndCanonical.X,
                    EndCanonical.Y
                );

            // Empty cells must never be skipped.

            if (OutStartNode == INDEX_NONE ||
                OutEndNode == INDEX_NONE ||
                OutStartNode == OutEndNode)
            {
                return false;
            }

            const FIntPoint StartOffset =
                GetGridPeriodOffset(
                    RawStartX,
                    RawStartY
                );

            const FIntPoint EndOffset =
                GetGridPeriodOffset(
                    RawEndX,
                    RawEndY
                );

            OutPeriodOffset = FIntPoint(
                EndOffset.X - StartOffset.X,
                EndOffset.Y - StartOffset.Y
            );

            return true;
        };


    // ========================================================================
    // CARDINAL CONNECTIONS
    // ========================================================================

    // Every horizontal and vertical connection is considered exactly once.
    //
    // East and North are sufficient because the opposite directions
    // are automatically covered by the neighboring cells.

    for (int32 Y = 0; Y < Grid.CellCount; ++Y)
    {
        for (int32 X = 0; X < Grid.CellCount; ++X)
        {
            const int32 Directions[2][2] =
            {
                { 1, 0 },   // East
                { 0, 1 }    // North
            };

            for (int32 Direction = 0;
                Direction < 2;
                ++Direction)
            {
                int32 StartNode = INDEX_NONE;
                int32 EndNode = INDEX_NONE;

                FIntPoint PeriodOffset =
                    FIntPoint::ZeroValue;

                if (!BuildCandidate(
                    X,
                    Y,
                    X + Directions[Direction][0],
                    Y + Directions[Direction][1],
                    StartNode,
                    EndNode,
                    PeriodOffset))
                {
                    continue;
                }

                AddEdge(
                    StartNode,
                    EndNode,
                    PeriodOffset,
                    EInfrastructureStructureType::Ground
                );
            }
        }
    }


    // ========================================================================
    // DIAGONAL CONNECTIONS
    // ========================================================================

    // Each grid square has two possible diagonals.
    //
    // We select at most one to prevent X-shaped road crossings.
    //
    // If the preferred diagonal intersects an existing road,
    // we attempt the alternative.

    for (int32 Y = 0; Y < Grid.CellCount; ++Y)
    {
        for (int32 X = 0; X < Grid.CellCount; ++X)
        {
            // ================================================================
            // DIAGONAL A: SOUTH-WEST TO NORTH-EAST
            // ================================================================

            int32 AStart = INDEX_NONE;
            int32 AEnd = INDEX_NONE;

            FIntPoint AOffset =
                FIntPoint::ZeroValue;

            const bool bAValid =
                BuildCandidate(
                    X,
                    Y,
                    X + 1,
                    Y + 1,
                    AStart,
                    AEnd,
                    AOffset
                );


            // ================================================================
            // DIAGONAL B: SOUTH-EAST TO NORTH-WEST
            // ================================================================

            int32 BStart = INDEX_NONE;
            int32 BEnd = INDEX_NONE;

            FIntPoint BOffset =
                FIntPoint::ZeroValue;

            const bool bBValid =
                BuildCandidate(
                    X + 1,
                    Y,
                    X,
                    Y + 1,
                    BStart,
                    BEnd,
                    BOffset
                );


            // ================================================================
            // DISTANCE COMPARISON
            // ================================================================

            if (!bAValid && !bBValid)
            {
                continue;
            }

            double DistanceA =
                TNumericLimits<double>::Max();

            double DistanceB =
                TNumericLimits<double>::Max();

            if (bAValid)
            {
                const FVector2D Start =
                    Network.Nodes[AStart].Position;

                const FVector2D End(
                    Network.Nodes[AEnd].Position.X +
                    AOffset.X * Config.WorldRepeatSize,

                    Network.Nodes[AEnd].Position.Y +
                    AOffset.Y * Config.WorldRepeatSize
                );

                DistanceA =
                    FVector2D::DistSquared(Start, End);
            }

            if (bBValid)
            {
                const FVector2D Start =
                    Network.Nodes[BStart].Position;

                const FVector2D End(
                    Network.Nodes[BEnd].Position.X +
                    BOffset.X * Config.WorldRepeatSize,

                    Network.Nodes[BEnd].Position.Y +
                    BOffset.Y * Config.WorldRepeatSize
                );

                DistanceB =
                    FVector2D::DistSquared(Start, End);
            }


            // ================================================================
            // TRY SHORTER DIAGONAL FIRST
            // ================================================================

            const bool bTryAFirst =
                DistanceA <= DistanceB;

            bool bCreated = false;

            if (bTryAFirst)
            {
                if (bAValid)
                {
                    bCreated = AddEdge(
                        AStart,
                        AEnd,
                        AOffset,
                        EInfrastructureStructureType::Ground
                    );
                }

                if (!bCreated && bBValid)
                {
                    bCreated = AddEdge(
                        BStart,
                        BEnd,
                        BOffset,
                        EInfrastructureStructureType::Ground
                    );
                }
            }
            else
            {
                if (bBValid)
                {
                    bCreated = AddEdge(
                        BStart,
                        BEnd,
                        BOffset,
                        EInfrastructureStructureType::Ground
                    );
                }

                if (!bCreated && bAValid)
                {
                    bCreated = AddEdge(
                        AStart,
                        AEnd,
                        AOffset,
                        EInfrastructureStructureType::Ground
                    );
                }
            }
        }
    }


    // ========================================================================
    // GENERATION COMPLETE
    // ========================================================================

    UE_LOG(
        LogTemp,
        Log,
        TEXT(
            "Infrastructure: Edge generation complete. "
            "Nodes: %d | Edges: %d"
        ),
        Network.Nodes.Num(),
        Network.Edges.Num()
    );

    return true;
}

// ============================================================================
// EDGE GEOMETRY
// ============================================================================

FVector2D FInfrastructure_Generator::GetEdgeStartPosition(
    int32 EdgeIndex
) const
{
    if (!Network.Edges.IsValidIndex(EdgeIndex))
    {
        return FVector2D::ZeroVector;
    }

    const FInfrastructureEdge& Edge =
        Network.Edges[EdgeIndex];

    if (!Network.Nodes.IsValidIndex(Edge.StartNodeIndex))
    {
        return FVector2D::ZeroVector;
    }

    return Network.Nodes[Edge.StartNodeIndex].Position;
}


FVector2D FInfrastructure_Generator::GetEdgeEndPosition(
    int32 EdgeIndex
) const
{
    if (!Network.Edges.IsValidIndex(EdgeIndex))
    {
        return FVector2D::ZeroVector;
    }

    const FInfrastructureEdge& Edge =
        Network.Edges[EdgeIndex];

    if (!Network.Nodes.IsValidIndex(Edge.EndNodeIndex))
    {
        return FVector2D::ZeroVector;
    }

    const FVector2D& Position =
        Network.Nodes[Edge.EndNodeIndex].Position;

    const double Repeat =
        Config.WorldRepeatSize;

    return FVector2D(
        Position.X + Edge.PeriodOffset.X * Repeat,
        Position.Y + Edge.PeriodOffset.Y * Repeat
    );
}


FVector2D FInfrastructure_Generator::GetEdgeDirection(
    int32 EdgeIndex
) const
{
    return (
        GetEdgeEndPosition(EdgeIndex) -
        GetEdgeStartPosition(EdgeIndex)
        ).GetSafeNormal();
}


float FInfrastructure_Generator::GetEdgeLength(
    int32 EdgeIndex
) const
{
    return FVector2D::Distance(
        GetEdgeStartPosition(EdgeIndex),
        GetEdgeEndPosition(EdgeIndex)
    );
}

// ============================================================================
// INFRASTRUCTURE GENERATION
// ============================================================================

bool FInfrastructure_Generator::GenerateInfrastructure()
{
    if (!bInitialized)
    {
        return false;
    }


    // ========================================================================
    // RESET
    // ========================================================================

    Network.Reset();

    Grid.Cells.Init(
        INDEX_NONE,
        Grid.CellCount * Grid.CellCount
    );

    Network.bIsValid = true;


    // ========================================================================
    // NODE GENERATION
    // ========================================================================

    if (!GenerateNodes())
    {
        Network.Reset();
        Grid.Cells.Init(
            INDEX_NONE,
            Grid.CellCount * Grid.CellCount
        );

        return false;
    }


    // ========================================================================
    // EDGE GENERATION
    // ========================================================================

    if (!GenerateEdges())
    {
        Network.Reset();
        Grid.Cells.Init(
            INDEX_NONE,
            Grid.CellCount * Grid.CellCount
        );

        return false;
    }


    // ========================================================================
    // GENERATION COMPLETE
    // ========================================================================

    Network.bIsValid = true;

    UE_LOG(
        LogTemp,
        Log,
        TEXT(
            "Infrastructure generation complete. "
            "Nodes: %d | Edges: %d"
        ),
        Network.Nodes.Num(),
        Network.Edges.Num()
    );

    return true;
}
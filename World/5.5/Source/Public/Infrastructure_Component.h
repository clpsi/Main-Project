
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "Infrastructure_Component.generated.h"

class FInfrastructure_Generator;


// ============================================================================
// BLUEPRINT DATA
// ============================================================================

USTRUCT(BlueprintType)
struct FInfrastructureNodeData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    int32 NodeIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    FIntPoint GridPosition = FIntPoint::ZeroValue;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    FVector2D Position = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    float TerrainHeight = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    int32 ConnectedEdgeCount = 0;
};


USTRUCT(BlueprintType)
struct FInfrastructureEdgeData
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    int32 EdgeIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    int32 StartNodeIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    int32 EndNodeIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    FIntPoint PeriodOffset = FIntPoint::ZeroValue;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    uint8 RoadType = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    uint8 StructureType = 0;
};


USTRUCT(BlueprintType)
struct FInfrastructureEdgeGeometry
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    FVector2D StartPosition = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    FVector2D EndPosition = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    FVector2D Direction = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    float Length = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Infrastructure")
    bool bIsValid = false;
};


// ============================================================================
// EVENTS
// ============================================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
    FOnInfrastructureInitialized,
    int32, NodeCount,
    int32, EdgeCount
);


// ============================================================================
// COMPONENT
// ============================================================================

UCLASS(
    ClassGroup = (ProceduralInfrastructure),
    meta = (BlueprintSpawnableComponent)
)
class LANDSCAPE_PROJ_API UInfrastructure_Component
    : public UActorComponent
{
    GENERATED_BODY()

public:

    UInfrastructure_Component();


protected:

    virtual void BeginPlay() override;

    virtual void EndPlay(
        const EEndPlayReason::Type EndPlayReason
    ) override;


public:

    // ========================================================================
    // LIFECYCLE
    // ========================================================================

    UFUNCTION(BlueprintCallable, Category = "Infrastructure")
    void InitializeInfrastructure();

    UFUNCTION(BlueprintCallable, Category = "Infrastructure")
    void ResetInfrastructure();

    UFUNCTION(BlueprintPure, Category = "Infrastructure")
    bool IsInfrastructureInitialized() const;


    // ========================================================================
    // NETWORK INFORMATION
    // ========================================================================

    UFUNCTION(BlueprintPure, Category = "Infrastructure")
    int32 GetInfrastructureNodeCount() const;

    UFUNCTION(BlueprintPure, Category = "Infrastructure")
    int32 GetInfrastructureEdgeCount() const;

    UFUNCTION(BlueprintPure, Category = "Infrastructure")
    float GetWorldRepeatSize() const;

    UFUNCTION(BlueprintPure, Category = "Infrastructure")
    int32 GetInfrastructureSeed() const;


    // ========================================================================
    // NODE ACCESS
    // ========================================================================

    UFUNCTION(BlueprintPure, Category = "Infrastructure|Nodes")
    bool GetInfrastructureNode(
        int32 NodeIndex,
        FInfrastructureNodeData& OutNode
    ) const;


    // ========================================================================
    // EDGE ACCESS
    // ========================================================================

    UFUNCTION(BlueprintPure, Category = "Infrastructure|Edges")
    bool GetInfrastructureEdge(
        int32 EdgeIndex,
        FInfrastructureEdgeData& OutEdge
    ) const;

    UFUNCTION(BlueprintPure, Category = "Infrastructure|Edges")
    bool GetInfrastructureEdgeGeometry(
        int32 EdgeIndex,
        FInfrastructureEdgeGeometry& OutGeometry
    ) const;


    // ========================================================================
    // VALIDATION
    // ========================================================================

    UFUNCTION(BlueprintCallable, Category = "Infrastructure|Validation")
    bool ValidateInfrastructure(
        FString& OutError
    ) const;


    // ========================================================================
    // DEBUG
    // ========================================================================

    UFUNCTION(BlueprintCallable, Category = "Infrastructure|Debug")
    void DrawInfrastructureDebug();


public:

    // ========================================================================
    // CONFIGURATION
    // ========================================================================

    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Configuration"
    )
    int32 WorldSeed = 12345;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Configuration",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float HighwayThreshold = 0.2f;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Configuration"
    )
    float NodeCellSize = 400.0f;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Configuration",
        meta = (ClampMin = "0.0", ClampMax = "1.0")
    )
    float NodeProbability = 0.85f;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Configuration"
    )
    FVector2D GenerationCenter =
        FVector2D(0.0f, 0.0f); // (51200.0f, -25600.0f);


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Configuration",
        meta = (ClampMin = "0.0")
    )
    float GenerationRadius = 3000.0f;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Debug"
    )
    bool bDrawDebugAfterGeneration = true;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Debug"
    )
    bool bDrawNodes = true;


    UPROPERTY(
        EditAnywhere,
        BlueprintReadWrite,
        Category = "Infrastructure|Debug"
    )
    bool bDrawEdges = true;


    // ========================================================================
    // EVENTS
    // ========================================================================

    UPROPERTY(
        BlueprintAssignable,
        Category = "Infrastructure|Events"
    )
    FOnInfrastructureInitialized OnInfrastructureInitialized;


private:

    // ========================================================================
    // INTERNAL
    // ========================================================================

    TSharedPtr<FInfrastructure_Generator> Generator;

    bool bInitialized = false;
};

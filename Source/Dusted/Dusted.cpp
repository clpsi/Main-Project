// Copyright Epic Games, Inc. All Rights Reserved.

#include "Dusted.h"
#include "Modules/ModuleManager.h"

#include "Misc/Paths.h"
#include "ShaderCore.h"

// Custom project module
class FDustedModule : public FDefaultGameModuleImpl
{
public:

    virtual void StartupModule() override;
};

// Register our custom module
IMPLEMENT_PRIMARY_GAME_MODULE(
    FDustedModule,
    Dusted,
    "Dusted"
);


// Module startup
void FDustedModule::StartupModule()
{
    const FString ShaderDirectory =
        FPaths::Combine(
            FPaths::ProjectDir(),
            TEXT("Shaders")
        );

    AddShaderSourceDirectoryMapping(
        TEXT("/Project"),
        ShaderDirectory
    );
}
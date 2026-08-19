using UnrealBuildTool;

public class FFXBridge : ModuleRules
{
    public FFXBridge(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "RHI",
            "RenderCore",
            "ProceduralMeshComponent",
            "FFXBridgeShaders",
            "MeshDescription",
            "StaticMeshDescription",
            "PhysicsCore",
        });

        // Bot: The effect pass builds its own PSOs and reads scene textures.
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Renderer",
            "AssetRegistry",
        });

        // Bot: level creation (duplicating the SceneTemplate level) and proxy import are editor-only.
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new string[]
            {
                "AssetTools",
                "UnrealEd",
                "ToolMenus",
                "Slate",
                "SlateCore",
            });
        }

        // Bot: FPostProcessingInputs lives in Renderer/Internal, not Private.
        PrivateIncludePaths.AddRange(new string[]
        {
            System.IO.Path.Combine(GetModuleDirectory("Renderer"), "Internal"),
        });

        // Bot: ID3D12DynamicRHI opens the mod's shared D3D11 textures on UE5's D3D12 device.
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PrivateDependencyModuleNames.AddRange(new string[]
            {
                "D3D12RHI",
            });
        }
    }
}

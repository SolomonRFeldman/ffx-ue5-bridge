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

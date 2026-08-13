using UnrealBuildTool;

// Bot: Shader types must be registered before the shader system initialises, which means loading at
// PostConfigInit. FFXBridge itself cannot load that early - it depends on ProceduralMeshComponent,
// a Default-phase plugin - so the global shaders live here instead, in a module with no such
// dependency. This is only a loading-order split; the pass that uses them stays in FFXBridge.
public class FFXBridgeShaders : ModuleRules
{
    public FFXBridgeShaders(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "RHI",
            "RenderCore",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "CoreUObject",
            "Engine",
            "Projects",   // Bot: IPluginManager, for the shader source directory mapping
        });
    }
}

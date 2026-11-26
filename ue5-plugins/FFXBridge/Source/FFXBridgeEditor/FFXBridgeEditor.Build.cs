using UnrealBuildTool;

public class FFXBridgeEditor : ModuleRules
{
    public FFXBridgeEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "AnimGraph",
            "BlueprintGraph",
            "FFXBridge",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "UnrealEd",
        });
    }
}

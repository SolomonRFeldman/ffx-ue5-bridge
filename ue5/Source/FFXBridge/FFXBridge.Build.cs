using UnrealBuildTool;

public class FFXBridge : ModuleRules
{
    public FFXBridge(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        // Bot: Unity builds leave out the files git calls modified, so what compiles would change with each commit.
        bUseUnity = false;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "RHI",
            "RenderCore",
            "FFXBridgeShaders",
            "MeshDescription",
            "StaticMeshDescription",
            "PhysicsCore",
            "IKRig",
            "DeveloperSettings",
            "Niagara",
            "AnimGraphRuntime",
            "CommonUI",
            "AudioMixer",
        });

        // Bot: The effect pass builds its own PSOs and reads scene textures.
        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "Renderer",
            "AssetRegistry",
            "Json",
            "JsonUtilities",
            "glTFRuntime",
            "DLSSBlueprint",
            "Chaos",
            "AnimationCore",
            "Slate",
            "SlateCore",
            "UMG",
            "CommonInput",
            "EnhancedInput",
            "GameplayTags",
            "RigLogicModule",
        });

        // Bot: room level creation and preview, proxy import and the FFX source library are editor-only.
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new string[]
            {
                "AssetTools",
                "UnrealEd",
                "ToolMenus",
                "ContentBrowser",
                "DirectoryWatcher",
                "IKRigEditor",
                "PropertyEditor",
                "SkeletalMeshDescription",
                "SkeletalMeshUtilitiesCommon",
            });
        }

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

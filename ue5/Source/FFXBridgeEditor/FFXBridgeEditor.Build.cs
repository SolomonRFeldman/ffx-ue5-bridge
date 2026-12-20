using UnrealBuildTool;

public class FFXBridgeEditor : ModuleRules
{
    public FFXBridgeEditor(ReadOnlyTargetRules Target) : base(Target)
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
            "AnimGraph",
            "BlueprintGraph",
            "FFXBridge",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "AssetRegistry",
            "EditorSubsystem",
            "IKRig",
            "IKRigEditor",
            "Kismet",
            "MetaHumanCharacter",
            "MetaHumanCharacterEditor",
            "MetaHumanCharacterPalette",
            "Slate",
            "SlateCore",
            "UnrealEd",
        });
    }
}

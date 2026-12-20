using UnrealBuildTool;

// Bot: Loads the C++ of the installed mods listed in Mods/loadorder into the packaged, monolithic game, binding their
// engine calls through the game's symbol table. Its own module so it can load before any other plugin's; it does nothing
// in modular builds (the editor).
public class FFXCodeModLoader : ModuleRules
{
    public FFXCodeModLoader(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        // Bot: Unity builds leave out the files git calls modified, so what compiles would change with each commit.
        bUseUnity = false;
        CppStandard = CppStandardVersion.Cpp20;

        PrivateDependencyModuleNames.AddRange(new string[] { "Core", "Projects", "FFXBridge" });
    }
}
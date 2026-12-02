using UnrealBuildTool;

// Bot: Loads installed mods' C++ into the packaged, monolithic game, binding their engine calls through the game's symbol
// table. Its own module so it can load before any other plugin's; it does nothing in modular builds (the editor).
public class FFXCodeModLoader : ModuleRules
{
    public FFXCodeModLoader(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PrivateDependencyModuleNames.AddRange(new string[] { "Core", "Projects" });
    }
}
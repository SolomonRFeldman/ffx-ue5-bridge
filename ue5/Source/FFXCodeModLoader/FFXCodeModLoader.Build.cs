using UnrealBuildTool;

// Bot: Loads the UE5 plugins of the Fahrenheit mods the player listed into the packaged, monolithic game, binding their
// C++'s engine calls through the game's symbol table. Its own module so it can load before any other plugin's; it does nothing
// in modular builds (the editor).
public class FFXCodeModLoader : ModuleRules
{
    public FFXCodeModLoader(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PrivateDependencyModuleNames.AddRange(new string[] { "Core", "Projects", "PakFile", "FFXBridge" });
    }
}
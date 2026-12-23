using System.IO;
using UnrealBuildTool;

// Bot: The game's only controller reader: Xbox, PlayStation, Switch and other pads through SDL3, as UE5's gamepad keys.
public class FFXControllers : ModuleRules
{
    public FFXControllers(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;

        PublicDependencyModuleNames.Add("Core");
        PrivateDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "CoreUObject", "Engine", "InputCore", "InputDevice" });

        // Bot: ue5-tools/install-plugins.ps1 puts SDL3 here.
        string Sdl = Path.Combine(ModuleDirectory, "..", "..", "ThirdParty", "SDL3");
        PublicSystemIncludePaths.Add(Path.Combine(Sdl, "include"));
        PublicAdditionalLibraries.Add(Path.Combine(Sdl, "lib", "x64", "SDL3.lib"));
        PublicDelayLoadDLLs.Add("SDL3.dll");
        RuntimeDependencies.Add("$(BinaryOutputDir)/SDL3.dll", Path.Combine(Sdl, "lib", "x64", "SDL3.dll"));
    }
}

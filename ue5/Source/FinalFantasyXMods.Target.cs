using UnrealBuildTool;
using System.Collections.Generic;

public class FinalFantasyXModsTarget : TargetRules
{
	public FinalFantasyXModsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FinalFantasyX");
		// Bot: The game linked modularly: what code mods build against (ue5-tools/build_mod.ps1).
		LinkType = TargetLinkType.Modular;
	}
}

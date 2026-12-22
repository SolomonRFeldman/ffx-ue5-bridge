using UnrealBuildTool;
using System.Collections.Generic;

public class FFXUE5BridgeModsTarget : TargetRules
{
	public FFXUE5BridgeModsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FFXUE5Bridge");
		// Bot: The game linked modularly: what code mods build against (ue5-tools/build_mod.ps1).
		LinkType = TargetLinkType.Modular;
	}
}

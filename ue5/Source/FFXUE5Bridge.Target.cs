using UnrealBuildTool;
using System.Collections.Generic;

public class FFXUE5BridgeTarget : TargetRules
{
	public FFXUE5BridgeTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FFXUE5Bridge");
		// Bot: Code mods bind to engine code the game itself never calls.
		WindowsPlatform.bStripUnreferencedSymbols = false;
	}
}

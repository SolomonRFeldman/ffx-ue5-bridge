using UnrealBuildTool;
using System.Collections.Generic;

public class FinalFantasyXTarget : TargetRules
{
	public FinalFantasyXTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FinalFantasyX");
		// Bot: Code mods bind to engine code the game itself never calls.
		WindowsPlatform.bStripUnreferencedSymbols = false;
	}
}

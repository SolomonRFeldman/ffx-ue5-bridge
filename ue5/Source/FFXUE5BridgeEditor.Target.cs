using UnrealBuildTool;
using System.Collections.Generic;

public class FFXUE5BridgeEditorTarget : TargetRules
{
	public FFXUE5BridgeEditorTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("FFXUE5Bridge");
	}
}

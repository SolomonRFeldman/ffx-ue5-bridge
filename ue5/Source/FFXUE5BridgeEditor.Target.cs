using UnrealBuildTool;
using System.Collections.Generic;

public class FFXUE5BridgeEditorTarget : TargetRules
{
	public FFXUE5BridgeEditorTarget( TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("FFXUE5Bridge");
	}
}
